#include "PlayerCombatComponent.h"
#include "Threshold/Data/ThresholdFormData.h"
#include "GameFramework/Character.h"
#include "GameFramework/DamageType.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Kismet/GameplayStatics.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"

UPlayerCombatComponent::UPlayerCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // ticks only during a hit window or while a click is buffered
}

void UPlayerCombatComponent::UpdateTickState()
{
	SetComponentTickEnabled(bHitWindowOpen || bAttackBuffered);
}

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
	UpdateTickState();
	HitActors.Reset();
	ComboIndex = Index;
	ComboContinueUntil = 0.f;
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

void UPlayerCombatComponent::OnMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// An older montage ends when we chain into a new one; ignore it
	if (Montage != CurrentMontage.Get()) return;
	FinishAttack();
}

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
			HitActors.Add(Target);

			UGameplayStatics::ApplyDamage(Target, CurrentForm->BaseDamage,
				Char->GetController(), Char, UDamageType::StaticClass());
		}
	}
}
