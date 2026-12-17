#include "BaseEnemyCharacter.h"
#include "Threshold/AI/BaseEnemyAIController.h"
#include "Threshold/Components/HealthComponent.h"
#include "Threshold/Data/EnemyCombatData.h"
#include "Threshold/Combat/ThresholdDamageEvent.h"
#include "Threshold/Vision/VisionTargetComponent.h"
#include "Threshold/AI/CombatDirectorSubsystem.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Animation/AnimMontage.h"
#include "Engine/DamageEvents.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"

ABaseEnemyCharacter::ABaseEnemyCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));

	// AI: placed or spawned enemies get their controller automatically
	AIControllerClass = ABaseEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Walk toward the target and face the way they move
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 360.f, 0.f);
}

void ABaseEnemyCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (!Health)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: Health component is null. Restart the editor, recompile, and check the Blueprint for a clashing 'Health'."), *GetName());
		return;
	}

	if (CombatData)
	{
		Health->InitHealth(CombatData->MaxHealth);
		SetAwareness(EEnemyAwareness::Unaware); // also sets the wander speed
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s has no CombatData assigned"), *GetName());
	}

	Health->OnDeath.AddDynamic(this, &ABaseEnemyCharacter::HandleDeath);
}

void ABaseEnemyCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// The stagger meter drains while the enemy is not being hit
	if (CombatData && StaggerMeter > 0.f && State != ECombatState::Dead && State != ECombatState::Staggered)
	{
		StaggerMeter = FMath::Max(0.f, StaggerMeter - CombatData->StaggerDecayPerSecond * DeltaSeconds);
	}

	// Alerted and standing still (cooldown, waiting): keep facing the player, so they can't just walk behind
	if (State == ECombatState::Idle && Awareness == EEnemyAwareness::Alerted)
	{
		if (const AActor* Target = CombatTarget.Get())
		{
			if (GetVelocity().SizeSquared2D() < FMath::Square(20.f))
			{
				const float Yaw = (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
				SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, Yaw, 0.f), DeltaSeconds, 540.f));
			}
		}
	}

	if (bAttackHitOpen)
	{
		UpdateAttackHit();
	}

	if (DissolveElapsed >= 0.f)
	{
		UpdateDissolve(DeltaSeconds);
	}

	if (DeathFadeElapsed >= 0.f)
	{
		UpdateDeathFade(DeltaSeconds);
	}
}

void ABaseEnemyCharacter::SetAwareness(EEnemyAwareness NewAwareness)
{
	Awareness = NewAwareness;
	if (CombatData)
	{
		float Speed = CombatData->WanderSpeed;
		if (Awareness == EEnemyAwareness::Investigating) Speed = CombatData->InvestigateSpeed;
		else if (Awareness == EEnemyAwareness::Alerted) Speed = CombatData->MoveSpeed;
		GetCharacterMovement()->MaxWalkSpeed = Speed;
	}
}

// ---------------------------------------------------------------------------
// Taking damage
// ---------------------------------------------------------------------------

float ABaseEnemyCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
	AController* EventInstigator, AActor* DamageCauser)
{
	if (State == ECombatState::Dead || bBeingExecuted) return 0.f; // a finisher victim only dies to its finisher

	// Scale by how well the hitting form works against this enemy
	float Effectiveness = 1.f;
	float StaggerPower = 0.f;
	EThresholdAlignment HitAlignment = EThresholdAlignment::Neutral;
	if (DamageEvent.IsOfType(FThresholdDamageEvent::ClassID))
	{
		const FThresholdDamageEvent& HitEvent = static_cast<const FThresholdDamageEvent&>(DamageEvent);
		Effectiveness = CombatData ? CombatData->GetEffectiveness(HitEvent.Form) : 1.f;
		StaggerPower = HitEvent.StaggerPower;
		HitAlignment = HitEvent.Alignment;
	}

	// Health listens to OnTakeAnyDamage, which fires inside Super::TakeDamage
	const float Punish = (bWhiffed && CombatData) ? CombatData->PunishDamageMultiplier : 1.f;
	const float Dealt = Super::TakeDamage(DamageAmount * Effectiveness * Punish, DamageEvent, EventInstigator, DamageCauser);

	// Death (if any) was handled by the broadcast above, and AddStagger ignores dead enemies
	AddStagger(StaggerPower * Effectiveness, HitAlignment);

	// Hit by someone: turn on them if they're close, go and look if they're far
	if (State != ECombatState::Dead && DamageCauser)
	{
		if (ABaseEnemyAIController* AI = Cast<ABaseEnemyAIController>(GetController()))
		{
			AI->NoticeDamage(DamageCauser);
		}
	}

	if (bDebugDamage && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Orange,
			FString::Printf(TEXT("%s: -%.1f (x%.2f) | stagger %.0f/%.0f | HP %.0f"),
				*GetName(), Dealt, Effectiveness, StaggerMeter,
				CombatData ? CombatData->StaggerThreshold : 0.f,
				Health ? Health->GetHealth() : 0.f));
	}

	return Dealt;
}

