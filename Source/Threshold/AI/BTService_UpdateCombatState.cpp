#include "BTService_UpdateCombatState.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Components/HealthComponent.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"

UBTService_UpdateCombatState::UBTService_UpdateCombatState()
{
	NodeName = TEXT("Update Combat State");
	Interval = 0.15f;
	RandomDeviation = 0.03f;

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_UpdateCombatState, TargetKey), AActor::StaticClass());
	CanAttackKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_UpdateCombatState, CanAttackKey));
}

void UBTService_UpdateCombatState::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BBAsset);
		CanAttackKey.ResolveSelectedKey(*BBAsset);
	}
}

void UBTService_UpdateCombatState::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AAIController* AI = OwnerComp.GetAIOwner();
	ABaseEnemyCharacter* Enemy = AI ? Cast<ABaseEnemyCharacter>(AI->GetPawn()) : nullptr;
	if (!BB) return;

	const AActor* Target = Cast<AActor>(BB->GetValueAsObject(TargetKey.SelectedKeyName));

	// Target died: forget it so the enemy goes back to wandering
	if (Target)
	{
		if (const UHealthComponent* TargetHealth = Target->FindComponentByClass<UHealthComponent>())
		{
			if (TargetHealth->IsDead())
			{
				BB->ClearValue(TargetKey.SelectedKeyName);
				if (Enemy) Enemy->SetAwareness(EEnemyAwareness::Unaware);
				BB->SetValueAsBool(CanAttackKey.SelectedKeyName, false);
				return;
			}
		}
	}
	const bool bCanAttack = Enemy && Target && Enemy->CanAttackTarget(Target);
	BB->SetValueAsBool(CanAttackKey.SelectedKeyName, bCanAttack);
}

FString UBTService_UpdateCombatState::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s -> %s"), *TargetKey.SelectedKeyName.ToString(), *CanAttackKey.SelectedKeyName.ToString());
}
