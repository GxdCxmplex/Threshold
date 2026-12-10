#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "BehaviorTree/BehaviorTreeTypes.h"
#include "BTTask_EnemyAttack.generated.h"

class ABaseEnemyCharacter;

/**
 * Starts the enemy's attack and stays in progress until the attack montage ends.
 * Succeeds when the attack finishes, fails if it was cancelled (stagger, death).
 * One instance of this node exists per AI (bCreateNodeInstance), so it can hold its own state.
 */
UCLASS()
class THRESHOLD_API UBTTask_EnemyAttack : public UBTTaskNode
{
	GENERATED_BODY()

public:
	UBTTask_EnemyAttack();

	virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
	virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
	virtual FString GetStaticDescription() const override;

	/** Blackboard key holding the target actor. */
	UPROPERTY(EditAnywhere, Category = "Blackboard")
	FBlackboardKeySelector TargetKey;

private:
	void HandleAttackFinished(bool bInterrupted);
	void Unbind();

	TWeakObjectPtr<ABaseEnemyCharacter> Enemy;
	TWeakObjectPtr<UBehaviorTreeComponent> BTComp;
	FDelegateHandle FinishedHandle;
};
