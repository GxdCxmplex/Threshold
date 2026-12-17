#include "PlayerCombatComponent.h"
#include "Threshold/Components/HealthComponent.h"
#include "Threshold/Data/ThresholdFormData.h"
#include "Threshold/Data/DodgeData.h"
#include "Threshold/Combat/ThresholdDamageEvent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/DamageType.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Camera/CameraShakeBase.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "TimerManager.h"

UPlayerCombatComponent::UPlayerCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // ticks only during a hit window or while a click is buffered
	bWantsInitializeComponent = true;
}

void UPlayerCombatComponent::InitializeComponent()
{
	Super::InitializeComponent();

	// Runs before any BeginPlay, so listeners can read the starting form safely.
	if (CurrentForm)
	{
		Forms.AddUnique(CurrentForm);
	}
	else if (Forms.Num() > 0)
	{
		CurrentForm = Forms[0];
	}
}
void UPlayerCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		if (UHealthComponent* Health = Owner->FindComponentByClass<UHealthComponent>())
		{
			Health->OnHealthChanged.AddDynamic(this, &UPlayerCombatComponent::HandleHealthChanged);
		}
	}
}

void UPlayerCombatComponent::HandleHealthChanged(float NewHealth, float Delta, AActor* DamageCauser)
{
	if (Delta >= 0.f) return; // heals and InitHealth are not hits

	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char) return;

	if (HurtCameraShake)
	{
		if (APlayerController* PC = Cast<APlayerController>(Char->GetController()))
		{
			PC->ClientStartCameraShake(HurtCameraShake);
		}
	}

	UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;

	// A hit that lands after the i-frames (late dodge) also ends the dodge
	if (Anim && DodgeMontage)
	{
		Anim->Montage_Stop(0.1f, DodgeMontage);
	}

	CancelAttack();

	if (NewHealth <= 0.f)
	{
		SetState(ECombatState::Dead); // death flow comes next; this already blocks all input actions
		return;
	}

	SetState(ECombatState::Staggered);

	if (HurtKnockback > 0.f && DamageCauser)
	{
		const FVector Away = (Char->GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal2D();
		Char->LaunchCharacter(Away * HurtKnockback, true, false);
	}

	if (Anim)
	{
		if (UAnimMontage* Montage = HurtMontage.LoadSynchronous())
		{
			Anim->Montage_Play(Montage);
		}
	}

	GetWorld()->GetTimerManager().SetTimer(HurtTimer, this, &UPlayerCombatComponent::EndHurt, HurtStaggerTime, false);
}

void UPlayerCombatComponent::EndHurt()
{
	if (State == ECombatState::Staggered)
	{
		SetState(ECombatState::Idle);
	}
}

void UPlayerCombatComponent::UpdateTickState()
{
	SetComponentTickEnabled(bHitWindowOpen || bAttackBuffered);
}

void UPlayerCombatComponent::EnterExecution() { CancelAttack(); SetState(ECombatState::Executing); }
void UPlayerCombatComponent::ExitExecution() { if (State == ECombatState::Executing) SetState(ECombatState::Idle); }

// ---------------------------------------------------------------------------
// Attacks
// ---------------------------------------------------------------------------

bool UPlayerCombatComponent::TryLightAttack()
{
	if (!CurrentForm)
	{
		UE_LOG(LogTemp, Warning, TEXT("PlayerCombatComponent: CurrentForm is not set"));
		return false;
	}
	if (State == ECombatState::Dead) return false;

	if (TryExecuteAttack()) return true;

	// Not allowed yet: remember the click briefly so it fires as soon as it can
	bAttackBuffered = true;
	BufferedUntil = GetWorld()->GetTimeSeconds() + InputBufferTime;
	UpdateTickState();
	return false;
}

