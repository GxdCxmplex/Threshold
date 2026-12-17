#include "ExecutionComponent.h"
#include "Threshold/Abilities/ExecutionAbilityData.h"
#include "Threshold/Abilities/BodyCloneActor.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Threshold/Components/HealthComponent.h"
#include "Threshold/Components/DissolveComponent.h"
#include "Threshold/Data/ThresholdFormData.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Core/TimeSlowSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraShakeBase.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"

UExecutionComponent::UExecutionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // only while a finisher plays
}

void UExecutionComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	Char = Cast<ACharacter>(Owner);
	Combat = Owner ? Owner->FindComponentByClass<UPlayerCombatComponent>() : nullptr;
	Health = Owner ? Owner->FindComponentByClass<UHealthComponent>() : nullptr;
	Camera = Owner ? Owner->FindComponentByClass<UCameraComponent>() : nullptr;

	if (Health)
	{
		Health->OnDeath.AddDynamic(this, &UExecutionComponent::HandleOwnerDeath);
	}
	GetWorld()->GetTimerManager().SetTimer(TargetTimer, this, &UExecutionComponent::RefreshTarget, TargetRefreshInterval, true);
}

// ---------------------------------------------------------------------------
// Choosing the ability and the target
// ---------------------------------------------------------------------------

EThresholdAlignment UExecutionComponent::GetCurrentAlignment() const
{
	const UThresholdFormData* Form = Combat ? Combat->GetCurrentForm() : nullptr;
	return Form ? Form->Alignment : EThresholdAlignment::Neutral;
}

UExecutionAbilityData* UExecutionComponent::GetCurrentAbility() const
{
	switch (GetCurrentAlignment())
	{
	case EThresholdAlignment::Angelic: return AngelicAbility;
	case EThresholdAlignment::Demonic: return DemonicAbility;
	default: return nullptr;
	}
}

bool UExecutionComponent::IsOnCooldown(const UExecutionAbilityData* Ability) const
{
	const float* Until = CooldownUntil.Find(Ability);
	return Until && GetWorld()->GetTimeSeconds() < *Until;
}

bool UExecutionComponent::IsValidTarget(const ABaseEnemyCharacter* Enemy, const UExecutionAbilityData* Ability,
	EThresholdAlignment Mine) const
{
	if (!Enemy || !Ability || !Enemy->CanBeExecuted()) return false;
	if (Enemy->GetHealthFraction() > Ability->HealthThreshold) return false;

	switch (Ability->TargetRule)
	{
	case EExecutionTargetRule::MatchingAlignment: return Enemy->GetAlignment() == Mine;
	case EExecutionTargetRule::OppositeAlignment:
		return Enemy->GetAlignment() != Mine && Enemy->GetAlignment() != EThresholdAlignment::Neutral;
	default: return true;
	}
}

ABaseEnemyCharacter* UExecutionComponent::FindTarget(const UExecutionAbilityData* Ability, EThresholdAlignment Mine) const
{
	if (!Camera || !Ability || !GetOwner()) return nullptr;

	// Sweep from the camera through the crosshair. The camera sits behind the player,
	// so the sweep is lengthened by that distance and the range is checked from the player.
	const FVector Start = Camera->GetComponentLocation();
	const float CameraGap = FVector::Dist(Start, GetOwner()->GetActorLocation());
	const FVector End = Start + Camera->GetForwardVector() * (Ability->MaxRange + CameraGap);

	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ExecutionAim), false, GetOwner());
	if (!GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Pawn,
		FCollisionShape::MakeSphere(Ability->AimRadius), Params))
	{
		return nullptr;
	}

	ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(Hit.GetActor());
	if (!IsValidTarget(Enemy, Ability, Mine)) return nullptr;
	if (FVector::Dist2D(GetOwner()->GetActorLocation(), Enemy->GetActorLocation()) > Ability->MaxRange) return nullptr;
	return Enemy;
}

void UExecutionComponent::RefreshTarget()
{
	ABaseEnemyCharacter* Found = nullptr;
	const UExecutionAbilityData* Ability = GetCurrentAbility();
	if (Ability && !IsExecuting() && !IsOnCooldown(Ability) && Combat && Combat->CanStartExecution())
	{
		Found = FindTarget(Ability, GetCurrentAlignment());
	}

	if (Found != AimedTarget.Get())
	{
		AimedTarget = Found;
		OnTargetChanged.Broadcast(Found);
	}
}

