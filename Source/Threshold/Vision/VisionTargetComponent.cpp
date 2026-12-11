#include "VisionTargetComponent.h"
#include "VisionSubsystem.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Data/EnemyCombatData.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"

UVisionTargetComponent::UVisionTargetComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UVisionTargetComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bKindFromEnemyAlignment)
	{
		if (const ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(GetOwner()))
		{
			if (const UEnemyCombatData* Data = Enemy->GetCombatData())
			{
				switch (Data->Alignment)
				{
				case EThresholdAlignment::Demonic: Kind = EVisionKind::Demonic; break;
				case EThresholdAlignment::Angelic: Kind = EVisionKind::Angelic; break;
				default: break; // Neutral keeps the Kind set on the component
				}
			}
		}
	}

	SetupVisionOnlyEffects();

	if (UWorld* World = GetWorld())
	{
		if (UVisionSubsystem* Vision = World->GetSubsystem<UVisionSubsystem>())
		{
			Vision->RegisterTarget(this);
		}
	}
}

void UVisionTargetComponent::SetupVisionOnlyEffects()
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	// The component's own settings win; otherwise an enemy's data asset provides them
	UNiagaraSystem* Aura = AuraSystem;
	UMaterialInterface* Overlay = OverlayMaterial;
	if (const ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(Owner))
	{
		if (const UEnemyCombatData* Data = Enemy->GetCombatData())
		{
			if (!Aura) Aura = Data->VisionAura.LoadSynchronous();
			if (!Overlay) Overlay = Data->VisionOverlay.LoadSynchronous();
		}
	}
	ActiveOverlay = Overlay;

	if (Aura)
	{
		USceneComponent* AttachTo = Owner->FindComponentByClass<USkeletalMeshComponent>();
		if (!AttachTo) AttachTo = Owner->GetRootComponent();
		if (AttachTo)
		{
			// Created switched off: it only exists while Vision is on
			AuraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Aura, AttachTo, NAME_None,
				FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
				/*bAutoDestroy*/ false, /*bAutoActivate*/ false);
			if (AuraComp) AuraComp->SetVisibility(false);
		}
	}
}

void UVisionTargetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UVisionSubsystem* Vision = World->GetSubsystem<UVisionSubsystem>())
		{
			Vision->UnregisterTarget(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UVisionTargetComponent::ApplyReveal(bool bVisionOn)
{
	bVisionOnCached = bVisionOn;

	AActor* Owner = GetOwner();
	if (!Owner) return;

	const bool bShow = bVisionOn && bRevealable;

	TInlineComponentArray<UMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetCustomDepthStencilValue(static_cast<int32>(Kind));
		Mesh->SetRenderCustomDepth(bShow);
		if (ActiveOverlay)
		{
			Mesh->SetOverlayMaterial(bShow ? ActiveOverlay.Get() : nullptr);
		}
	}

	if (AuraComp)
	{
		if (bShow)
		{
			AuraComp->SetVisibility(true);
			AuraComp->Activate(true);
		}
		else
		{
			AuraComp->Deactivate();
			AuraComp->SetVisibility(false);
		}
	}
}

void UVisionTargetComponent::SetRevealable(bool bNewRevealable)
{
	if (bRevealable == bNewRevealable) return;
	bRevealable = bNewRevealable;
	ApplyReveal(bVisionOnCached);
}
