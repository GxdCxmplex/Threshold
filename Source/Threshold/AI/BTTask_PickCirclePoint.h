#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_PickCirclePoint.generated.h"

/**
 * Picks the next point for an enemy circling its target: a short step around the player (not a jump
 * to the far side), at the inner radius for inner-ring enemies and the outer radius for the rest,
 * on the navmesh and clear of other enemies. Writes it to a Vector key; follow with Move To.
 * Radii and step sizes are in Project Settings > Threshold > Combat Director.
 */
UCLASS()
class THRESHOLD_API UBTTask_PickCirclePoint : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_PickCirclePoint();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetKey;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector CirclePointKey;
};
