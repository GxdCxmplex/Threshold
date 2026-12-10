#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_FindWanderPoint.generated.h"

/**
 * Picks a random reachable point on the navmesh around the enemy and writes it to a
 * Vector blackboard key. Follow it with Move To to make the enemy wander.
 */
UCLASS()
class THRESHOLD_API UBTTask_FindWanderPoint : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_FindWanderPoint();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

	/** Vector key that receives the point. */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector WanderLocationKey;

	UPROPERTY(EditAnywhere, Category = "Wander", meta = (ClampMin = "50.0"))
	float Radius = 800.f;
};
