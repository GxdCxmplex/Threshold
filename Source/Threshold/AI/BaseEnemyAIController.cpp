#include "BaseEnemyAIController.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Data/EnemyCombatData.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISenseConfig_Sight.h"
#include "Perception/AISense_Sight.h"
#include "Engine/World.h"

ABaseEnemyAIController::ABaseEnemyAIController()
{
	UAIPerceptionComponent* Perception = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Perception"));
	SetPerceptionComponent(*Perception);

	SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
	SightConfig->SightRadius = 1000.f;
	SightConfig->LoseSightRadius = 1300.f;
	SightConfig->PeripheralVisionAngleDegrees = 65.f; // half-angle; replaced from the data asset on possess
	// The player has no team, so neutrals must be detected
	SightConfig->DetectionByAffiliation.bDetectEnemies = true;
	SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
	SightConfig->DetectionByAffiliation.bDetectFriendlies = true;

	Perception->ConfigureSense(*SightConfig);
	Perception->SetDominantSense(SightConfig->GetSenseImplementation());
}

void ABaseEnemyAIController::BeginPlay()
{
	Super::BeginPlay();

	if (UAIPerceptionComponent* Perception = GetPerceptionComponent())
	{
		Perception->OnTargetPerceptionUpdated.AddDynamic(this, &ABaseEnemyAIController::HandleTargetPerceptionUpdated);
	}
}

ABaseEnemyCharacter* ABaseEnemyAIController::GetEnemy() const
{
	return Cast<ABaseEnemyCharacter>(GetPawn());
}

void ABaseEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	// Enemies without a Behavior Tree (e.g. the test dummy) just stand there
	if (const ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(InPawn))
	{
		// Sight comes from the enemy's data asset, so each type can notice differently
		if (const UEnemyCombatData* Data = Enemy->GetCombatData())
		{
			BaseHalfAngle = Data->SightHalfAngle;
			SightConfig->SightRadius = Data->SightRadius;
			SightConfig->LoseSightRadius = FMath::Max(Data->LoseSightRadius, Data->SightRadius);
			SightConfig->PeripheralVisionAngleDegrees = BaseHalfAngle;
			if (UAIPerceptionComponent* Perception = GetPerceptionComponent())
			{
				Perception->ConfigureSense(*SightConfig);
				Perception->RequestStimuliListenerUpdate();
			}
		}

		if (UBehaviorTree* Tree = Enemy->GetBehaviorTree())
		{
			RunBehaviorTree(Tree);
		}
	}
}

void ABaseEnemyAIController::SetSightAngle(float HalfAngle)
{
	if (!SightConfig || FMath::IsNearlyEqual(SightConfig->PeripheralVisionAngleDegrees, HalfAngle)) return;

	SightConfig->PeripheralVisionAngleDegrees = HalfAngle;
	if (UAIPerceptionComponent* Perception = GetPerceptionComponent())
	{
		Perception->ConfigureSense(*SightConfig);
		Perception->RequestStimuliListenerUpdate();
	}
}

// ---------------------------------------------------------------------------
// Awareness
// ---------------------------------------------------------------------------

void ABaseEnemyAIController::HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus)
{
	const APawn* SensedPawn = Cast<APawn>(Actor);

	// Only react to the player
	if (!SensedPawn || !SensedPawn->IsPlayerControlled()) return;

	if (Stimulus.WasSuccessfullySensed())
	{
		AcquireTarget(Actor);
	}
	else if (CurrentTarget.Get() == Actor)
	{
		// Out of sight (wall, too far). Keep hunting for a while, then check the last known spot.
		LastKnownLocation = Stimulus.StimulusLocation;

		const UEnemyCombatData* Data = GetEnemy() ? GetEnemy()->GetCombatData() : nullptr;
		const float Memory = Data ? Data->MemoryTime : 4.f;
		GetWorld()->GetTimerManager().SetTimer(LoseTargetTimer, this, &ABaseEnemyAIController::LoseTarget, Memory, false);
	}
}

void ABaseEnemyAIController::AcquireTarget(AActor* Target)
{
	GetWorld()->GetTimerManager().ClearTimer(LoseTargetTimer);
	CurrentTarget = Target;

	// Once it has seen you it keeps full awareness, so stepping behind it doesn't lose you
	SetSightAngle(180.f);

	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsObject(TargetKeyName, Target);
		BB->ClearValue(InvestigateKeyName);
	}
	if (ABaseEnemyCharacter* Enemy = GetEnemy())
	{
		Enemy->SetCombatTarget(Target);
		Enemy->SetAwareness(EEnemyAwareness::Alerted);
	}
}

void ABaseEnemyAIController::LoseTarget()
{
	CurrentTarget = nullptr;
	SetSightAngle(BaseHalfAngle); // back to the narrow cone

	if (ABaseEnemyCharacter* Enemy = GetEnemy())
	{
		Enemy->SetCombatTarget(nullptr);
	}
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->ClearValue(TargetKeyName);
	}
	StartInvestigate(LastKnownLocation);
}

void ABaseEnemyAIController::StartInvestigate(const FVector& Location)
{
	if (UBlackboardComponent* BB = GetBlackboardComponent())
	{
		BB->SetValueAsVector(InvestigateKeyName, Location);
	}
	if (ABaseEnemyCharacter* Enemy = GetEnemy())
	{
		Enemy->SetAwareness(EEnemyAwareness::Investigating);
	}
}

void ABaseEnemyAIController::NoticeDamage(AActor* Source)
{
	const APawn* SourcePawn = Cast<APawn>(Source);
	if (!SourcePawn || !SourcePawn->IsPlayerControlled() || !GetBlackboardComponent()) return;
	if (CurrentTarget.IsValid()) return; // already hunting

	ABaseEnemyCharacter* Enemy = GetEnemy();
	const UEnemyCombatData* Data = Enemy ? Enemy->GetCombatData() : nullptr;
	const float NoticeRadius = Data ? Data->DamageNoticeRadius : 500.f;

	if (FVector::Dist2D(Enemy->GetActorLocation(), Source->GetActorLocation()) <= NoticeRadius)
	{
		// Hit by someone right next to it: it knows who, even from behind
		AcquireTarget(Source);
	}
	else
	{
		// Hit from far away: go and look
		StartInvestigate(Source->GetActorLocation());
	}
}
