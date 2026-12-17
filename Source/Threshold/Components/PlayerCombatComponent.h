#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Threshold/Combat/CombatTypes.h"
#include "PlayerCombatComponent.generated.h"

class UThresholdFormData;
class UDodgeData;
class UAnimMontage;
class UAnimSequenceBase;
class UNiagaraSystem;
class UNiagaraComponent;
class UCameraShakeBase;

/** Fired after the active form changes. Bind from UI or VFX. OldForm can be null on the first call. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnFormChanged, UThresholdFormData*, NewForm, UThresholdFormData*, OldForm);

/**
 * Player melee and dodge.
 *
 * Attacks:
 * - ANS_HitWindow turns the sweep on/off for the sockets listed on the notify.
 * - ANS_ComboWindow marks where the next attack may chain in. A chain only
 *   happens after the current hit has finished, so a swing is never cut off
 *   before it connects.
 * - A short input buffer remembers a click made too early.
 * - Cooldowns: AttackCooldown after each hit, ComboEndCooldown after the final hit.
 * - ComboGraceTime keeps the combo alive for a moment after a hit's montage ends.
 *
 * Forms:
 * - Forms lists every form the player owns; CurrentForm is the starting one.
 * - Switching is allowed from Idle or Recovering (cancels the combo), plays the
 *   new form's TransformMontage in the Transforming state, and fires OnFormChanged.
 *
 * Dodge:
 * - Direction comes from movement input relative to the character's facing,
 *   snapped to forward/back/left/right. No input steps backwards.
 * - Allowed from Idle or Recovering (cancels the rest of an attack).
 * - ANS_DodgeIFrames provides the invulnerability window.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UPlayerCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UPlayerCombatComponent();

	virtual void InitializeComponent() override;
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool TryLightAttack();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool TryDodge();

	UFUNCTION(BlueprintPure, Category = "Combat")
	ECombatState GetState() const { return State; }

	/** Switch to a specific form. Used by the weapon wheel / direct-select later. */
	UFUNCTION(BlueprintCallable, Category = "Combat|Forms")
	bool TrySwitchForm(EThresholdForm NewForm);

	/** Switch to the next owned form (wraps around). */
	UFUNCTION(BlueprintCallable, Category = "Combat|Forms")
	bool CycleForm();

	UFUNCTION(BlueprintPure, Category = "Combat|Forms")
	UThresholdFormData* GetCurrentForm() const { return CurrentForm; }

	UFUNCTION(BlueprintPure, Category = "Combat|Forms")
	const TArray<UThresholdFormData*>& GetForms() const { return Forms; }

	UPROPERTY(BlueprintAssignable, Category = "Combat|Forms")
	FOnFormChanged OnFormChanged;

	// Called by the anim notify states
	void BeginTrail(const UAnimSequenceBase* Source, const TArray<FName>& Sockets, UNiagaraSystem* OverrideSystem = nullptr);
	void EndTrail(const UAnimSequenceBase* Source);
	void BeginHitWindow(const UAnimSequenceBase* Source = nullptr, const TArray<FName>& Sockets = TArray<FName>());
	void EndHitWindow(const UAnimSequenceBase* Source = nullptr);
	void OpenComboWindow(const UAnimSequenceBase* Source);
	void CloseComboWindow(const UAnimSequenceBase* Source);
	bool CanStartExecution() const { return State == ECombatState::Idle || State == ECombatState::Recovering; }
	void EnterExecution();
	void ExitExecution();

