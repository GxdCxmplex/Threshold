#include "DashAttackComponent.h"
#include "Threshold/Abilities/DashAttackData.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Threshold/Components/HealthComponent.h"
#include "Threshold/Data/ThresholdFormData.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Combat/ThresholdDamageEvent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "Components/MeshComponent.h"
#include "NiagaraSystem.h"
#include "EngineUtils.h"
#include "Engine/World.h"

UDashAttackComponent::UDashAttackComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // only while dashing
}

void UDashAttackComponent::BeginPlay()
{
	Super::BeginPlay();
	AActor* Owner = GetOwner();
	Char = Cast<ACharacter>(Owner);
	Combat = Owner ? Owner->FindComponentByClass<UPlayerCombatComponent>() : nullptr;
	Camera = Owner ? Owner->FindComponentByClass<UCameraComponent>() : nullptr;
}

FVector UDashAttackComponent::GetAimDirection() const
{
	FVector Dir = Camera ? Camera->GetForwardVector() : (Char ? Char->GetActorForwardVector() : FVector::ForwardVector);
	Dir.Z = 0.f;
	return Dir.GetSafeNormal();
}

ABaseEnemyCharacter* UDashAttackComponent::FindTarget() const
{
	if (!DashData || !Char) return nullptr;

	const FVector Me = Char->GetActorLocation();
	const FVector Aim = GetAimDirection();
	const float MinCos = FMath::Cos(FMath::DegreesToRadians(DashData->MaxAngle));

	ABaseEnemyCharacter* Best = nullptr;
	float BestDot = MinCos;
	for (TActorIterator<ABaseEnemyCharacter> It(GetWorld()); It; ++It)
	{
		ABaseEnemyCharacter* Enemy = *It;
		const UHealthComponent* H = Enemy->FindComponentByClass<UHealthComponent>();
		if (!H || H->IsDead() || Enemy->IsHidden()) continue;

		const FVector To = Enemy->GetActorLocation() - Me;
		const float Dist = To.Size2D();
		if (Dist < DashData->MinRange || Dist > DashData->MaxRange) continue;

		const float Dot = FVector::DotProduct(Aim, To.GetSafeNormal2D());
		if (Dot > BestDot) { BestDot = Dot; Best = Enemy; }
	}
	return Best;
}

bool UDashAttackComponent::TryDash()
{
	if (bActive || !DashData || !Char || !Combat || !Combat->CanStartExecution()) return false;
	if (GetWorld()->GetTimeSeconds() < NextDashTime) return false;

	ABaseEnemyCharacter* Victim = FindTarget();
	if (!Victim && DashData->MissDistance <= 0.f) return false;

	bActive = true;
	bMoving = true;
	bStruck = false;
	StrikeTime = 0.f;
	ArriveTime = -1.f;
	bMontageStarted = false;
	Elapsed = 0.f;
	Target = Victim;
	FixedDir = GetAimDirection();
	MissRemaining = DashData->MissDistance;

	Combat->EnterExecution(); // same lock the finishers use

	UCharacterMovementComponent* Move = Char->GetCharacterMovement();
	Move->StopMovementImmediately();

	const FDashWeapon* StartEntry = GetFormEntry();
	UNiagaraSystem* StartFx = (StartEntry && !StartEntry->StartVfx.IsNull()) ? StartEntry->StartVfx.LoadSynchronous() : DashData->StartVfx.LoadSynchronous();
	if (UNiagaraSystem* Vfx = StartFx)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Vfx, Char->GetActorLocation());
	}

	SpawnWeapon();

	if (UAnimMontage* Montage = DashData->Montage.LoadSynchronous())
	{
		if (UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (Anim->Montage_Play(Montage) > 0.f)
			{
				PlayingMontage = Montage;
				bMontageStarted = true;
			}
		}
	}

	SetComponentTickEnabled(true);
	return true;
}

void UDashAttackComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bActive || !DashData || !Char) { SetComponentTickEnabled(false); return; }

	Elapsed += DeltaTime;
	UpdateRibbon();

	if (bMoving && Elapsed >= DashData->MoveStartDelay)
	{
		FVector Dir = FixedDir;
		float Remaining = MissRemaining;
		ABaseEnemyCharacter* Victim = Target.Get();
		if (Victim)
		{
			const FVector To = Victim->GetActorLocation() - Char->GetActorLocation();
			Dir = To.GetSafeNormal2D();
			Remaining = To.Size2D() - DashData->StopDistance;
		}

		const float Step = FMath::Min(DashData->DashSpeed * DeltaTime, FMath::Max(Remaining, 0.f));
		if (Step > KINDA_SMALL_NUMBER && !Dir.IsNearlyZero())
		{
			FHitResult Hit;
			Char->AddActorWorldOffset(Dir * Step, true, &Hit);
			Char->SetActorRotation(FRotator(0.f, Dir.Rotation().Yaw, 0.f));
			if (!Victim) MissRemaining -= Step;
			if (Hit.bBlockingHit) Remaining = 0.f; // ran into something
			else Remaining -= Step;
		}

		if (Remaining <= 1.f || Elapsed - DashData->MoveStartDelay >= DashData->MaxDashTime)
		{
			bMoving = false;
			ArriveTime = Elapsed;
			if (!DashData->bHitFromNotify) ApplyStrike();
		}
	}

	if (!bMoving)
	{
		// No DashHit notify on the montage? Strike anyway so the dash always does its damage.
		if (!bStruck && ArriveTime >= 0.f && Elapsed - ArriveTime >= DashData->HitNotifyTimeout)
		{
			ApplyStrike();
		}

		bool bDone = false;
		if (bStruck && DashData->ReleaseAfterStrike >= 0.f && Elapsed - StrikeTime >= DashData->ReleaseAfterStrike)
		{
			bDone = true; // control returns early: the next attack chains as a combo
		}
		else if (bMontageStarted)
		{
			UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr;
			bDone = !(Anim && PlayingMontage && Anim->Montage_IsPlaying(PlayingMontage));
		}
		else
		{
			bDone = Elapsed > DashData->MoveStartDelay + 0.2f;
		}
		if (bDone) EndDash();
	}
}