bool UPlayerCombatComponent::TryExecuteAttack()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextAttackTime) return false;

	if (CanStartAction(State))
	{
		// Between hits: continue the combo if the grace period hasn't run out
		if (Now <= ComboContinueUntil && CurrentForm->AttackMontages.IsValidIndex(PendingComboIndex))
		{
			return PlayAttack(PendingComboIndex);
		}
		return PlayAttack(0);
	}

	// Mid-combo: chain only after the current hit has finished and the window is open
	if (bComboWindowOpen && bHitDone && CurrentForm->AttackMontages.IsValidIndex(ComboIndex + 1))
	{
		return PlayAttack(ComboIndex + 1);
	}

	return false;
}

bool UPlayerCombatComponent::PlayAttack(int32 Index)
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = CurrentForm->AttackMontages.IsValidIndex(Index)
		? CurrentForm->AttackMontages[Index].LoadSynchronous() : nullptr;

	if (!Anim || !Montage)
	{
		UE_LOG(LogTemp, Warning, TEXT("No montage at index %d (or no anim instance) for form %s"),
			Index, *GetNameSafe(CurrentForm));
		return false;
	}

	// Reset per-attack state
	bHitWindowOpen = false;
	bHitDone = false;
	bComboWindowOpen = false;
	bAttackBuffered = false;
	ComboContinueUntil = 0.f;
	UpdateTickState();
	EndAllTrails(); // a chained attack ignores the old montage's NotifyEnd, so clean up here
	HitActors.Reset();
	ComboIndex = Index;
	CurrentMontage = Montage;
	SetState(ECombatState::Attacking);

	Anim->Montage_Play(Montage, CurrentForm->AttackSpeed);

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UPlayerCombatComponent::OnMontageEnded);
	Anim->Montage_SetEndDelegate(EndDelegate, Montage);

	// Small step forward so in-place animations still cover ground
	if (CurrentForm->LungeSpeed > 0.f)
	{
		Char->LaunchCharacter(Char->GetActorForwardVector() * CurrentForm->LungeSpeed, true, false);
	}

	return true;
}

void UPlayerCombatComponent::BeginHitWindow(const UAnimSequenceBase* Source, const TArray<FName>& Sockets)
{
	if (Source && Source != CurrentMontage.Get()) return;

	HitActors.Reset(); // each hit window is a new swing, so each punch can hit again

	ActiveSockets = Sockets.Num() > 0 ? Sockets : TArray<FName>{ HitSocketName };
	PrevHitLocations.Reset();

	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char || !Char->GetMesh()) return;

	for (const FName& Socket : ActiveSockets)
	{
		PrevHitLocations.Add(Char->GetMesh()->GetSocketLocation(Socket));
	}

	bHitWindowOpen = true;
	UpdateTickState();
}

void UPlayerCombatComponent::EndHitWindow(const UAnimSequenceBase* Source)
{
	if (Source && Source != CurrentMontage.Get()) return;

	bHitWindowOpen = false;
	bHitDone = true;
	UpdateTickState();

	// Pause between hits
	if (CurrentForm)
	{
		NextAttackTime = GetWorld()->GetTimeSeconds() + CurrentForm->AttackCooldown;
	}
	if (State == ECombatState::Attacking)
	{
		SetState(ECombatState::Recovering);
	}
}

void UPlayerCombatComponent::OpenComboWindow(const UAnimSequenceBase* Source)
{
	if (Source && Source != CurrentMontage.Get()) return;
	bComboWindowOpen = true;
}

void UPlayerCombatComponent::CloseComboWindow(const UAnimSequenceBase* Source)
{
	if (Source && Source != CurrentMontage.Get()) return;
	bComboWindowOpen = false;
}

