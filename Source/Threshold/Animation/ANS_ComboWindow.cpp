#include "ANS_ComboWindow.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UANS_ComboWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Combat = Owner->FindComponentByClass<UPlayerCombatComponent>())
		{
			Combat->OpenComboWindow(Animation);
		}
	}
}

void UANS_ComboWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Combat = Owner->FindComponentByClass<UPlayerCombatComponent>())
		{
			Combat->CloseComboWindow(Animation);
		}
	}
}