AActor* UExecutionComponent::GetAimedTarget() const
{
	return AimedTarget.Get();
}

// ---------------------------------------------------------------------------
// Starting
// ---------------------------------------------------------------------------

bool UExecutionComponent::TryExecute()
{
	if (IsExecuting() || !Char || !Combat || !Combat->CanStartExecution()) return false;

	const UExecutionAbilityData* Ability = GetCurrentAbility();
	if (!Ability || IsOnCooldown(Ability)) return false;

	ABaseEnemyCharacter* Victim = FindTarget(Ability, GetCurrentAlignment()); // fresh check, not the cached one
	if (!Victim) return false;

	BeginSequence(Ability, Victim);
	return true;
}

void UExecutionComponent::LockAllEnemies(bool bLocked)
{
	for (TActorIterator<ABaseEnemyCharacter> It(GetWorld()); It; ++It)
	{
		It->SetAttackLock(bLocked);
	}
}

void UExecutionComponent::BeginSequence(const UExecutionAbilityData* Ability, ABaseEnemyCharacter* NewTarget)
{
	Active = Ability;
	bSliceNotified = false;
	Target = NewTarget;
	Phase = EPhase::Windup;
	PhaseTime = 0.f;

	Combat->EnterExecution();
	if (Health) Health->SetInvulnerable(true);

	// Freeze the player's own movement and stop strafing from rotating them back toward the camera
	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	bPrevDesiredRotation = Move->bUseControllerDesiredRotation;
	bPrevOrientToMovement = Move->bOrientRotationToMovement;
	Move->bUseControllerDesiredRotation = false;
	Move->bOrientRotationToMovement = false;

	// Nobody attacks while this plays: the victim and every onlooker
	LockAllEnemies(true);
	NewTarget->BeginExecuted();

	if (!Ability->bFaceEachOther)
	{
		// No smooth turn requested: snap the player toward the target at once
		const FVector ToTarget = NewTarget->GetActorLocation() - Char->GetActorLocation();
		Char->SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));
	}

	PlayVictimMontage(NewTarget);
	StartChannelShake();

	SpawnVfx(Ability->StartVfx.LoadSynchronous(), Char->GetActorLocation());

	if (Ability->Style == EExecutionStyle::Telekinesis)
	{
		TargetStart = NewTarget->GetActorLocation();
		PlayPlayerMontage();

		if (UNiagaraSystem* Grip = Ability->TargetVfx.LoadSynchronous())
		{
			USceneComponent* AttachTo = NewTarget->GetMesh() ? Cast<USceneComponent>(NewTarget->GetMesh()) : NewTarget->GetRootComponent();
			TargetVfxComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Grip, AttachTo, NAME_None,
				FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
		}
	}

	AimedTarget = nullptr;
	OnTargetChanged.Broadcast(nullptr);
	SetComponentTickEnabled(true);
	OnExecutionActiveChanged.Broadcast(true);
}

// ---------------------------------------------------------------------------
// Running
// ---------------------------------------------------------------------------

void UExecutionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Phase == EPhase::None || !Active) return;

	ABaseEnemyCharacter* Victim = Target.Get();
	if (!Victim)
	{
		EndSequence(true); // the target vanished
		return;
	}

	PhaseTime += DeltaTime;

	// Face each other while they are still locked in the moment. Ruin only turns during the windup:
	// afterwards the player is behind the target and the target must keep facing away.
	if (Active->bFaceEachOther)
	{
		const bool bGrace = Active->Style == EExecutionStyle::Telekinesis;
		if (Phase == EPhase::Windup || (bGrace && (Phase == EPhase::Lifting || Phase == EPhase::Holding)))
		{
			FaceEachOther(DeltaTime);
		}
	}

	// The shake covers the action itself; the short recover that follows is quiet
	if (Phase == EPhase::Recover)
	{
		StopChannelShake();
	}

	// The sword trail follows the blade until it is switched off (the cut lands, then RibbonOff)
	if (RibbonComp && Weapon)
	{
		if (const UMeshComponent* Blade = Weapon->FindComponentByClass<UMeshComponent>())
		{
			if (!Active->RibbonBaseParam.IsNone())
				RibbonComp->SetVariableVec3(Active->RibbonBaseParam, Blade->GetSocketLocation(Active->BladeBaseSocket));
			if (!Active->RibbonTopParam.IsNone())
				RibbonComp->SetVariableVec3(Active->RibbonTopParam, Blade->GetSocketLocation(Active->BladeTopSocket));
		}
	}

	switch (Phase)
	{
	case EPhase::Windup:
		if (PhaseTime >= Active->BeginDelay)
		{
			PhaseTime = 0.f;
			if (Active->Style == EExecutionStyle::TeleportStrike)
			{
				DoTeleport();
				Phase = EPhase::StrikeWait;
			}
			else
			{
				Phase = EPhase::Lifting;
			}
		}
		break;

	case EPhase::StrikeWait:
		{
			const bool bDue = Active->bStrikeFromNotify
				? (bSliceNotified || PhaseTime >= Active->StrikeNotifyTimeout)
				: (PhaseTime >= Active->StrikeDelay);
			if (bDue)
			{
				DoStrike(false);
				if (!Active->bRibbonStopFromNotify) StopRibbon();
				Phase = EPhase::Recover;
				PhaseTime = 0.f;
			}
		}
		break;

	case EPhase::Lifting:
	{
		const float Alpha = FMath::Clamp(PhaseTime / FMath::Max(Active->LiftTime, 0.05f), 0.f, 1.f);
		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);
		Victim->SetActorLocation(TargetStart + FVector(0.f, 0.f, Active->LiftHeight * Eased));
		if (Alpha >= 1.f) { Phase = EPhase::Holding; PhaseTime = 0.f; }
		break;
	}

	case EPhase::Holding:
		if (PhaseTime >= Active->HoldTime)
		{
			DoStrike(true);
			Phase = EPhase::Dissolving;
			PhaseTime = 0.f;
		}
		break;

	case EPhase::Dissolving:
		// Let the ribbon follow the dissolve
		if (TargetVfxComp && !Active->TargetVfxProgressParam.IsNone())
		{
			TargetVfxComp->SetVariableFloat(Active->TargetVfxProgressParam,
				FMath::Clamp(PhaseTime / FMath::Max(Active->DissolveTime, 0.1f), 0.f, 1.f));
		}
		if (PhaseTime >= Active->DissolveTime) { Phase = EPhase::Recover; PhaseTime = 0.f; }
		break;

	case EPhase::Recover:
	{
		// Ruin: the player is not released until the cut animation has finished playing
		const bool bWaitMontage = Active->Style == EExecutionStyle::TeleportStrike && PhaseTime < 10.f && IsPlayerMontagePlaying();
		if (PhaseTime >= Active->RecoverTime && !bWaitMontage) EndSequence(false);
		break;
	}
		break;

	default:
		break;
	}
}

void UExecutionComponent::DoTeleport()
{
	ABaseEnemyCharacter* Victim = Target.Get();
	if (!Victim || !Char) return;

	SpawnAfterimage(); // copy of the pose at the departure point

	// Appear behind the target, on its ground level, facing it
	const FVector Forward = Victim->GetActorForwardVector().GetSafeNormal2D();
	FVector Dest = Victim->GetActorLocation() - Forward * Active->BehindDistance;
	Dest.Z = Victim->GetActorLocation().Z;

	Char->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
	Char->SetActorRotation(FRotator(0.f, Forward.Rotation().Yaw, 0.f));

	SpawnVfx(Active->ArriveVfx.LoadSynchronous(), Dest);
	SpawnWeapon();
	PlayPlayerMontage();
}

void UExecutionComponent::HandleAbilityEvent(FName EventName)
{
	if (!IsExecuting() || !Active) return;
	if (EventName == TEXT("Slice")) bSliceNotified = true;
	else if (EventName == TEXT("RibbonOff")) StopRibbon();
}

bool UExecutionComponent::IsPlayerMontagePlaying() const
{
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	return Anim && PlayingMontage && Anim->Montage_IsPlaying(PlayingMontage);
}

void UExecutionComponent::SpawnAfterimage()
{
	UMaterialInterface* Ghost = Active ? Active->AfterimageMaterial.LoadSynchronous() : nullptr;
	if (!Ghost || !Char || !Char->GetMesh()) return;

	FBodyCloneSettings S;
	S.Material = Ghost;
	S.FadeParam = Active->AfterimageFadeParam;
	S.FadeFrom = 1.f;
	S.FadeTo = 0.f;
	S.FadeDuration = Active->AfterimageFadeTime;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ABodyCloneActor* Clone = GetWorld()->SpawnActor<ABodyCloneActor>(ABodyCloneActor::StaticClass(), FTransform::Identity, Params))
	{
		Clone->Init(Char->GetMesh(), S);
	}
}