void UPlayerCombatComponent::FinishAttack()
{
	EndHitWindow(); // applies the short cooldown after a hit
	EndAllTrails();
	bComboWindowOpen = false;
	CurrentMontage = nullptr;
	SetState(ECombatState::Idle);

	if (!CurrentForm)
	{
		ComboIndex = 0;
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	if (CurrentForm->AttackMontages.IsValidIndex(ComboIndex + 1))
	{
		// Not the last hit: keep the combo alive for a moment
		PendingComboIndex = ComboIndex + 1;
		ComboContinueUntil = Now + CurrentForm->ComboGraceTime;
	}
	else
	{
		// Final hit: combo is over, pause before a new one
		PendingComboIndex = 0;
		ComboContinueUntil = 0.f;
		NextAttackTime = Now + CurrentForm->ComboEndCooldown;
	}
	ComboIndex = 0;
}

void UPlayerCombatComponent::CancelAttack()
{
	if (CurrentMontage)
	{
		if (ACharacter* Char = Cast<ACharacter>(GetOwner()))
		{
			if (UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
			{
				Anim->Montage_Stop(0.1f, CurrentMontage);
			}
		}
	}

	EndAllTrails();

	// The stopped montage's end callback is ignored because CurrentMontage is cleared
	CurrentMontage = nullptr;
	bHitWindowOpen = false;
	bHitDone = false;
	bComboWindowOpen = false;
	bAttackBuffered = false;
	ComboIndex = 0;
	PendingComboIndex = 0;
	ComboContinueUntil = 0.f;
	if (State == ECombatState::Attacking || State == ECombatState::Recovering)
	{
		SetState(ECombatState::Idle);
	}
	UpdateTickState();
}

void UPlayerCombatComponent::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// An older montage ends when we chain into a new one or cancel; ignore it
	if (Montage != CurrentMontage.Get()) return;
	FinishAttack();
}

// ---------------------------------------------------------------------------
// Dodge
// ---------------------------------------------------------------------------

EDodgeDirection UPlayerCombatComponent::ChooseDodgeDirection(FVector& OutWorldDirection) const
{
	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	const FRotator Facing(0.f, Char->GetActorRotation().Yaw, 0.f);

	FVector Input = Char->GetLastMovementInputVector();
	Input.Z = 0.f;

	// No input: step backwards
	if (Input.IsNearlyZero())
	{
		OutWorldDirection = -Facing.Vector();
		return EDodgeDirection::Back;
	}

	// Input relative to facing: X = forward, Y = right
	const FVector Local = Facing.UnrotateVector(Input.GetSafeNormal());
	const float AngleDeg = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));

	// Diagonals snap to the nearest of the four animations
	EDodgeDirection Direction;
	FVector Snapped;
	if (FMath::Abs(AngleDeg) <= 45.f)
	{
		Direction = EDodgeDirection::Forward;
		Snapped = FVector(1.f, 0.f, 0.f);
	}
	else if (AngleDeg > 45.f && AngleDeg < 135.f)
	{
		Direction = EDodgeDirection::Right;
		Snapped = FVector(0.f, 1.f, 0.f);
	}
	else if (AngleDeg < -45.f && AngleDeg > -135.f)
	{
		Direction = EDodgeDirection::Left;
		Snapped = FVector(0.f, -1.f, 0.f);
	}
	else
	{
		Direction = EDodgeDirection::Back;
		Snapped = FVector(-1.f, 0.f, 0.f);
	}

	// Move along the snapped direction so the movement matches the animation
	OutWorldDirection = Facing.RotateVector(Snapped);
	return Direction;
}

