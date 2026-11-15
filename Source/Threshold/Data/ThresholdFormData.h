#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Threshold/Combat/CombatTypes.h"
#include "ThresholdFormData.generated.h"

class UAnimMontage;
class UCameraShakeBase;
class UNiagaraSystem;
class USoundBase;

/**
 * One asset per weapon form (DA_Form_Edge, DA_Form_Weight, ...).
 * Combat code reads numbers from here, so tuning never needs a recompile
 * and designers can iterate in the editor.
 */
UCLASS(BlueprintType)
class THRESHOLD_API UThresholdFormData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	EThresholdForm Form = EThresholdForm::Edge;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	// --- Combat numbers ---------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float BaseDamage = 20.f;

	/** Multiplier applied to montage play rate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.1"))
	float AttackSpeed = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float AttackRange = 200.f;

	/** How much stagger this form builds on the target per hit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float StaggerPower = 10.f;

	// --- Game feel (data-driven so each form feels different) -------------

	/** Seconds the attacker/target freeze on impact. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feel", meta = (ClampMin = "0.0"))
	float HitstopDuration = 0.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feel")
	TSubclassOf<UCameraShakeBase> HitCameraShake;

	// --- Animation and presentation (soft refs, loaded on demand) ---------

	/** Attack chain for this form. Keep to 2 attacks per form. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TArray<TSoftObjectPtr<UAnimMontage>> AttackMontages;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> TransformMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<USoundBase> ImpactSound;
};
