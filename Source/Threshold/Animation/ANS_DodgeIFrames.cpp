#include "ANS_DodgeIFrames.h"
#include "Threshold/Components/HealthComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UANS_DodgeIFrames::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Health = Owner->FindComponentByClass<UHealthComponent>())
		{
			Health->SetInvulnerable(true);
		}
	}
}

void UANS_DodgeIFrames::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Health = Owner->FindComponentByClass<UHealthComponent>())
		{
			Health->SetInvulnerable(false);
		}
	}
}