void UExecutionComponent::SpawnWeapon()
{
	if (!Active || !Active->WeaponClass || !Char || !Char->GetMesh()) return;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Weapon = GetWorld()->SpawnActor<AActor>(Active->WeaponClass, FTransform::Identity, Params);
	if (!Weapon) return;

	Weapon->SetActorEnableCollision(false);
	Weapon->AttachToComponent(Char->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, Active->WeaponHandSocket);

	if (UNiagaraSystem* Ribbon = Active->RibbonVfx.LoadSynchronous())
	{
		RibbonComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Ribbon, Weapon->GetRootComponent(), NAME_None,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
}

void UExecutionComponent::StopRibbon()
{
	if (RibbonComp)
	{
		RibbonComp->Deactivate(); // lets the trail finish fading
		RibbonComp = nullptr;
	}
}

void UExecutionComponent::SpawnHalves(ABaseEnemyCharacter* Victim)
{
	USkeletalMeshComponent* Src = Victim ? Victim->GetMesh() : nullptr;
	if (!Src || !Active) return;

	const FVector Right = Victim->GetActorRightVector();

	auto MakeHalf = [&](const TSoftObjectPtr<UMaterialInterface>& Mat, float Side)
	{
		UMaterialInterface* M = Mat.LoadSynchronous();
		if (!M) return;

		FBodyCloneSettings S;
		S.Material = M;
		S.FadeMaterial = Active->HalfFadeMaterial.LoadSynchronous();
		S.bSimulatePhysics = true;
		S.StartVelocity = Right * Side * Active->HalfSideSpeed + FVector(0.f, 0.f, Active->HalfUpSpeed);
		S.FadeParam = Active->HalfFadeParam;
		S.FadeFrom = 0.f;
		S.FadeTo = Active->HalfFadeMax;
		S.FadeDelay = Active->HalfFadeDelay;
		S.FadeDuration = Active->HalfFadeTime;
		S.SliceSide = Side;
		S.SliceEnabledParam = Active->SliceEnabledParam;
		S.KeepSideParam = Active->KeepSideParam;

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ABodyCloneActor* Clone = GetWorld()->SpawnActor<ABodyCloneActor>(ABodyCloneActor::StaticClass(), FTransform::Identity, Params))
		{
			Clone->Init(Src, S);
		}
	};
	MakeHalf(Active->CutMaterialLeft, -1.f);
	MakeHalf(Active->CutMaterialRight, +1.f);
}

void UExecutionComponent::DoStrike(bool bDissolve)
{
	ABaseEnemyCharacter* Victim = Target.Get();
	if (!Victim) return;

	const FVector Where = Victim->GetActorLocation();

	// Ruin with cut materials: the body is replaced by two falling halves, so copy the pose first
	const bool bCut = !bDissolve && (!Active->CutMaterialLeft.IsNull() || !Active->CutMaterialRight.IsNull());
	if (bCut) SpawnHalves(Victim);

	Victim->ExecuteKill(Char, bDissolve, Active->DissolveTime);

	if (bCut)
	{
		Victim->SetActorHiddenInGame(true); // the halves stand in for the body
		Victim->SetActorEnableCollision(false);
	}

	SpawnVfx(Active->FinishVfx.LoadSynchronous(), Where);

	if (bDissolve)
	{
		UDissolveComponent* Dissolve = Victim->FindComponentByClass<UDissolveComponent>();
		if (!Dissolve)
		{
			Dissolve = NewObject<UDissolveComponent>(Victim, TEXT("Dissolve"));
			Dissolve->RegisterComponent();
		}
		Dissolve->StartDissolve(Active->DissolveTime, Active->DissolveVfx.LoadSynchronous());

		// The ribbon lives in the TargetVfx system and starts with the dissolve
		if (TargetVfxComp && !Active->TargetVfxDissolveBoolParam.IsNone())
		{
			TargetVfxComp->SetVariableBool(Active->TargetVfxDissolveBoolParam, true);
		}
	}
}

void UExecutionComponent::PlayPlayerMontage()
{
	UAnimInstance* Anim = (Char && Char->GetMesh()) ? Char->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = Active ? Active->PlayerMontage.LoadSynchronous() : nullptr;
	if (Anim && Montage)
	{
		Anim->Montage_Play(Montage);
		PlayingMontage = Montage;
	}
}

