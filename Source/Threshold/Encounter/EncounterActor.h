#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EncounterActor.generated.h"

class UEncounterData;
class UBoxComponent;
class ABaseEnemyCharacter;
class UHealthComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnEncounterEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEncounterWaveStarted, int32, WaveIndex, int32, TotalWaves);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEncounterWaveCleared, int32, WaveIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEncounterEnemiesChanged, int32, Remaining);

UENUM(BlueprintType)
enum class EEncounterState : uint8
{
	Idle,
	WaveDelay,   // breather before a wave
	Spawning,    // enemies of the current wave are appearing
	Active,      // everything has spawned, waiting for the player to thin them out
	Completed,
	Failed
};

/**
 * Place in a level to run a wave-based fight. Fill in an Encounter Data asset, list the spawn points
 * (any actors, e.g. Target Points) and size the start trigger. Walking into the trigger starts it.
 *
 * Everything else reacts through events, so doors, music, the HUD and Vision highlights are
 * Blueprint or UI work with no C++ change:
 *   OnEncounterStarted, OnWaveStarted(index, total), OnEnemiesRemainingChanged(count),
 *   OnWaveCleared(index), OnEncounterCompleted, OnEncounterFailed (the player died).
 */
UCLASS()
class THRESHOLD_API AEncounterActor : public AActor
{
	GENERATED_BODY()

public:
	AEncounterActor();

	/** Starts the encounter (the trigger calls this). Does nothing if it is already running or finished. */
	UFUNCTION(BlueprintCallable, Category = "Encounter")
	void StartEncounter();

	UFUNCTION(BlueprintPure, Category = "Encounter")
	EEncounterState GetState() const { return State; }

	/** Living enemies plus the ones still waiting to spawn in the current wave. */
	UFUNCTION(BlueprintPure, Category = "Encounter")
	int32 GetEnemiesRemaining() const;

	UFUNCTION(BlueprintPure, Category = "Encounter")
	int32 GetCurrentWave() const { return WaveIndex; }

	UFUNCTION(BlueprintPure, Category = "Encounter")
	int32 GetTotalWaves() const;

	UPROPERTY(BlueprintAssignable, Category = "Encounter")
	FOnEncounterEvent OnEncounterStarted;

	UPROPERTY(BlueprintAssignable, Category = "Encounter")
	FOnEncounterWaveStarted OnWaveStarted;

	UPROPERTY(BlueprintAssignable, Category = "Encounter")
	FOnEncounterEnemiesChanged OnEnemiesRemainingChanged;

	UPROPERTY(BlueprintAssignable, Category = "Encounter")
	FOnEncounterWaveCleared OnWaveCleared;

	UPROPERTY(BlueprintAssignable, Category = "Encounter")
	FOnEncounterEvent OnEncounterCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Encounter")
	FOnEncounterEvent OnEncounterFailed;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Encounter")
	TObjectPtr<UBoxComponent> StartTrigger;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TObjectPtr<UEncounterData> Data;

	/** Where enemies appear. Place Target Points (or any actors) in the level and add them here. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Encounter")
	TArray<TObjectPtr<AActor>> SpawnPoints;

	/** Start as soon as the level begins instead of waiting for the trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	bool bAutoStart = false;

	/** Blackboard key that holds the enemy's target (same as in the AI controller). */
	UPROPERTY(EditDefaultsOnly, Category = "Encounter")
	FName TargetKeyName = TEXT("TargetActor");

private:
	UFUNCTION()
	void HandleTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void HandleEnemyDied(ABaseEnemyCharacter* Enemy);

	UFUNCTION()
	void HandlePlayerDeath(AActor* Killer);

	void BeginWave(int32 Index);
	void StartSpawningWave();
	void SpawnNext();
	void SpawnEnemy(TSubclassOf<ABaseEnemyCharacter> EnemyClass);
	void EngageEnemy(TWeakObjectPtr<ABaseEnemyCharacter> Enemy, int32 Attempt);
	void CheckProgress();
	void Finish(bool bSuccess);

	FVector PickSpawnLocation(const AActor* Player, FRotator& OutFacing) const;

	EEncounterState State = EEncounterState::Idle;
	int32 WaveIndex = -1;

	/** Enemies of the current wave that have not spawned yet (shuffled). */
	TArray<TSubclassOf<ABaseEnemyCharacter>> SpawnQueue;
	TArray<TWeakObjectPtr<ABaseEnemyCharacter>> Alive;

	FTimerHandle WaveTimer;
	FTimerHandle SpawnTimer;

	TWeakObjectPtr<AActor> Player;

	UPROPERTY()
	TObjectPtr<UHealthComponent> PlayerHealth;
};
