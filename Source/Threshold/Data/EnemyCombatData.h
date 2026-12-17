#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Threshold/Combat/CombatTypes.h"
#include "Threshold/Combat/AlignmentTypes.h"
#include "EnemyCombatData.generated.h"

class UAnimMontage;
class UNiagaraSystem;
class UMaterialInterface;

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
	// --- Identity ---------------------------------------------------------

	/** Demonic or angelic. Vision outlines it in that colour; abilities can favour one side. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	EThresholdAlignment Alignment = EThresholdAlignment::Demonic;

	/** Bosses and elites can opt out of finishers (Ruin / Grace). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity")
	bool bExecutable = true;

	/** Niagara aura that exists only while Threshold Vision is on (a halo for angels, smoke for demons...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity|Vision")
	TSoftObjectPtr<UNiagaraSystem> VisionAura;

	/** Overlay material on the enemy's meshes while Vision is on (rim light, runes, glow...). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Identity|Vision")
	TSoftObjectPtr<UMaterialInterface> VisionOverlay;

	// --- Stats ------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	/** Speed while chasing the player (the "alerted" speed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float MoveSpeed = 350.f;

	/** Speed while walking to a noise or last known position. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float InvestigateSpeed = 220.f;

	/** Speed while wandering, before the enemy has noticed the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.0"))
	float WanderSpeed = 120.f;

	// --- Senses -----------------------------------------------------------

	/** How far the enemy notices the player. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "0.0"))
	float SightRadius = 1000.f;

	/** The player must get this far away before the enemy gives up. Keep it above SightRadius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "0.0"))
	float LoseSightRadius = 1300.f;

	/** Seconds the enemy keeps hunting after it truly loses sight (wall, far away), before it walks to the last known spot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "0.0"))
	float MemoryTime = 4.f;

	/** Hit by the player closer than this: the enemy turns on them at once. Farther: it investigates the spot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "0.0"))
	float DamageNoticeRadius = 500.f;

	/** Half of the view cone in degrees: 65 = 130 degrees in front. 180 = sees all around. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Senses", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float SightHalfAngle = 65.f;

	// --- Stagger ----------------------------------------------------------

	/** Stagger meter capacity. The enemy is staggered when it fills. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stagger", meta = (ClampMin = "1.0"))
	float StaggerThreshold = 50.f;

	/** How long a stagger lasts, in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stagger", meta = (ClampMin = "0.0"))
	float StaggerDuration = 1.2f;

	/** The meter drains by this much per second while not staggered. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stagger", meta = (ClampMin = "0.0"))
	float StaggerDecayPerSecond = 15.f;

	// --- Attacks ----------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = "0.0"))
	float AttackDamage = 10.f;

	/** Distance (to the target, on the ground plane) at which the enemy starts an attack. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = "0.0"))
	float AttackRange = 180.f;

	/**
	 * A hit during the wind-up (before the strike window opens) cancels the attack,
	 * but only if the hit's alignment matches this enemy's Alignment.
	 * Once the strike is live it can't be interrupted, only a full stagger stops it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks")
	bool bWindupInterruptible = true;

	/** Seconds after an attack ends before the next one may start. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks", meta = (ClampMin = "0.0"))
	float AttackCooldown = 2.f;

	/**
	 * The attack animation. It needs an ANS_EnemyHitWindow over the frames that can hurt.
	 * The wind-up is simply the part of the animation before that window.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Attacks")
	TSoftObjectPtr<UAnimMontage> AttackMontage;

	// --- Whiff (the player dodged the swing) ------------------------------

	/** Played when a swing hits a dodging player: the enemy overreaches and falls. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Whiff")
	TSoftObjectPtr<UAnimMontage> WhiffMontage;

	/**
	 * A dodge counts as a whiff if the player is in i-frames during the hit window and within
	 * AttackRange + this distance. A good dodge moves the player out of reach, so the swing
	 * never touches them; this is what still catches it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Whiff", meta = (ClampMin = "0.0"))
	float WhiffExtraRange = 200.f;

	/** How long the enemy stays down and open. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Whiff", meta = (ClampMin = "0.1"))
	float WhiffDuration = 2.0f;

	/** Damage multiplier while the enemy is down. The reward for a well-timed dodge. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Whiff", meta = (ClampMin = "1.0"))
	float PunishDamageMultiplier = 1.5f;

	// --- Compatibility ----------------------------------------------------

	/** Per-form effectiveness. Missing forms default to 1.0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Compatibility")
	TMap<EThresholdForm, float> FormEffectiveness;

	UFUNCTION(BlueprintPure, Category = "Compatibility")
	float GetEffectiveness(EThresholdForm Form) const
	{
		const float* Found = FormEffectiveness.Find(Form);
		return Found ? *Found : 1.f;
	}

	// --- Reactions (all optional; missing ones fall back to simple behavior) ---

	/** Small flinch on a hit that doesn't stagger. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> HitReactionMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> StaggerMontage;

	/** If empty, the enemy ragdolls on death. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> DeathMontage;

	/** Seconds the body stays before it is removed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.0"))
	float DeathLifeSpan = 5.f;

	// --- Death fade ------------------------------------------------------------------

	/** After the body has fallen, its materials are swapped for this and it fades out. Empty = it just stays until removed. Not used for the Grace dissolve. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fade")
	TSoftObjectPtr<UMaterialInterface> DeathFadeMaterial;

	/** Seconds the body lies there before the fade starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fade", meta = (ClampMin = "0.0"))
	float DeathFadeDelay = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fade", meta = (ClampMin = "0.1"))
	float DeathFadeTime = 2.f;

	/** Scalar parameter driven from 0 to DeathFadeMax. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fade")
	FName DeathFadeParam = TEXT("BandWidth");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fade")
	float DeathFadeMax = 100000.f;

	/** Set to 0 on the fade material so the whole body fades (the slice looks only apply to Ruin halves). Leave empty to skip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Fade")
	FName DeathFadeSliceParam = TEXT("SliceEnabled");
};
