#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "BTService_AttackTokens.generated.h"

/**
 * Put this on the Behavior Tree's combat selector (next to Update Combat State).
 * Registers the enemy with the Combat Director, asks for an attack token while the enemy is close
 * to its target, and writes ShouldCircle: true while it is close but has no token. A decorator on
 * ShouldCircle sends such enemies to the circling branch (EQS point, Move To, Wait).
 */
UCLASS()
class THRESHOLD_API UBTService_AttackTokens : public UBTService
{
	GENERATED_BODY()

public:
	UBTService_AttackTokens();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
	virtual FString GetStaticDescription() const override;

	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetKey;

	/** Bool key written by this service. */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector ShouldCircleKey;
};