bool UPlayerCombatComponent::TryDodge()
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char || !DodgeData) return false;

	// Allowed from Idle, or from Recovering (after a hit has connected)
	if (State != ECombatState::Idle && State != ECombatState::Recovering) return false;

	const float Now = GetWorld()->GetTimeSeconds();
	if (Now < NextDodgeTime) return false;

	FVector WorldDirection;
	const EDodgeDirection Direction = ChooseDodgeDirection(WorldDirection);

	UAnimMontage* Montage = DodgeData->GetMontage(Direction);
	UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;
	if (!Montage || !Anim)
	{
		UE_LOG(LogTemp, Warning, TEXT("Dodge: missing montage for direction %d or no anim instance"), (int32)Direction);
		return false;
	}

	CancelAttack(); // a dodge ends the current combo
	SetState(ECombatState::Dodging);
	DodgeMontage = Montage;

	Anim->Montage_Play(Montage, DodgeData->PlayRate);
	const float Len = Montage->GetPlayLength() / FMath::Max(0.01f, DodgeData->PlayRate);
	GetWorld()->GetTimerManager().SetTimer(DodgeFailsafeTimer, this,
		&UPlayerCombatComponent::ClearInvulnerable, Len + 0.15f, false);

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UPlayerCombatComponent::OnDodgeMontageEnded);
	Anim->Montage_SetEndDelegate(EndDelegate, Montage);

	Char->LaunchCharacter(WorldDirection * DodgeData->DodgeSpeed, true, false);
	return true;
}

void UPlayerCombatComponent::ClearInvulnerable()
{
	if (AActor* Owner = GetOwner())
	{
		if (UHealthComponent* Health = Owner->FindComponentByClass<UHealthComponent>())
		{
			Health->SetInvulnerable(false);
		}
	}
}

void UPlayerCombatComponent::OnDodgeMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (Montage != DodgeMontage.Get()) return;
	DodgeMontage = nullptr;

	if (State == ECombatState::Dodging)
	{
		SetState(ECombatState::Idle);
	}
	if (DodgeData)
	{
		NextDodgeTime = GetWorld()->GetTimeSeconds() + DodgeData->Cooldown;
	}

	// Safety: invulnerability can never get stuck on if the notify end was skipped
	if (AActor* Owner = GetOwner())
	{
		if (UHealthComponent* Health = Owner->FindComponentByClass<UHealthComponent>())
		{
			Health->SetInvulnerable(false);
		}
	}
}

// ---------------------------------------------------------------------------
// Form switching
// ---------------------------------------------------------------------------

UThresholdFormData* UPlayerCombatComponent::FindForm(EThresholdForm Form) const
{
	const TObjectPtr<UThresholdFormData>* Found = Forms.FindByPredicate(
		[Form](const TObjectPtr<UThresholdFormData>& F) { return F && F->Form == Form; });
	return Found ? Found->Get() : nullptr;
}

bool UPlayerCombatComponent::CanSwitchForm() const
{
	// Same rule as dodge: from Idle, or after a hit has connected. Never mid-swing, dodge or transform.
	return State == ECombatState::Idle || State == ECombatState::Recovering;
}

bool UPlayerCombatComponent::TrySwitchForm(EThresholdForm NewForm)
{
	if (!CanSwitchForm()) return false;
	if (CurrentForm && CurrentForm->Form == NewForm) return false;

	UThresholdFormData* Target = FindForm(NewForm);
	if (!Target)
	{
		UE_LOG(LogTemp, Warning, TEXT("TrySwitchForm: no form of that type in the Forms array"));
		return false;
	}
	return ApplyFormSwitch(Target);
}

bool UPlayerCombatComponent::CycleForm()
{
	if (!CanSwitchForm() || Forms.Num() < 2) return false;

	const int32 Index = Forms.IndexOfByKey(CurrentForm);
	UThresholdFormData* Next = Forms[(Index + 1) % Forms.Num()];
	return Next ? ApplyFormSwitch(Next) : false;
}

bool UPlayerCombatComponent::ApplyFormSwitch(UThresholdFormData* NewForm)
{
	UThresholdFormData* OldForm = CurrentForm;

	CancelAttack(); // also clears combo progress, so the new form starts its chain at hit 1
	CurrentForm = NewForm;
	OnFormChanged.Broadcast(NewForm, OldForm);

	// The incoming form's TransformMontage plays; no montage means an instant swap
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = NewForm->TransformMontage.LoadSynchronous();
	if (!Anim || !Montage) return true;

	SetState(ECombatState::Transforming);
	TransformMontage = Montage;
	Anim->Montage_Play(Montage);

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UPlayerCombatComponent::OnTransformMontageEnded);
	Anim->Montage_SetEndDelegate(EndDelegate, Montage);
	return true;
}