void ABaseEnemyCharacter::AddStagger(float Amount, EThresholdAlignment HitAlignment)
{
	if (!CombatData || Amount <= 0.f) return;
	if (State == ECombatState::Dead || State == ECombatState::Staggered) return;

	StaggerMeter += Amount;
	if (StaggerMeter >= CombatData->StaggerThreshold)
	{
		StaggerMeter = 0.f;
		EnterStagger();
	}
	else if (State == ECombatState::Idle)
	{
		// Small flinch, only when not attacking and only if the enemy has one
		PlayMontage(CombatData->HitReactionMontage.LoadSynchronous());
	}
	else if (State == ECombatState::Attacking && CombatData->bWindupInterruptible && !bAttackHitStarted
		&& HitAlignment == CombatData->Alignment)
	{
		// A hit of the enemy's own alignment during the wind-up cancels the swing.
		// A different alignment doesn't, and once the strike is live nothing short of a stagger does.
		CancelAttack();
		PlayMontage(CombatData->HitReactionMontage.LoadSynchronous());
	}
}

void ABaseEnemyCharacter::EnterStagger()
{
	EnterStun(CombatData->StaggerMontage.LoadSynchronous(), CombatData->StaggerDuration);
}

void ABaseEnemyCharacter::EnterWhiff(AActor* Dodger)
{
	if (!CombatData || State == ECombatState::Dead || State == ECombatState::Staggered) return;

	bWhiffed = true;
	StaggerMeter = 0.f;
	if (!CombatData->WhiffMontage.ToSoftObjectPath().IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: whiffed, but %s has no WhiffMontage"), *GetName(), *GetNameSafe(CombatData));
	}
	if (bDebugDamage && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Cyan, TEXT("WHIFF: enemy overreached"));
	}
	EnterStun(CombatData->WhiffMontage.LoadSynchronous(), CombatData->WhiffDuration);
	OnWhiffed.Broadcast(this, Dodger);
}

void ABaseEnemyCharacter::EnterStun(UAnimMontage* Montage, float Duration)
{
	CancelAttack(); // a stunned enemy loses its swing

	State = ECombatState::Staggered;
	GetCharacterMovement()->StopMovementImmediately();

	// Freeze the AI for the length of the stagger
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
		if (AI->BrainComponent)
		{
			AI->BrainComponent->PauseLogic(TEXT("Staggered"));
		}
	}

	PlayMontage(Montage);

	GetWorldTimerManager().SetTimer(StaggerTimer, this, &ABaseEnemyCharacter::EndStagger,
		FMath::Max(0.05f, Duration), false);
}

