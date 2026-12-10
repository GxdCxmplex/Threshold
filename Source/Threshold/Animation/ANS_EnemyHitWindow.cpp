#include "ANS_EnemyHitWindow.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UANS_EnemyHitWindow::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	if (ABaseEnemyCharacter* Enemy = MeshComp ? Cast<ABaseEnemyCharacter>(MeshComp->GetOwner()) : nullptr)
	{
		Enemy->BeginAttackHit(Animation, Sockets);
	}
}

void UANS_EnemyHitWindow::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (ABaseEnemyCharacter* Enemy = MeshComp ? Cast<ABaseEnemyCharacter>(MeshComp->GetOwner()) : nullptr)
	{
		Enemy->EndAttackHit(Animation);
	}
}
