#include "AbilityEventNotify.h"
#include "Threshold/Abilities/ExecutionComponent.h"
#include "Threshold/Abilities/DashAttackComponent.h"
#include "Components/SkeletalMeshComponent.h"

void UAbilityEventNotify::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!Owner) return;

	if (UExecutionComponent* Exec = Owner->FindComponentByClass<UExecutionComponent>())
	{
		Exec->HandleAbilityEvent(EventName);
	}
	if (UDashAttackComponent* Dash = Owner->FindComponentByClass<UDashAttackComponent>())
	{
		Dash->HandleAbilityEvent(EventName);
	}
}