void ABaseEnemyCharacter::EndStagger()
{
	if (State != ECombatState::Staggered) return;

	bWhiffed = false;
	State = ECombatState::Idle;
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		if (AI->BrainComponent)
		{
			// Don't wake the AI while a finisher is playing; SetAttackLock(false) does that
			if (!bAttackLocked && !bBeingExecuted)
			{
				AI->BrainComponent->ResumeLogic(TEXT("Staggered"));
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Attacks
// ---------------------------------------------------------------------------

bool ABaseEnemyCharacter::CanAttackTarget(const AActor* Target) const
{
	if (!CombatData || !Target) return false;
	if (State == ECombatState::Dead || State == ECombatState::Staggered) return false;
	if (bAttackLocked || bBeingExecuted) return false;
	if (GetWorld()->GetTimeSeconds() < NextAttackTime) return false;

	// Only the enemies holding an attack token may attack (enemies not registered with the director are unaffected)
	if (const UCombatDirectorSubsystem* Director = GetWorld()->GetSubsystem<UCombatDirectorSubsystem>())
	{
		if (Director->IsRegistered(this) && !Director->HasToken(this)) return false;
	}

	if (const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>())
	{
		if (TargetHealth->IsDead()) return false; // no attacking a corpse
	}

	return FVector::Dist2D(GetActorLocation(), Target->GetActorLocation()) <= CombatData->AttackRange;
}

bool ABaseEnemyCharacter::StartAttack(AActor* Target)
{
	if (State != ECombatState::Idle || !CombatData || bAttackLocked || bBeingExecuted) return false;

	UAnimMontage* Montage = CombatData->AttackMontage.LoadSynchronous();
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (!Montage || !Anim)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no AttackMontage in %s"), *GetName(), *GetNameSafe(CombatData));
		return false;
	}

	// Face the target before the wind-up starts
	if (Target)
	{
		const float Yaw = (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		SetActorRotation(FRotator(0.f, Yaw, 0.f));
	}

	State = ECombatState::Attacking;
	AttackTarget = Target;
	bAttackHitStarted = false;
	AttackMontage = Montage;
	AttackHitActors.Reset();
	bAttackHitOpen = false;
	GetCharacterMovement()->StopMovementImmediately();

	Anim->Montage_Play(Montage);

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &ABaseEnemyCharacter::OnAttackMontageEnded);
	Anim->Montage_SetEndDelegate(EndDelegate, Montage);
	return true;
}

void ABaseEnemyCharacter::CancelAttack()
{
	if (State != ECombatState::Attacking || !AttackMontage) return;

	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		Anim->Montage_Stop(0.1f, AttackMontage);
	}
	FinishAttack(true);
}

void ABaseEnemyCharacter::OnAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	// A cancelled attack already cleared AttackMontage, so its late end callback is ignored
	if (Montage != AttackMontage.Get()) return;
	FinishAttack(bInterrupted);
}

void ABaseEnemyCharacter::FinishAttack(bool bInterrupted)
{
	bAttackHitOpen = false;
	AttackMontage = nullptr;

	if (State == ECombatState::Attacking)
	{
		State = ECombatState::Idle;
	}
	if (CombatData)
	{
		NextAttackTime = GetWorld()->GetTimeSeconds() + CombatData->AttackCooldown;
	}

	OnAttackFinishedNative.Broadcast(bInterrupted);
}

void ABaseEnemyCharacter::BeginAttackHit(const UAnimSequenceBase* Source, const TArray<FName>& Sockets)
{
	if (Source != AttackMontage.Get() || !GetMesh()) return;

	AttackHitActors.Reset();
	AttackSockets = Sockets;
	PrevAttackLocations.Reset();
	for (const FName& Socket : AttackSockets)
	{
		PrevAttackLocations.Add(GetMesh()->GetSocketLocation(Socket));
	}
	bAttackHitOpen = true;
	bAttackHitStarted = true;
}

void ABaseEnemyCharacter::EndAttackHit(const UAnimSequenceBase* Source)
{
	if (Source != AttackMontage.Get()) return;
	bAttackHitOpen = false;
}

void ABaseEnemyCharacter::UpdateAttackHit()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp || !CombatData) return;

	// Perfect dodge: the player is in i-frames while this swing is live and still near enough
	// that it would have connected. Checked by distance, because a good dodge leaves the sweep empty.
	if (AActor* Victim = AttackTarget.Get())
	{
		const UHealthComponent* VictimHealth = Victim->FindComponentByClass<UHealthComponent>();
		if (VictimHealth && !VictimHealth->IsDead() && VictimHealth->IsInvulnerable()
			&& FVector::Dist2D(GetActorLocation(), Victim->GetActorLocation()) <= CombatData->AttackRange + CombatData->WhiffExtraRange)
		{
			EnterWhiff(Victim);
			return;
		}
	}

	for (int32 i = 0; i < AttackSockets.Num() && i < PrevAttackLocations.Num(); ++i)
	{
		// Sweep from where this hand was last frame to where it is now
		const FVector Start = PrevAttackLocations[i];
		const FVector End = MeshComp->GetSocketLocation(AttackSockets[i]);
		PrevAttackLocations[i] = End;

		TArray<FHitResult> Hits;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemyMeleeSweep), false, this);
		GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeSphere(AttackSweepRadius), Params);

		if (bDrawAttackDebug)
		{
			const FColor Color = Hits.Num() > 0 ? FColor::Red : FColor::Yellow;
			DrawDebugLine(GetWorld(), Start, End, Color, false, 0.5f);
			DrawDebugSphere(GetWorld(), End, AttackSweepRadius, 8, Color, false, 0.f);
		}

		for (const FHitResult& Hit : Hits)
		{
			AActor* Target = Hit.GetActor();
			if (!Target || AttackHitActors.Contains(Target)) continue;
			if (Cast<ABaseEnemyCharacter>(Target)) continue; // no friendly fire

			if (const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>())
			{
				if (TargetHealth->IsDead()) continue;

				// The swing reached a dodging player (i-frames): the enemy whiffs and falls
				if (TargetHealth->IsInvulnerable())
				{
					EnterWhiff(Target); // cancels this attack and closes the hit window
					return;
				}
			}
			AttackHitActors.Add(Target); // one hit per target per swing

			// The player's HealthComponent receives this, so dodge i-frames apply
			Target->TakeDamage(CombatData->AttackDamage, FDamageEvent(), GetController(), this);
		}
	}
}

