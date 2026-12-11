#include "VisionTargetComponent.h"
#include "VisionSubsystem.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Data/EnemyCombatData.h"
#include "Components/MeshComponent.h"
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

	if (UWorld* World = GetWorld())
	{
		if (UVisionSubsystem* Vision = World->GetSubsystem<UVisionSubsystem>())
		{
			Vision->RegisterTarget(this);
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
	}
}

void UVisionTargetComponent::SetRevealable(bool bNewRevealable)
{
	if (bRevealable == bNewRevealable) return;
	bRevealable = bNewRevealable;
	ApplyReveal(bVisionOnCached);
}