void UDashAttackComponent::HandleAbilityEvent(FName EventName)
{
	if (!bActive) return;
	if (EventName == TEXT("DashHit")) ApplyStrike();
	else if (EventName == TEXT("RibbonOff")) StopRibbon();
}

const FDashWeapon* UDashAttackComponent::GetFormEntry() const
{
	const UThresholdFormData* Form = Combat ? Combat->GetCurrentForm() : nullptr;
	return (Form && DashData) ? DashData->Weapons.Find(Form->Form) : nullptr;
}

void UDashAttackComponent::SpawnWeapon()
{
	const FDashWeapon* Entry = GetFormEntry();
	if (!Entry || !Entry->WeaponClass || !Char || !Char->GetMesh()) return;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Weapon = GetWorld()->SpawnActor<AActor>(Entry->WeaponClass, FTransform::Identity, Params);
	if (!Weapon) return;

	Weapon->SetActorEnableCollision(false);
	Weapon->AttachToComponent(Char->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, DashData->WeaponHandSocket);

	if (UNiagaraSystem* Ribbon = Entry->RibbonVfx.LoadSynchronous())
	{
		RibbonComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Ribbon, Weapon->GetRootComponent(), NAME_None,
			FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
	}
}

void UDashAttackComponent::UpdateRibbon()
{
	if (!RibbonComp || !Weapon || !DashData) return;
	if (const UMeshComponent* Blade = Weapon->FindComponentByClass<UMeshComponent>())
	{
		if (!DashData->RibbonBaseParam.IsNone())
			RibbonComp->SetVariableVec3(DashData->RibbonBaseParam, Blade->GetSocketLocation(DashData->BladeBaseSocket));
		if (!DashData->RibbonTopParam.IsNone())
			RibbonComp->SetVariableVec3(DashData->RibbonTopParam, Blade->GetSocketLocation(DashData->BladeTopSocket));
	}
}

void UDashAttackComponent::StopRibbon()
{
	if (RibbonComp)
	{
		RibbonComp->Deactivate(); // the trail fades out on its own
		RibbonComp = nullptr;
	}
}

void UDashAttackComponent::ApplyStrike()
{
	if (bStruck || !DashData || !Char) return;
	bStruck = true;
	StrikeTime = Elapsed;
	if (!DashData->bRibbonStopFromNotify) StopRibbon(); // trail ends with the strike

	const UThresholdFormData* Form = Combat ? Combat->GetCurrentForm() : nullptr;
	if (!Form) return;

	const FVector Start = Char->GetActorLocation();
	const FVector Forward = Char->GetActorForwardVector();
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(DashStrike), false, Char);
	GetWorld()->SweepMultiByObjectType(Hits, Start, Start + Forward * DashData->HitReach, FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(DashData->HitRadius), Params);

	TSet<AActor*> Done;
	for (const FHitResult& Hit : Hits)
	{
		ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(Hit.GetActor());
		if (!Enemy || Done.Contains(Enemy)) continue;
		Done.Add(Enemy);

		FThresholdDamageEvent Event;
		Event.Form = Form->Form;
		Event.Alignment = Form->Alignment;
		Event.StaggerPower = Form->StaggerPower * DashData->StaggerMultiplier;
		Event.HitLocation = Hit.ImpactPoint.IsNearlyZero() ? Enemy->GetActorLocation() : FVector(Hit.ImpactPoint);
		Event.HitDirection = (Enemy->GetActorLocation() - Start).GetSafeNormal2D();

		Enemy->TakeDamage(Form->BaseDamage * DashData->DamageMultiplier, Event, Char->GetController(), Char);

		const FDashWeapon* HitEntry = GetFormEntry();
		UNiagaraSystem* HitFx = (HitEntry && !HitEntry->HitVfx.IsNull()) ? HitEntry->HitVfx.LoadSynchronous() : DashData->HitVfx.LoadSynchronous();
		if (UNiagaraSystem* Vfx = HitFx)
		{
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Vfx, Event.HitLocation);
		}
	}
}

void UDashAttackComponent::EndDash()
{
	if (!bActive) return;

	if (Char)
	{
		if (UAnimInstance* Anim = Char->GetMesh() ? Char->GetMesh()->GetAnimInstance() : nullptr)
		{
			if (PlayingMontage && Anim->Montage_IsPlaying(PlayingMontage)) Anim->Montage_Stop(0.15f, PlayingMontage);
		}
	}
	PlayingMontage = nullptr;

	StopRibbon();
	if (Weapon)
	{
		Weapon->Destroy(); // disappears when the dash ends
		Weapon = nullptr;
	}

	bActive = false;
	bMoving = false;
	Target = nullptr;
	NextDashTime = GetWorld()->GetTimeSeconds() + (DashData ? DashData->Cooldown : 0.f);
	if (Combat) Combat->ExitExecution();
	SetComponentTickEnabled(false);
}