// ---------------------------------------------------------------------------
// Finishers (Ruin / Grace)
// ---------------------------------------------------------------------------

float ABaseEnemyCharacter::GetHealthFraction() const
{
	return Health ? Health->GetHealthFraction() : 1.f;
}

EThresholdAlignment ABaseEnemyCharacter::GetAlignment() const
{
	return CombatData ? CombatData->Alignment : EThresholdAlignment::Neutral;
}

bool ABaseEnemyCharacter::CanBeExecuted() const
{
	if (State == ECombatState::Dead || bBeingExecuted) return false;
	return CombatData ? CombatData->bExecutable : true;
}

void ABaseEnemyCharacter::SetAttackLock(bool bLocked)
{
	if (bAttackLocked == bLocked) return;
	bAttackLocked = bLocked;
	if (State == ECombatState::Dead) return;

	AAIController* AI = Cast<AAIController>(GetController());
	if (bLocked)
	{
		CancelAttack(); // even a swing in progress stops
		GetCharacterMovement()->StopMovementImmediately();
		if (AI)
		{
			AI->StopMovement();
			if (AI->BrainComponent) AI->BrainComponent->PauseLogic(TEXT("ExecutionLock"));
		}
	}
	else if (State != ECombatState::Staggered && !bBeingExecuted)
	{
		if (AI && AI->BrainComponent) AI->BrainComponent->ResumeLogic(TEXT("ExecutionLock"));
	}
}

void ABaseEnemyCharacter::BeginExecuted()
{
	if (State == ECombatState::Dead) return;

	CancelAttack();
	bBeingExecuted = true;
	bWhiffed = false;
	GetWorldTimerManager().ClearTimer(StaggerTimer);
	if (State == ECombatState::Staggered) State = ECombatState::Idle;

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement(); // the ability moves the actor itself
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
		if (AI->BrainComponent) AI->BrainComponent->PauseLogic(TEXT("Executed"));
	}
}

void ABaseEnemyCharacter::CancelExecuted()
{
	if (!bBeingExecuted || State == ECombatState::Dead) return;

	bBeingExecuted = false;
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (!bAttackLocked)
	{
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			if (AI->BrainComponent) AI->BrainComponent->ResumeLogic(TEXT("Executed"));
		}
	}
}

void ABaseEnemyCharacter::ExecuteKill(AActor* Killer, bool bDissolve, float DissolveTime)
{
	if (State == ECombatState::Dead || !Health) return;

	bDissolveOnDeath = bDissolve;
	DissolveDuration = FMath::Max(0.1f, DissolveTime);

	// Straight to the engine's damage path so it skips our "immune while executed" rule
	AActor::TakeDamage(Health->GetMaxHealth() * 10.f, FDamageEvent(), nullptr, Killer);
	bBeingExecuted = false;
}

void ABaseEnemyCharacter::BeginDissolve()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp) return;

	DissolveMIDs.Reset();
	for (int32 i = 0; i < MeshComp->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = MeshComp->CreateDynamicMaterialInstance(i))
		{
			DissolveMIDs.Add(MID);
		}
	}
	DissolveElapsed = 0.f;
}