void UPlayerCombatComponent::OnTransformMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (Montage != TransformMontage.Get()) return;
	TransformMontage = nullptr;

	if (State == ECombatState::Transforming)
	{
		SetState(ECombatState::Idle);
	}
}

// ---------------------------------------------------------------------------
// Attack trails (ribbons on the sockets named by ANS_AttackTrail)
// ---------------------------------------------------------------------------

void UPlayerCombatComponent::BeginTrail(const UAnimSequenceBase* Source, const TArray<FName>& Sockets, UNiagaraSystem* OverrideSystem)
{
	if (Source && Source != CurrentMontage.Get()) return;
	if (!CurrentForm) return;

	UNiagaraSystem* System = OverrideSystem ? OverrideSystem : CurrentForm->AttackTrail.LoadSynchronous();
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Char ? Char->GetMesh() : nullptr;
	if (!System || !Mesh) return;

	for (const FName& Socket : Sockets)
	{
		if (!Mesh->DoesSocketExist(Socket))
		{
			UE_LOG(LogTemp, Warning, TEXT("AttackTrail: socket/bone %s does not exist on the mesh"), *Socket.ToString());
			continue;
		}

		// Restart if this socket already has a trail
		if (TObjectPtr<UNiagaraComponent>* Existing = ActiveTrails.Find(Socket))
		{
			if (*Existing) (*Existing)->Deactivate();
		}

		UNiagaraComponent* Trail = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Mesh, Socket,
			FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector,
			EAttachLocation::SnapToTarget, /*bAutoDestroy*/ true, ENCPoolMethod::None);

		if (Trail)
		{
			Trail->SetVariableLinearColor(TEXT("FormColor"), CurrentForm->ThemeColor);
			ActiveTrails.Add(Socket, Trail);
		}
	}
}

void UPlayerCombatComponent::EndTrail(const UAnimSequenceBase* Source)
{
	if (Source && Source != CurrentMontage.Get()) return;
	EndAllTrails();
}

void UPlayerCombatComponent::EndAllTrails()
{
	// Deactivate (not destroy) so the ribbon's tail fades out naturally
	for (TPair<FName, TObjectPtr<UNiagaraComponent>>& Pair : ActiveTrails)
	{
		if (Pair.Value) Pair.Value->Deactivate();
	}
	ActiveTrails.Reset();
}

// ---------------------------------------------------------------------------
// Hit feedback
// ---------------------------------------------------------------------------

FVector UPlayerCombatComponent::GetTargetFxLocation(AActor* Target) const
{
	if (const ACharacter* TargetChar = Cast<ACharacter>(Target))
	{
		if (const USkeletalMeshComponent* Mesh = TargetChar->GetMesh())
		{
			if (Mesh->DoesSocketExist(TargetFxSocket))
			{
				return Mesh->GetSocketLocation(TargetFxSocket);
			}
		}
	}

	// Fallback for plain actors: center of their bounds
	FVector Origin, Extent;
	Target->GetActorBounds(true, Origin, Extent);
	return Origin;
}