protected:
	/** Active weapon form (set in the character Blueprint, e.g. DA_Form_Edge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UThresholdFormData> CurrentForm;

	/** Every form the player can switch between, in cycle order (e.g. DA_Form_Edge, DA_Form_Weight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TArray<TObjectPtr<UThresholdFormData>> Forms;

	/** Dodge animations and tuning (e.g. DA_Dodge). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dodge")
	TObjectPtr<UDodgeData> DodgeData;

	/** Used when a hit window notify lists no sockets. */
	UPROPERTY(EditAnywhere, Category = "Combat")
	FName HitSocketName = TEXT("hand_r");

	/** Socket on the target's mesh where hit effects play (spine_03 on the UE5 mannequin). */
	UPROPERTY(EditAnywhere, Category = "Combat|Feel")
	FName TargetFxSocket = TEXT("spine_03");

	/** How long a click made too early is remembered, in seconds. */
	UPROPERTY(EditAnywhere, Category = "Combat", meta = (ClampMin = "0.0"))
	float InputBufferTime = 0.3f;

	/** How slow time runs for attacker and target during hitstop (0.05 = almost frozen). */
	UPROPERTY(EditAnywhere, Category = "Combat|Feel", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HitstopTimeScale = 0.05f;

	UPROPERTY(EditAnywhere, Category = "Combat|Debug")
	float SweepRadius = 30.f;

	UPROPERTY(EditAnywhere, Category = "Combat|Debug")
	bool bDrawDebug = true;

	/** Optional. Played when the player is hit (Default Slot). */
	UPROPERTY(EditAnywhere, Category = "Combat|Hurt")
	TSoftObjectPtr<UAnimMontage> HurtMontage;

	UPROPERTY(EditAnywhere, Category = "Combat|Hurt")
	TSubclassOf<UCameraShakeBase> HurtCameraShake;

	/** How long the player can't act after being hit. */
	UPROPERTY(EditAnywhere, Category = "Combat|Hurt", meta = (ClampMin = "0.0"))
	float HurtStaggerTime = 0.35f;

	/** Push away from the attacker, in cm/s. 0 = none. */
	UPROPERTY(EditAnywhere, Category = "Combat|Hurt", meta = (ClampMin = "0.0"))
	float HurtKnockback = 350.f;

private:
	void SetState(ECombatState NewState) { State = NewState; }

	// Attacks
	bool TryExecuteAttack();
	bool PlayAttack(int32 Index);
	void FinishAttack();
	void CancelAttack();
	void UpdateTickState();
	void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	// Forms
	UThresholdFormData* FindForm(EThresholdForm Form) const;
	bool CanSwitchForm() const;
	bool ApplyFormSwitch(UThresholdFormData* NewForm);
	void OnTransformMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	// Trails
	void EndAllTrails();

	// Dodge
	EDodgeDirection ChooseDodgeDirection(FVector& OutWorldDirection) const;
	void OnDodgeMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	// Hit feedback
	FVector GetTargetFxLocation(AActor* Target) const;
	void ApplyHitFeedback(AActor* Target, const FHitResult& Hit);
	void StartHitstop(AActor* Target, float Duration);
	void EndHitstop();
	UFUNCTION()
	void HandleHealthChanged(float NewHealth, float Delta, AActor* DamageCauser);
	void EndHurt();
	
	void ClearInvulnerable();
	
	ECombatState State = ECombatState::Idle;

	int32 ComboIndex = 0;
	int32 PendingComboIndex = 0;
	float ComboContinueUntil = 0.f;

	bool bHitWindowOpen = false;
	bool bHitDone = false;          // the current attack's hit window has finished
	bool bComboWindowOpen = false;
	bool bAttackBuffered = false;
	float BufferedUntil = 0.f;
	float NextAttackTime = 0.f;
	float NextDodgeTime = 0.f;

	TArray<FName> ActiveSockets;
	TArray<FVector> PrevHitLocations;

	UPROPERTY()
	TObjectPtr<UAnimMontage> CurrentMontage;

	UPROPERTY()
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY()
	TObjectPtr<UAnimMontage> TransformMontage;

	/** Live trail effects, keyed by the socket they are attached to. */
	UPROPERTY()
	TMap<FName, TObjectPtr<UNiagaraComponent>> ActiveTrails;

	/** Targets already hit during the current hit window (prevents double hits). */
	TSet<TWeakObjectPtr<AActor>> HitActors;

	FTimerHandle DodgeFailsafeTimer;
	FTimerHandle HurtTimer;
	FTimerHandle HitstopTimer;
	TArray<TWeakObjectPtr<AActor>> HitstopActors;
};
