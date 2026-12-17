#include "BTTask_PickCirclePoint.h"
#include "CombatDirectorSubsystem.h"
#include "CombatDirectorSettings.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/BlackboardData.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Object.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Vector.h"

UBTTask_PickCirclePoint::UBTTask_PickCirclePoint()
{
	NodeName = TEXT("Pick Circle Point");
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_PickCirclePoint, TargetKey), AActor::StaticClass());
	CirclePointKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_PickCirclePoint, CirclePointKey));
}

void UBTTask_PickCirclePoint::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	if (const UBlackboardData* BBAsset = GetBlackboardAsset())
	{
		TargetKey.ResolveSelectedKey(*BBAsset);
		CirclePointKey.ResolveSelectedKey(*BBAsset);
	}
}

EBTNodeResult::Type UBTTask_PickCirclePoint::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	AAIController* AI = OwnerComp.GetAIOwner();
	ABaseEnemyCharacter* Enemy = AI ? Cast<ABaseEnemyCharacter>(AI->GetPawn()) : nullptr;
	UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
	const AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(TargetKey.SelectedKeyName)) : nullptr;
	UCombatDirectorSubsystem* Director = Enemy ? Enemy->GetWorld()->GetSubsystem<UCombatDirectorSubsystem>() : nullptr;
	UNavigationSystemV1* Nav = Enemy ? UNavigationSystemV1::GetCurrent(Enemy->GetWorld()) : nullptr;
	if (!Enemy || !Target || !Director || !Nav)
	{
		UE_LOG(LogTemp, Warning, TEXT("Pick Circle Point failed: enemy %d, target %d (check the Target key on the node), director %d, navigation %d"),
			Enemy != nullptr, Target != nullptr, Director != nullptr, Nav != nullptr);
		return EBTNodeResult::Failed;
	}

	const UCombatDirectorSettings* Settings = GetDefault<UCombatDirectorSettings>();
	const FVector TargetLoc = Target->GetActorLocation();
	const FVector MyLoc = Enemy->GetActorLocation();

	// Where the enemy is on the ring right now
	const float CurrentAngle = FMath::Atan2(MyLoc.Y - TargetLoc.Y, MyLoc.X - TargetLoc.X);
	const float BaseRadius = Director->IsInner(Enemy) ? Settings->InnerRadius : Settings->OuterRadius;
	float Dir = Director->GetCircleDir(Enemy);

	bool bFound = false;
	FVector Best = FVector::ZeroVector;
	FVector Fallback = FVector::ZeroVector;
	bool bHaveFallback = false;

	for (int32 Attempt = 0; Attempt < 8 && !bFound; ++Attempt)
	{
		// After a few failures try the other direction (something is in the way)
		if (Attempt == 4) Dir = -Dir;

		const float Step = FMath::DegreesToRadians(FMath::FRandRange(Settings->StepMinDegrees, Settings->StepMaxDegrees));
		const float Angle = CurrentAngle + Dir * Step;
		const float Radius = BaseRadius + FMath::FRandRange(-Settings->RadiusJitter, Settings->RadiusJitter);

		FVector Candidate = TargetLoc + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
		Candidate.Z = MyLoc.Z;

		FNavLocation Projected;
		if (!Nav->ProjectPointToNavigation(Candidate, Projected, FVector(200.f, 200.f, 400.f))) continue;

		if (!bHaveFallback) { Fallback = Projected.Location; bHaveFallback = true; }
		if (Director->IsSpotClear(Enemy, Projected.Location, Settings->MinSeparation))
		{
			Best = Projected.Location;
			bFound = true;
		}
	}

	if (!bFound && bHaveFallback)
	{
		Best = Fallback; // crowded: still keep moving rather than stand there
		bFound = true;
	}
	if (!bFound)
	{
		UE_LOG(LogTemp, Warning, TEXT("Pick Circle Point: no navmesh point found around the target for %s"), *Enemy->GetName());
		return EBTNodeResult::Failed;
	}

	Director->SetCircleDir(Enemy, Dir);
	BB->SetValueAsVector(CirclePointKey.SelectedKeyName, Best);
	return EBTNodeResult::Succeeded;
}

FString UBTTask_PickCirclePoint::GetStaticDescription() const
{
	return FString::Printf(TEXT("Circle %s -> %s"), *TargetKey.SelectedKeyName.ToString(), *CirclePointKey.SelectedKeyName.ToString());
}
