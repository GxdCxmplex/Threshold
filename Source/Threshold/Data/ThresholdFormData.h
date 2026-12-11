#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Threshold/Combat/CombatTypes.h"
#include "Threshold/Combat/AlignmentTypes.h"
#include "ThresholdFormData.generated.h"

class UAnimMontage;
class UCameraShakeBase;
class UNiagaraSystem;
class USoundBase;
class UTexture2D;

/** A looping Niagara effect that lives on the character while a form is active (arm glow, aura...). */
USTRUCT(BlueprintType)
struct FFormAttachedVfx
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UNiagaraSystem> System;

	/** Socket or bone on the character mesh, e.g. lowerarm_r, hand_l. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName AttachSocket = TEXT("lowerarm_r");

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector LocationOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FRotator RotationOffset = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector Scale = FVector::OneVector;
};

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

	/** HUD / weapon wheel icon. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Passed to Niagara as the user parameter "FormColor" (arm VFX and trails), also usable by UI. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	FLinearColor ThemeColor = FLinearColor::White;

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

	/** Seconds after a hit's swing ends before the next hit of the combo can start. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float AttackCooldown = 0.2f;

	/** After a non-final hit's animation ends, how long the next click still continues the combo. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float ComboGraceTime = 0.4f;

	/** Seconds after the final hit before a new combo can start. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float ComboEndCooldown = 0.5f;

	/** Forward speed applied at the start of each hit (0 = none). Useful with in-place animations. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float LungeSpeed = 0.f;

	// --- Game feel (data-driven so each form feels different) -------------

	/** Seconds the attacker/target freeze on impact. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feel", meta = (ClampMin = "0.0"))
	float HitstopDuration = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage")
	EThresholdAlignment Alignment = EThresholdAlignment::Neutral;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feel")
	TSubclassOf<UCameraShakeBase> HitCameraShake;

	// --- Animation and presentation (soft refs, loaded on demand) ---------

	/** Attack chain for this form, in order. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TArray<TSoftObjectPtr<UAnimMontage>> AttackMontages;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> TransformMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UNiagaraSystem> ImpactEffect;

	/** Ribbon/trail attached to the sockets named on each ANS_AttackTrail notify. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<UNiagaraSystem> AttackTrail;

	/** Effects that stay on the character while this form is equipped. One entry per arm/bone. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TArray<FFormAttachedVfx> ArmVfx;

	/** Scales the impact effect (e.g. a bigger shockwave for heavy forms). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation", meta = (ClampMin = "0.1"))
	float ImpactEffectScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presentation")
	TSoftObjectPtr<USoundBase> ImpactSound;
};
