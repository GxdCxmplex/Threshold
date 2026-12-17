#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Threshold/Core/TimeSlowSubsystem.h"
#include "ExecutionAbilityData.generated.h"

class UAnimMontage;
class UNiagaraSystem;
class UCameraShakeBase;
class UMaterialInterface;

/** How the finisher plays out. */
UENUM(BlueprintType)
enum class EExecutionStyle : uint8
{
	/** Ruin: teleport behind the target and cut it down. */
	TeleportStrike,
	/** Grace: lift the target with telekinesis, then dissolve it. */
	Telekinesis
};

/** Which enemies the finisher may be used on, compared with the alignment of the form in your hands. */
UENUM(BlueprintType)
enum class EExecutionTargetRule : uint8
{
	Any,
	MatchingAlignment,
	OppositeAlignment
};

/**
 * One finisher ability (DA_Ruin, DA_Grace). Everything that tunes it lives here:
 * the condition, the timings, the effects. The sequence itself is in UExecutionComponent.
 */
UCLASS(BlueprintType)
class THRESHOLD_API UExecutionAbilityData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability")
	EExecutionStyle Style = EExecutionStyle::TeleportStrike;

	// --- Condition -----------------------------------------------------------

	/** The target must be at or below this fraction of its health (0.35 = 35%). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HealthThreshold = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Condition")
	EExecutionTargetRule TargetRule = EExecutionTargetRule::Any;

	/** Farthest distance from the player to the target. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "100.0"))
	float MaxRange = 1500.f;

	/** Aim forgiveness: radius of the sphere swept from the camera through the crosshair. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "1.0"))
	float AimRadius = 80.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Condition", meta = (ClampMin = "0.0"))
	float Cooldown = 6.f;

	// --- Timing (seconds of game time) ----------------------------------------

	/** Pause between pressing the key and the ability starting to act (a small anticipation). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float BeginDelay = 0.2f;

	/** Time after the ability ends before enemies and the player are free again. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Timing", meta = (ClampMin = "0.0"))
	float RecoverTime = 0.4f;

	// --- Teleport strike (Ruin) --------------------------------------------------

	/** How far behind the target the player appears. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike", meta = (ClampMin = "50.0", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float BehindDistance = 130.f;

	/** The cut lands on the "Slice" Ability Event notify in the player montage. If off, it lands StrikeDelay after arriving. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	bool bStrikeFromNotify = true;

	/** Safety: if the notify never fires, cut anyway after this many seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike", meta = (ClampMin = "0.1", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float StrikeNotifyTimeout = 1.5f;

	/** The ribbon stops on the "RibbonOff" Ability Event notify. If off, it stops when the cut lands. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	bool bRibbonStopFromNotify = true;

	/** Time between arriving behind the target and the killing blow (when not using the notify). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike", meta = (ClampMin = "0.0", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float StrikeDelay = 0.35f;

	// --- Ruin: afterimage ----------------------------------------------------------

	/** Ghost material for the copy left where the player vanishes. Needs a scalar FadeAlpha (1 visible, 0 invisible). Empty = no afterimage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Afterimage", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	TSoftObjectPtr<UMaterialInterface> AfterimageMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Afterimage", meta = (ClampMin = "0.05", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float AfterimageFadeTime = 0.6f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Afterimage", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName AfterimageFadeParam = TEXT("FadeAlpha");

	// --- Ruin: weapon ---------------------------------------------------------------

	/** Actor spawned in the hand on the teleport and destroyed when the ability ends. Its mesh must have the two ribbon sockets. Collision is switched off. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	TSubclassOf<AActor> WeaponClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName WeaponHandSocket = TEXT("HandGrip_R");

	/** Ribbon system, attached to the weapon from the teleport until the cut lands. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	TSoftObjectPtr<UNiagaraSystem> RibbonVfx;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName BladeBaseSocket = TEXT("blade_base");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName BladeTopSocket = TEXT("blade_top");

	/** Vector3 user parameters on the ribbon system, set every frame to the two socket positions (world space). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName RibbonBaseParam = TEXT("BladeBase");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Weapon", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName RibbonTopParam = TEXT("BladeTop");

	// --- Ruin: the cut --------------------------------------------------------------

	/** Material for the left / right half of the cut enemy. If both are empty the enemy just dies normally. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	TSoftObjectPtr<UMaterialInterface> CutMaterialLeft;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	TSoftObjectPtr<UMaterialInterface> CutMaterialRight;

	/** Speed the halves are pushed apart (cm/s) and upward. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (ClampMin = "0.0", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float HalfSideSpeed = 180.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (ClampMin = "0.0", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float HalfUpSpeed = 120.f;

	/** Seconds the halves lie there before the fade starts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (ClampMin = "0.0", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float HalfFadeDelay = 3.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (ClampMin = "0.1", EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float HalfFadeTime = 2.f;

	/** Optional death-fade material swapped in when the fade starts. Leave empty if the cut materials already have the fade parameter. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	TSoftObjectPtr<UMaterialInterface> HalfFadeMaterial;

	/** Parameters on the fade material: SliceEnabled (1 for a cut half, 0 otherwise) and KeepSide (-1 left, +1 right; match the slice material). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName SliceEnabledParam = TEXT("SliceEnabled");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName KeepSideParam = TEXT("KeepSide");

	/** Scalar parameter driven from 0 to HalfFadeMax over the fade. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	FName HalfFadeParam = TEXT("BandWidth");

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Teleport Strike|Cut", meta = (EditCondition = "Style == EExecutionStyle::TeleportStrike"))
	float HalfFadeMax = 100000.f;

	// --- Telekinesis (Grace) -----------------------------------------------------

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Telekinesis", meta = (ClampMin = "0.0", EditCondition = "Style == EExecutionStyle::Telekinesis"))
	float LiftHeight = 260.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Telekinesis", meta = (ClampMin = "0.05", EditCondition = "Style == EExecutionStyle::Telekinesis"))
	float LiftTime = 0.9f;

	/** Time the target hangs in the air before it dissolves. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Telekinesis", meta = (ClampMin = "0.0", EditCondition = "Style == EExecutionStyle::Telekinesis"))
	float HoldTime = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Telekinesis", meta = (ClampMin = "0.1", EditCondition = "Style == EExecutionStyle::Telekinesis"))
	float DissolveTime = 1.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> DissolveVfx;

	// --- Facing --------------------------------------------------------------------

	/** The player and the target turn to face each other when the ability starts (Grace keeps it up while the target hangs). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing")
	bool bFaceEachOther = true;

	/** How fast they turn. About 10 is a smooth quarter-second snap; higher is sharper. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Facing", meta = (ClampMin = "1.0", EditCondition = "bFaceEachOther"))
	float FaceInterpSpeed = 10.f;

	// --- Target animation ----------------------------------------------------------

	/**
	 * Plays on the target when the ability starts (struggling in the grip, kneeling, stunned). Default Slot.
	 * If it should last the whole ability, make a section of the montage loop.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Target Animation")
	TSoftObjectPtr<UAnimMontage> VictimMontage;

	// --- Target VFX control (Niagara user parameters) ------------------------------

	/** Bool user parameter set to true on the TargetVfx system when the dissolve starts (starts the ribbon). Leave empty to skip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Target VFX")
	FName TargetVfxDissolveBoolParam = TEXT("DissolveStarted");

	/** Float user parameter on the TargetVfx system, driven 0 to 1 over the dissolve. Leave empty to skip. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Target VFX")
	FName TargetVfxProgressParam = TEXT("DissolveProgress");

	// --- Feedback ------------------------------------------------------------------

	/** Camera shake that runs from the start of the ability until the action ends. Use a shake with no fixed end (or a long one). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSubclassOf<UCameraShakeBase> ChannelShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (ClampMin = "0.0"))
	float ChannelShakeScale = 1.f;

	/** The player's animation: the scythe cut (Ruin) or the raised-hands channel (Grace). Plays in the Default Slot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UAnimMontage> PlayerMontage;

	/** Played at the player when the ability begins (Ruin: the vanish at the start position). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> StartVfx;

	/** Ruin: played where the player arrives. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> ArriveVfx;

	/** Attached to the target for the whole ability (Grace: the telekinetic grip, the glow). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> TargetVfx;

	/** Played at the target at the moment it is killed (the slash, the burst). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSoftObjectPtr<UNiagaraSystem> FinishVfx;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	TSubclassOf<UCameraShakeBase> FinishShake;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback")
	bool bSlowOnFinish = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Feedback", meta = (EditCondition = "bSlowOnFinish"))
	FTimeSlowSettings FinishSlowdown = { 0.25f, 0.03f, 0.15f, 0.3f };
};
