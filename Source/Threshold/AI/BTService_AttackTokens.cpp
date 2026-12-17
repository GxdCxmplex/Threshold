#include "BTService_AttackTokens.h"
#include "CombatDirectorSubsystem.h"
#include "CombatDirectorSettings.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "AIController.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Bool.h"
#include "Engine/World.h"

UBTService_AttackTokens::UBTService_AttackTokens()
{
	NodeName = TEXT("Attack Tokens");
	Interval = 0.2f;
	RandomDeviation = 0.05f;

	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_AttackTokens, TargetKey), AActor::StaticClass());
	ShouldCircleKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_AttackTokens, ShouldCircleKey));
}

void UBTService_AttackTokens::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BBAsset);
		ShouldCircleKey.ResolveSelectedKey(*BBAsset);
	}
}

void UBTService_AttackTokens::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	AAIController* AI = OwnerComp.GetAIOwner();
	ABaseEnemyCharacter* Enemy = AI ? Cast<ABaseEnemyCharacter>(AI->GetPawn()) : nullptr;
	UCombatDirectorSubsystem* Director = AI ? AI->GetWorld()->GetSubsystem<UCombatDirectorSubsystem>() : nullptr;
	if (!BB || !Enemy || !Director) return;

	if (GFrameCounter % 150 == 0)
	{
		if (!TargetKey.IsSet() || !ShouldCircleKey.IsSet())
		{
			UE_LOG(LogTemp, Warning, TEXT("Attack Tokens service on %s: Target key or ShouldCircle key is NOT set on the node."), *Enemy->GetName());
		}
	}

	const AActor* Target = Cast<AActor>(BB->GetValueAsObject(TargetKey.SelectedKeyName));
	Director->Register(Enemy, const_cast<AActor*>(Target));

	const float Engage = GetDefault<UCombatDirectorSettings>()->EngageDistance;
	const bool bNear = Target && FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation()) <= Engage;
	const bool bIdle = Enemy->GetState() == ECombatState::Idle;

	bool bCircle = false;
	if (bNear)
	{
		if (Director->IsInner(Enemy))
		{
			// Inner ring: take the turn if it is free, otherwise circle close and wait
			bCircle = !Director->RequestToken(Enemy) && bIdle;
		}
		else
		{
			bCircle = bIdle; // outer: always circle farther out
		}
	}
	else if (Director->HasToken(Enemy) && Enemy->GetState() != ECombatState::Attacking)
	{
		Director->ReleaseToken(Enemy, false); // lost the player: the turn goes to someone else
	}

	BB->SetValueAsBool(ShouldCircleKey.SelectedKeyName, bCircle);
}

FString UBTService_AttackTokens::GetStaticDescription() const
{
	return FString::Printf(TEXT("%s -> %s"), *TargetKey.SelectedKeyName.ToString(), *ShouldCircleKey.SelectedKeyName.ToString());
}
