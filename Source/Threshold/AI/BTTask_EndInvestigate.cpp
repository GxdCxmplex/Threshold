#include "BTTask_EndInvestigate.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"

UBTTask_EndInvestigate::UBTTask_EndInvestigate()
{
	NodeName = TEXT("End Investigate");
	InvestigateKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EndInvestigate, InvestigateKey));
}

void UBTTask_EndInvestigate::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		InvestigateKey.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_EndInvestigate::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	if (UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
	{
		BB->ClearValue(InvestigateKey.SelectedKeyName);
	}
	if (const AAIController* AI = OwnerComp.GetAIOwner())
	{
		if (ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(AI->GetPawn()))
		{
			Enemy->SetAwareness(EEnemyAwareness::Unaware);
		}
	}
	return EBTNodeResult::Succeeded;
}

FString UBTTask_EndInvestigate::GetStaticDescription() const
{
	return FString::Printf(TEXT("Clear %s, become Unaware"), *InvestigateKey.SelectedKeyName.ToString());
}