void UPlayerCombatComponent::ApplyHitFeedback(AActor* Target, const FHitResult& Hit)
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	const FVector ImpactLoc = Hit.ImpactPoint.IsNearlyZero() ? Target->GetActorLocation() : FVector(Hit.ImpactPoint);

	if (CurrentForm->HitCameraShake && Char)
	{
		if (APlayerController* PC = Cast<APlayerController>(Char->GetController()))
		{
			PC->ClientStartCameraShake(CurrentForm->HitCameraShake);
		}
	}

	if (UNiagaraSystem* Fx = CurrentForm->ImpactEffect.LoadSynchronous())
	{
		const FVector FxLoc = GetTargetFxLocation(Target);
		// Face the effect along the direction of the attack
		const FRotator FxRot = (FxLoc - GetOwner()->GetActorLocation()).GetSafeNormal().Rotation();
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Fx, FxLoc, FxRot,
			FVector(CurrentForm->ImpactEffectScale));
	}

	if (USoundBase* Sound = CurrentForm->ImpactSound.LoadSynchronous())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, ImpactLoc);
	}

	StartHitstop(Target, CurrentForm->HitstopDuration);
}

void UPlayerCombatComponent::StartHitstop(AActor* Target, float Duration)
{
	if (Duration <= 0.f) return;

	for (AActor* A : { GetOwner(), Target })
	{
		if (A)
		{
			A->CustomTimeDilation = HitstopTimeScale;
			HitstopActors.AddUnique(A);
		}
	}
	// Timers run on world time, so they aren't slowed by the actors' own time dilation
	GetWorld()->GetTimerManager().SetTimer(HitstopTimer, this, &UPlayerCombatComponent::EndHitstop, Duration, false);
}

void UPlayerCombatComponent::EndHitstop()
{
	for (const TWeakObjectPtr<AActor>& A : HitstopActors)
	{
		if (A.IsValid())
		{
			A->CustomTimeDilation = 1.f;
		}
	}
	HitstopActors.Reset();
}

// ---------------------------------------------------------------------------
// Tick: buffered input and hit sweeps
// ---------------------------------------------------------------------------

void UPlayerCombatComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Fire a buffered click as soon as an attack is allowed, or let it expire
	if (bAttackBuffered)
	{
		if (GetWorld()->GetTimeSeconds() > BufferedUntil)
		{
			bAttackBuffered = false;
			UpdateTickState();
		}
		else
		{
			TryExecuteAttack(); // clears the buffer if it fires
		}
	}

	if (!bHitWindowOpen || !CurrentForm) return;

	ACharacter* Char = Cast<ACharacter>(GetOwner());
	if (!Char || !Char->GetMesh()) return;

	for (int32 i = 0; i < ActiveSockets.Num() && i < PrevHitLocations.Num(); ++i)
	{
		// Sweep from where this hand was last frame to where it is now
		const FVector Start = PrevHitLocations[i];
		const FVector End = Char->GetMesh()->GetSocketLocation(ActiveSockets[i]);
		PrevHitLocations[i] = End;

		TArray<FHitResult> Hits;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(MeleeSweep), false, Char);
		GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeSphere(SweepRadius), Params);

		if (bDrawDebug)
		{
			const FColor Color = Hits.Num() > 0 ? FColor::Red : FColor::Green;
			DrawDebugLine(GetWorld(), Start, End, Color, false, 0.5f);
			DrawDebugSphere(GetWorld(), End, SweepRadius, 8, Color, false, 0.f);
		}

		for (const FHitResult& Hit : Hits)
		{
			AActor* Target = Hit.GetActor();
			if (!Target || HitActors.Contains(Target)) continue; // one hit per target per window

			// Don't hit corpses
			if (const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>())
			{
				if (TargetHealth->IsDead()) continue;
			}
			HitActors.Add(Target);

			FThresholdDamageEvent DamageEvent;
			DamageEvent.Form = CurrentForm->Form;
			DamageEvent.Alignment = CurrentForm->Alignment;
			DamageEvent.StaggerPower = CurrentForm->StaggerPower;
			DamageEvent.HitLocation = Hit.ImpactPoint;
			DamageEvent.HitDirection = (Target->GetActorLocation() - Char->GetActorLocation()).GetSafeNormal2D();

			Target->TakeDamage(CurrentForm->BaseDamage, DamageEvent, Char->GetController(), Char);
			ApplyHitFeedback(Target, Hit);
		}
	}
}