void UExecutionComponent::PlayVictimMontage(ABaseEnemyCharacter* Victim)
{
	UAnimMontage* Montage = Active ? Active->VictimMontage.LoadSynchronous() : nullptr;
	UAnimInstance* Anim = (Victim && Victim->GetMesh()) ? Victim->GetMesh()->GetAnimInstance() : nullptr;
	if (Anim && Montage)
	{
		Anim->Montage_Play(Montage);
		VictimMontagePlaying = Montage;
	}
}

void UExecutionComponent::FaceEachOther(float DeltaTime)
{
	ABaseEnemyCharacter* Victim = Target.Get();
	if (!Victim || !Char || !Active) return;

	// Both turn on the ground plane only, smoothly, so it reads as a quick look instead of a pop
	auto TurnToward = [&](AActor* Who, const AActor* Toward)
	{
		const FVector Dir = (Toward->GetActorLocation() - Who->GetActorLocation()).GetSafeNormal2D();
		if (Dir.IsNearlyZero()) return;
		const FRotator Goal(0.f, Dir.Rotation().Yaw, 0.f);
		Who->SetActorRotation(FMath::RInterpTo(Who->GetActorRotation(), Goal, DeltaTime, Active->FaceInterpSpeed));
	};
	TurnToward(Char, Victim);
	TurnToward(Victim, Char);
}

void UExecutionComponent::StartChannelShake()
{
	if (!Active || !Active->ChannelShake || !Char) return;

	if (const APlayerController* PC = Cast<APlayerController>(Char->GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			ChannelShakeInstance = PC->PlayerCameraManager->StartCameraShake(Active->ChannelShake, Active->ChannelShakeScale);
		}
	}
}

void UExecutionComponent::StopChannelShake()
{
	if (!ChannelShakeInstance) return;

	if (const APlayerController* PC = Char ? Cast<APlayerController>(Char->GetController()) : nullptr)
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StopCameraShake(ChannelShakeInstance, false); // lets it blend out
		}
	}
	ChannelShakeInstance = nullptr;
}

void UExecutionComponent::SpawnVfx(UNiagaraSystem* System, const FVector& Location) const
{
	if (System)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, Location);
	}
}

// ---------------------------------------------------------------------------
// Ending
// ---------------------------------------------------------------------------

void UExecutionComponent::EndSequence(bool bAborted)
{
	if (Phase == EPhase::None) return;

	StopChannelShake();

	// A finished ability leaves a dead victim, so there is nothing to undo. An aborted one
	// (the player died, the target vanished) must give the victim its body and its AI back.
	if (ABaseEnemyCharacter* Victim = Target.Get())
	{
		Victim->CancelExecuted(); // does nothing for a dead victim
		if (bAborted)
		{
			if (UDissolveComponent* Dissolve = Victim->FindComponentByClass<UDissolveComponent>())
			{
				Dissolve->CancelDissolve();
			}
			if (UAnimInstance* VictimAnim = Victim->GetMesh() ? Victim->GetMesh()->GetAnimInstance() : nullptr)
			{
				if (VictimMontagePlaying) VictimAnim->Montage_Stop(0.2f, VictimMontagePlaying);
			}
		}
	}
	VictimMontagePlaying = nullptr;
	LockAllEnemies(false);

	if (Char)
	{
		if (UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (PlayingMontage) Anim->Montage_Stop(0.2f, PlayingMontage);
		}
		UCharacterMovementComponent* Move = Char->GetCharacterMovement();
		Move->bUseControllerDesiredRotation = bPrevDesiredRotation;
		Move->bOrientRotationToMovement = bPrevOrientToMovement;
		Move->SetMovementMode(MOVE_Walking);
	}
	PlayingMontage = nullptr;

	if (TargetVfxComp)
	{
		TargetVfxComp->Deactivate();
		TargetVfxComp = nullptr;
	}

	StopRibbon();
	if (Weapon)
	{
		Weapon->Destroy(); // no dissolve: it just disappears when the skill ends
		Weapon = nullptr;
	}

	if (Health) Health->SetInvulnerable(false);
	if (Combat) Combat->ExitExecution();

	if (Active)
	{
		CooldownUntil.Add(Active, GetWorld()->GetTimeSeconds() + Active->Cooldown);
	}

	Phase = EPhase::None;
	Active = nullptr;
	Target = nullptr;
	SetComponentTickEnabled(false);
	OnExecutionActiveChanged.Broadcast(false);
}

void UExecutionComponent::HandleOwnerDeath(AActor* Killer)
{
	// The player died mid-ability: release everyone
	if (IsExecuting())
	{
		EndSequence(true);
	}
}
