#include "ANS_AttackTrail.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraSystem.h"

void UANS_AttackTrail::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Combat = Owner->FindComponentByClass<UPlayerCombatComponent>())
		{
			Combat->BeginTrail(Animation, TrailSockets, OverrideSystem.LoadSynchronous());
		}
	}
}

void UANS_AttackTrail::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr)
	{
		if (auto* Combat = Owner->FindComponentByClass<UPlayerCombatComponent>())
		{
			Combat->EndTrail(Animation);
		}
	}
}
