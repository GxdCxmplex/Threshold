#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Threshold/Combat/CombatTypes.h"
#include "DashAttackData.generated.h"

class UAnimMontage;
class UNiagaraSystem;

/** The sword shown during the dash for one form. */
USTRUCT(BlueprintType)
struct FDashWeapon
{
	GENERATED_BODY()

	/** Spawned in the hand when the dash starts, destroyed when it ends. Needs the two ribbon sockets on its mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSubclassOf<AActor> WeaponClass;

	/** Trail for this sword (can differ per form: gold for Edge, red for Weight). Empty = no trail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UNiagaraSystem> RibbonVfx;

	/** Burst at the start position when the dash begins. Empty = use the asset's default StartVfx. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UNiagaraSystem> StartVfx;

	/** Where the strike lands. Empty = use the asset's default HitVfx. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TSoftObjectPtr<UNiagaraSystem> HitVfx;
};

/** The player's dash attack (DA_DashAttack): a gap-closer that ends in a strike. */
UCLASS(BlueprintType)
class THRESHOLD_API UDashAttackData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** The whole move: windup, strike, recovery. Put an Ability Event notify named "DashHit" on the frame the strike lands. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> Montage;

	// --- Targeting -------------------------------------------------------------

	/** Enemies closer than this are not worth a dash: use a normal attack. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Targeting", meta = (ClampMin = "0.0"))
	float MinRange = 250.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Targeting", meta = (ClampMin = "100.0"))
	float MaxRange = 1200.f;

	/** Half-angle of the cone around where the camera looks in which an enemy is picked (degrees). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Targeting", meta = (ClampMin = "1.0", ClampMax = "180.0"))
	float MaxAngle = 50.f;

	/** With no enemy in the cone, dash this far straight ahead. 0 = do nothing without a target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Targeting", meta = (ClampMin = "0.0"))
	float MissDistance = 450.f;

	// --- Movement --------------------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "100.0"))
	float DashSpeed = 2200.f;

	/** Pause before the body starts moving (lets the montage wind up). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float MoveStartDelay = 0.1f;

	/** Distance from the target where the dash stops. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float StopDistance = 130.f;

	/** Safety: the dash ends after this long even if it has not arrived. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.1"))
	float MaxDashTime = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement", meta = (ClampMin = "0.0"))
	float Cooldown = 1.5f;

	// --- Strike ----------------------------------------------------------------

	/** The strike lands on the "DashHit" notify. If off, it lands the moment the dash arrives. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike")
	bool bHitFromNotify = true;

	/** Safety: if the DashHit notify never fires, the strike lands this long after the dash arrives. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike", meta = (ClampMin = "0.05", EditCondition = "bHitFromNotify"))
	float HitNotifyTimeout = 0.6f;

	/**
	 * Seconds after the strike when the player regains control (the montage blends out), so a normal
	 * attack can follow at once as a combo. Negative = wait for the whole montage.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike")
	float ReleaseAfterStrike = 0.25f;

	/** Multiplies the current form's damage and stagger. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike", meta = (ClampMin = "0.0"))
	float DamageMultiplier = 1.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike", meta = (ClampMin = "0.0"))
	float StaggerMultiplier = 2.f;

	/** Sphere swept in front of the player for the strike. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike", meta = (ClampMin = "10.0"))
	float HitRadius = 90.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Strike", meta = (ClampMin = "0.0"))
	float HitReach = 220.f;

	// --- Weapon ----------------------------------------------------------------

	/** One sword per form. A form with no entry dashes unarmed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	TMap<EThresholdForm, FDashWeapon> Weapons;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FName WeaponHandSocket = TEXT("HandGrip_R");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FName BladeBaseSocket = TEXT("blade_base");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FName BladeTopSocket = TEXT("blade_top");

	/** Vector3 user parameters on the ribbon system, set every frame to the socket positions (world space). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FName RibbonBaseParam = TEXT("BladeBase");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FName RibbonTopParam = TEXT("BladeTop");

	/** The ribbon stops on the "RibbonOff" Ability Event notify. If off (or the notify is missing) it stops when the dash ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	bool bRibbonStopFromNotify = true;

	// --- Feedback --------------------------------------------------------------

	/** Default for forms whose Weapons entry has no StartVfx. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> StartVfx;

	/** Default for forms whose Weapons entry has no HitVfx. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> HitVfx;
};
