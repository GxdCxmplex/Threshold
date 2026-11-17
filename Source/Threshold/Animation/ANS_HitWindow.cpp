#include "ANS_HitWindow.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UANS_HitWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Combat = Owner->FindComponentByClass<UPlayerCombatComponent>())
		{
			Combat->BeginHitWindow(Animation, HitSockets);
		}
	}
}

void UANS_HitWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Combat = Owner->FindComponentByClass<UPlayerCombatComponent>())
		{
			Combat->EndHitWindow(Animation);
		}
	}
}
