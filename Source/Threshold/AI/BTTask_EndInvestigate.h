#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BTTask_EndInvestigate.generated.h"

/** Last step of the investigate branch: clears the location key and returns the enemy to Unaware. */
UCLASS()
class THRESHOLD_API UBTTask_EndInvestigate : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EndInvestigate();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual FString GetStaticDescription() const override;

	/** The Vector key to clear (InvestigateLocation). */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector InvestigateKey;
};
