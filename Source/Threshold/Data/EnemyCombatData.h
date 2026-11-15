#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Threshold/Combat/CombatTypes.h"
#include "EnemyCombatData.generated.h"

/**
 * One asset per enemy type (DA_Enemy_Possessed, DA_Enemy_Bound, ...).
 * Compatibility is meant to change how a fight plays out, not just add
 * a few percent of damage: 0 = ineffective, 1 = normal, >1 = effective.
 */
UCLASS(BlueprintType)
class THRESHOLD_API UEnemyCombatData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float MoveSpeed = 350.f;

	/** Stagger meter capacity. Staggered when it fills. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1.0"))
	float StaggerThreshold = 50.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = "0.0"))
	float AttackDamage = 10.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = "0.0"))
	float AttackRange = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = "0.0"))
	float AttackCooldown = 2.f;

	/** Per-form effectiveness. Missing forms default to 1.0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compatibility")
	TMap<EThresholdForm, float> FormEffectiveness;

	UFUNCTION(BlueprintPure, Category = "Compatibility")
	float GetEffectiveness(EThresholdForm Form) const
	{
		const float* Found = FormEffectiveness.Find(Form);
		return Found ? *Found : 1.f;
	}
};
