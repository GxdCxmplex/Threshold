#include "BTTask_EnemyAttack.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"

UBTTask_EnemyAttack::UBTTask_EnemyAttack()
{
	NodeName = TEXT("Enemy Attack");
	bCreateNodeInstance = true; // per-AI state (delegate handle, owner)

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_EnemyAttack, TargetKey), AActor::StaticClass());
}

void UBTTask_EnemyAttack::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);

	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_EnemyAttack::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	ABaseEnemyCharacter* EnemyPawn = AI ? Cast<ABaseEnemyCharacter>(AI->GetPawn()) : nullptr;
	if (!EnemyPawn) return EBTNodeResult::Failed;

	AActor* Target = nullptr;
	if (const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
	{
		Target = Cast<AActor>(BB->GetValueAsObject(TargetKey.SelectedKeyName));
	}

	Enemy = EnemyPawn;
	BTComp = &OwnerComp;
	FinishedHandle = EnemyPawn->OnAttackFinishedNative.AddUObject(this, &UBTTask_EnemyAttack::HandleAttackFinished);

	if (!EnemyPawn->StartAttack(Target))
	{
		Unbind();
		return EBTNodeResult::Failed;
	}
	return EBTNodeResult::InProgress;
}

EBTNodeResult::Type UBTTask_EnemyAttack::AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	// Unbind first so the cancel below doesn't try to finish a task that is already aborting
	ABaseEnemyCharacter* EnemyPawn = Enemy.Get();
	Unbind();
	if (EnemyPawn)
	{
		EnemyPawn->CancelAttack();
	}
	return EBTNodeResult::Aborted;
}

void UBTTask_EnemyAttack::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
	Unbind();
	Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

void UBTTask_EnemyAttack::HandleAttackFinished(bool bInterrupted)
{
	if (UBehaviorTreeComponent* Comp = BTComp.Get())
	{
		FinishLatentTask(*Comp, bInterrupted ? EBTNodeResult::Failed : EBTNodeResult::Succeeded);
	}
}

void UBTTask_EnemyAttack::Unbind()
{
	if (ABaseEnemyCharacter* EnemyPawn = Enemy.Get())
	{
		EnemyPawn->OnAttackFinishedNative.Remove(FinishedHandle);
	}
	FinishedHandle.Reset();
}

FString UBTTask_EnemyAttack::GetStaticDescription() const
{
	return FString::Printf(TEXT("Attack target: %s"), *TargetKey.SelectedKeyName.ToString());
}
