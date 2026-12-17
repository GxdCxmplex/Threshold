#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Threshold/Combat/CombatTypes.h"
#include "Threshold/Combat/AlignmentTypes.h"
#include "BaseEnemyCharacter.generated.h"

class UHealthComponent;
class UEnemyCombatData;
class UAnimMontage;
class UAnimSequenceBase;
class UBehaviorTree;
class UMaterialInstanceDynamic;
class ABaseEnemyCharacter;

/** Awareness drives walk speed and the locomotion look: wandering vs chasing. */
UENUM(BlueprintType)
enum class EEnemyAwareness : uint8
{
	Unaware,
	Investigating,
	Alerted
};

/** Fired when a swing hits a dodging player and the enemy falls. Hook slow-mo, sound, UI here. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnEnemyWhiffed, ABaseEnemyCharacter*, Enemy, AActor*, Dodger);

/** Fired once when the enemy dies. The encounter manager (later) listens to this. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyDied, ABaseEnemyCharacter*, Enemy);

/** C++ only. Fired when an attack ends; bInterrupted is true if it was cancelled (stagger, death, BT abort). */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnemyAttackFinished, bool /*bInterrupted*/);

/**
 * Base for every enemy. Stats, compatibility, stagger, attacks and death animations all
 * come from UEnemyCombatData, so a new enemy type is mostly a new data asset.
 *
 * Damage in: the player sends an FThresholdDamageEvent through TakeDamage. The damage is
 * scaled by the form's effectiveness, passed on to UHealthComponent, and the stagger meter fills.
 *
 * Attacks: the Behavior Tree asks StartAttack(). The montage's ANS_EnemyHitWindow opens a
 * hand sweep that damages the player through the player's own health component.
 * Stagger cancels an attack and pauses the AI for the duration of the stagger.
 */
UCLASS()
class THRESHOLD_API ABaseEnemyCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	ABaseEnemyCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual float TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent,
		AController* EventInstigator, AActor* DamageCauser) override;

	// --- State ---
	UFUNCTION(BlueprintPure, Category = "Enemy")
	ECombatState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsDead() const { return State == ECombatState::Dead; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsStaggered() const { return State == ECombatState::Staggered; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	UEnemyCombatData* GetCombatData() const { return CombatData; }

	UBehaviorTree* GetBehaviorTree() const { return BehaviorTree; }

	// --- Awareness (the AI controller sets it when the player is seen or lost) ---
	UFUNCTION(BlueprintPure, Category = "Enemy")
	EEnemyAwareness GetAwareness() const { return Awareness; }

	void SetAwareness(EEnemyAwareness NewAwareness);

	/** Set by the AI controller. While alerted and standing still the enemy turns to face it. */
	void SetCombatTarget(AActor* Target) { CombatTarget = Target; }

	/** True while the enemy is down after a whiffed swing (takes extra damage). */
	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsWhiffed() const { return bWhiffed; }

	UFUNCTION(BlueprintPure, Category = "Enemy")
	float GetHealthFraction() const;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	EThresholdAlignment GetAlignment() const;

	UFUNCTION(BlueprintPure, Category = "Enemy")
	bool IsBeingExecuted() const { return bBeingExecuted; }

	/** False for dead, already-executed or non-executable (boss) enemies. */
	bool CanBeExecuted() const;

	// --- Finisher hooks, called by the player's UExecutionComponent ---

	/** The enemy is the victim: AI frozen, collision off, immune to other damage until it dies or CancelExecuted. */
	void BeginExecuted();
	void CancelExecuted();

	/** Kills the enemy now. With bDissolve it fades out through the material's dissolve parameter instead of ragdolling. */
	void ExecuteKill(AActor* Killer, bool bDissolve, float DissolveTime);

	/** While locked the enemy cannot attack and its AI is paused (used while the player performs a finisher). */
	void SetAttackLock(bool bLocked);

	// --- Attacks (called by the Behavior Tree) ---

	/** True if the target is in range, the cooldown is over, and the enemy is not dead or staggered. */
	bool CanAttackTarget(const AActor* Target) const;

	/** Starts the attack montage, facing the target. Returns false if the attack could not start. */
	bool StartAttack(AActor* Target);

	/** Stops an attack in progress. Fires OnAttackFinishedNative(true). */
	void CancelAttack();

	// Called by ANS_EnemyHitWindow
	void BeginAttackHit(const UAnimSequenceBase* Source, const TArray<FName>& Sockets);
	void EndAttackHit(const UAnimSequenceBase* Source);

	FOnEnemyAttackFinished OnAttackFinishedNative;

	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyDied OnDied;

	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyWhiffed OnWhiffed;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleDeath(AActor* Killer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UHealthComponent> Health;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UEnemyCombatData> CombatData;

	/** Leave empty for a passive enemy (like the test dummy). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	TObjectPtr<UBehaviorTree> BehaviorTree;

	UPROPERTY(EditAnywhere, Category = "Enemy|Attack", meta = (ClampMin = "1.0"))
	float AttackSweepRadius = 40.f;

	/** Print each hit (damage, compatibility, stagger) on screen. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Debug")
	bool bDebugDamage = true;

	UPROPERTY(EditAnywhere, Category = "Enemy|Debug")
	bool bDrawAttackDebug = false;

	/** Scalar parameter (0 = solid, 1 = gone) that the enemy's materials expose for the Grace dissolve. */
	UPROPERTY(EditAnywhere, Category = "Enemy|Execution")
	FName DissolveParameterName = TEXT("Dissolve");

private:
	// Stagger
	void AddStagger(float Amount, EThresholdAlignment HitAlignment);
	void EnterStagger();
	/** Shared by stagger and whiff: cancel attack, freeze the AI, play a montage, recover after Duration. */
	void EnterStun(UAnimMontage* Montage, float Duration);
	void EndStagger();
	void EnterWhiff(AActor* Dodger);

	// Attack internals
	void OnAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted);
	void FinishAttack(bool bInterrupted);
	void UpdateAttackHit();

	void PlayMontage(UAnimMontage* Montage);

	ECombatState State = ECombatState::Idle;
	EEnemyAwareness Awareness = EEnemyAwareness::Unaware;
	bool bWhiffed = false;
	bool bAttackHitStarted = false; // the current attack's strike window has opened
	bool bBeingExecuted = false;
	bool bAttackLocked = false;
	bool bDissolveOnDeath = false;
	float DissolveDuration = 1.f;
	float DissolveElapsed = -1.f; // < 0 = not dissolving

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DissolveMIDs;

	void BeginDissolve();
	void UpdateDissolve(float DeltaSeconds);

	// Death fade (normal deaths): material swap after a delay, then BandWidth sweeps up
	void StartDeathFade();
	void UpdateDeathFade(float DeltaSeconds);
	FTimerHandle DeathFadeTimer;
	float DeathFadeElapsed = -1.f; // < 0 = not fading

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DeathFadeMIDs;
	TWeakObjectPtr<AActor> AttackTarget;
	TWeakObjectPtr<AActor> CombatTarget;
	float StaggerMeter = 0.f;
	FTimerHandle StaggerTimer;

	float NextAttackTime = 0.f;
	bool bAttackHitOpen = false;
	TArray<FName> AttackSockets;
	TArray<FVector> PrevAttackLocations;
	TSet<TWeakObjectPtr<AActor>> AttackHitActors;

	UPROPERTY()
	TObjectPtr<UAnimMontage> AttackMontage;
};
