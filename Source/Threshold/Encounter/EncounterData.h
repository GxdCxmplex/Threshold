#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EncounterData.generated.h"

class ABaseEnemyCharacter;
class UNiagaraSystem;

/** One kind of enemy in a wave, and how many of it. */
USTRUCT(BlueprintType)
struct FEncounterSpawn
{
	GENERATED_BODY()

	/** The enemy Blueprint (carries its combat data asset, so a demonic and an angelic zombie are two classes or two data assets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<ABaseEnemyCharacter> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "1"))
	int32 Count = 1;
};

/** One wave of an encounter. */
USTRUCT(BlueprintType)
struct FEncounterWave
{
	GENERATED_BODY()

	/** Shown by the HUD later ("Wave 2", "The Chosen"). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FText Label;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FEncounterSpawn> Enemies;

	/** Pause before this wave starts spawning (a breather for the player). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float DelayBeforeWave = 1.5f;

	/** Seconds between enemies of this wave appearing. 0 = all at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0"))
	float SpawnInterval = 0.5f;

	/**
	 * The NEXT wave starts when this many of this wave are still alive (0 = wait until all are dead).
	 * Raise it to keep the pressure on instead of letting the player finish off the last one in peace.
	 * Ignored for the last wave, which must be cleared completely.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0"))
	int32 NextWaveWhenAliveAtMost = 0;
};

/** The waves of one encounter (DA_Encounter_Arena01). The EncounterActor placed in the level runs it. */
UCLASS(BlueprintType)
class THRESHOLD_API UEncounterData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Encounter")
	TArray<FEncounterWave> Waves;

	/** Spawn points closer than this to the player are skipped (unless all are closer). Stops enemies popping up in your face. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning", meta = (ClampMin = "0.0"))
	float MinSpawnDistanceFromPlayer = 800.f;

	/** Random spread around the spawn point so a group does not stack on one spot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning", meta = (ClampMin = "0.0"))
	float SpawnSpread = 120.f;

	/** Played at each enemy's spawn location (a rift, a flash). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning")
	TSoftObjectPtr<UNiagaraSystem> SpawnVfx;

	/** Spawned enemies start aware of the player and come for them. Off = they spawn unaware and wander. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning")
	bool bEnemiesStartAlerted = true;
};