void ABaseEnemyCharacter::StartDeathFade()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	UMaterialInterface* Fade = CombatData ? CombatData->DeathFadeMaterial.LoadSynchronous() : nullptr;
	if (!MeshComp || !Fade) return;

	// The vision overlay and aura are gone by now (dead enemies are not revealable); the body fades as it lies
	MeshComp->SetOverlayMaterial(nullptr);

	DeathFadeMIDs.Reset();
	for (int32 i = 0; i < MeshComp->GetNumMaterials(); ++i)
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Fade, this);
		MeshComp->SetMaterial(i, MID);
		MID->SetScalarParameterValue(CombatData->DeathFadeParam, 0.f);
		if (!CombatData->DeathFadeSliceParam.IsNone())
		{
			MID->SetScalarParameterValue(CombatData->DeathFadeSliceParam, 0.f);
		}
		DeathFadeMIDs.Add(MID);
	}
	DeathFadeElapsed = 0.f;
}

void ABaseEnemyCharacter::UpdateDeathFade(float DeltaSeconds)
{
	DeathFadeElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(DeathFadeElapsed / FMath::Max(CombatData->DeathFadeTime, 0.1f), 0.f, 1.f);
	const float Value = FMath::Lerp(0.f, CombatData->DeathFadeMax, Alpha);
	for (UMaterialInstanceDynamic* MID : DeathFadeMIDs)
	{
		if (MID) MID->SetScalarParameterValue(CombatData->DeathFadeParam, Value);
	}
	if (Alpha >= 1.f)
	{
		DeathFadeElapsed = -1.f;
		Destroy(); // fully invisible: nothing left to keep
	}
}

void ABaseEnemyCharacter::UpdateDissolve(float DeltaSeconds)
{
	DissolveElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(DissolveElapsed / DissolveDuration, 0.f, 1.f);
	for (UMaterialInstanceDynamic* MID : DissolveMIDs)
	{
		if (MID) MID->SetScalarParameterValue(DissolveParameterName, Alpha);
	}
	if (Alpha >= 1.f) DissolveElapsed = -1.f;
}

// ---------------------------------------------------------------------------
// Misc
// ---------------------------------------------------------------------------

void ABaseEnemyCharacter::PlayMontage(UAnimMontage* Montage)
{
	if (!Montage || !GetMesh()) return;
	if (UAnimInstance* Anim = GetMesh()->GetAnimInstance())
	{
		Anim->Montage_Play(Montage);
	}
}

void ABaseEnemyCharacter::HandleDeath(AActor* Killer)
{
	CancelAttack();

	State = ECombatState::Dead;
	bAttackHitOpen = false;
	GetWorldTimerManager().ClearTimer(StaggerTimer);

	// A dead enemy no longer shows up in Threshold Vision
	if (UVisionTargetComponent* VisionTarget = FindComponentByClass<UVisionTargetComponent>())
	{
		VisionTarget->SetRevealable(false);
	}

	// Shut the AI down and free the controller
	if (AAIController* AI = Cast<AAIController>(GetController()))
	{
		AI->StopMovement();
		if (AI->BrainComponent)
		{
			AI->BrainComponent->StopLogic(TEXT("Dead"));
		}
	}
	GetCharacterMovement()->DisableMovement();
	if (AController* Ctrl = GetController())
	{
		Ctrl->UnPossess();
		Ctrl->Destroy();
	}
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UAnimMontage* DeathMontage = CombatData ? CombatData->DeathMontage.LoadSynchronous() : nullptr;
	if (bDissolveOnDeath)
	{
		BeginDissolve(); // Grace: no death animation, no ragdoll, the body dissolves where it hangs
	}
	else if (DeathMontage)
	{
		PlayMontage(DeathMontage);
	}
	else if (GetMesh())
	{
		// No death animation: ragdoll
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}

	float LifeSpan = bDissolveOnDeath ? DissolveDuration + 0.3f : (CombatData ? CombatData->DeathLifeSpan : 5.f);
	if (!bDissolveOnDeath && CombatData && !CombatData->DeathFadeMaterial.IsNull())
	{
		// Lies where it fell, then fades. The lifespan is only a backstop for the fade.
		GetWorldTimerManager().SetTimer(DeathFadeTimer, this, &ABaseEnemyCharacter::StartDeathFade, CombatData->DeathFadeDelay, false);
		LifeSpan = FMath::Max(LifeSpan, CombatData->DeathFadeDelay + CombatData->DeathFadeTime + 1.f);
	}
	SetLifeSpan(LifeSpan);
	OnDied.Broadcast(this);
}
