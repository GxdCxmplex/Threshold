#include "BTTask_FindWanderPoint.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"

UBTTask_FindWanderPoint::UBTTask_FindWanderPoint()
{
	NodeName = TEXT("Find Wander Point");
	WanderLocationKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindWanderPoint, WanderLocationKey));
}

void UBTTask_FindWanderPoint::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		WanderLocationKey.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_FindWanderPoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	UNavigationSystemV1* Nav = Pawn ? UNavigationSystemV1::GetCurrent(Pawn->GetWorld()) : nullptr;
	if (!Nav || !BB) return EBTNodeResult::Failed;

	FNavLocation Result;
	if (!Nav->GetRandomReachablePointInRadius(Pawn->GetActorLocation(), Radius, Result))
	{
		return EBTNodeResult::Failed; // no navmesh here
	}

	BB->SetValueAsVector(WanderLocationKey.SelectedKeyName, Result.Location);
	return EBTNodeResult::Succeeded;
}

FString UBTTask_FindWanderPoint::GetStaticDescription() const
{
	return FString::Printf(TEXT("Random point within %.0f -> %s"), Radius, *WanderLocationKey.SelectedKeyName.ToString());
}
