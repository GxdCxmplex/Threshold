#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "TimerManager.h"
#include "BaseEnemyAIController.generated.h"

class UAISenseConfig_Sight;

/**
 * Runs the enemy's Behavior Tree and decides what the enemy knows about the player.
 *
 *   Unaware       -> notices the player only inside its view cone (SightHalfAngle).
 *   Alerted       -> has a target. Sees all around, so dodging behind it doesn't lose it.
 *                    If sight is truly lost (wall, far away) it keeps hunting for MemoryTime,
 *                    then walks to the last known position.
 *   Investigating -> walking to InvestigateKeyName (last known position or damage source).
 *
 * Blackboard keys written here: TargetKeyName (Object) and InvestigateKeyName (Vector).
 */
UCLASS()
class THRESHOLD_API ABaseEnemyAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABaseEnemyAIController();

	/** Called by the enemy when it takes damage from Source. Close = it turns on the attacker, far = it investigates. */
	void NoticeDamage(AActor* Source);

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;

	UFUNCTION()
	void HandleTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	/** Blackboard key (Object, base class Actor) that holds the current target. */
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	FName TargetKeyName = TEXT("TargetActor");

	/** Blackboard key (Vector) with the place to check out. */
	UPROPERTY(EditDefaultsOnly, Category = "AI")
	FName InvestigateKeyName = TEXT("InvestigateLocation");

private:
	void AcquireTarget(AActor* Target);
	void LoseTarget();
	void StartInvestigate(const FVector& Location);
	void SetSightAngle(float HalfAngle);

	class ABaseEnemyCharacter* GetEnemy() const;

	float BaseHalfAngle = 65.f;
	FVector LastKnownLocation = FVector::ZeroVector;
	TWeakObjectPtr<AActor> CurrentTarget;
	FTimerHandle LoseTargetTimer;

	UPROPERTY()
	TObjectPtr<UAISenseConfig_Sight> SightConfig;
};
