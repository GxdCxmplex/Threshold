#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Threshold/Combat/AlignmentTypes.h"
#include "ExecutionComponent.generated.h"

class UExecutionAbilityData;
class UPlayerCombatComponent;
class UHealthComponent;
class UCameraComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class UCameraShakeBase;
class UAnimMontage;
class ABaseEnemyCharacter;
class ACharacter;
class AActor;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnExecutionTargetChanged, AActor*, NewTarget);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnExecutionActiveChanged, bool, bActive);

/**
 * The player's finishers: Ruin (demonic form, teleport behind and cut) and Grace (angelic
 * form, telekinesis and dissolve). The ability comes from the alignment of the current form.
 *
 * Use: aim the camera crosshair at a weakened enemy (health at or below the ability's threshold)
 * and press the key. While it plays, the player is invulnerable and every enemy in the level
 * is locked: no attacks, AI paused.
 *
 * UI can bind OnTargetChanged to show a prompt or reticle on the enemy that can be finished.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UExecutionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UExecutionComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Execution")
	bool TryExecute();

	/** Called by the Ability Event notify: "Slice" lands the cut, "RibbonOff" stops the sword trail. */
	void HandleAbilityEvent(FName EventName);

	UFUNCTION(BlueprintPure, Category = "Execution")
	bool IsExecuting() const { return Phase != EPhase::None; }

	/** The enemy that a press of the key would finish right now (null if none). */
	UFUNCTION(BlueprintPure, Category = "Execution")
	AActor* GetAimedTarget() const;

	UFUNCTION(BlueprintPure, Category = "Execution")
	UExecutionAbilityData* GetCurrentAbility() const;

	UPROPERTY(BlueprintAssignable, Category = "Execution")
	FOnExecutionTargetChanged OnTargetChanged;

	UPROPERTY(BlueprintAssignable, Category = "Execution")
	FOnExecutionActiveChanged OnExecutionActiveChanged;

protected:
	/** Used while an angelic form (Edge) is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Execution")
	TObjectPtr<UExecutionAbilityData> AngelicAbility;

	/** Used while a demonic form (Weight) is equipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Execution")
	TObjectPtr<UExecutionAbilityData> DemonicAbility;

	/** How often the aim check runs, in seconds. */
	UPROPERTY(EditAnywhere, Category = "Execution", meta = (ClampMin = "0.02"))
	float TargetRefreshInterval = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	TSoftObjectPtr<UNiagaraSystem> DissolveVfx;

private:
	enum class EPhase : uint8 { None, Windup, StrikeWait, Lifting, Holding, Dissolving, Recover };

	EThresholdAlignment GetCurrentAlignment() const;
	bool IsOnCooldown(const UExecutionAbilityData* Ability) const;
	bool IsValidTarget(const ABaseEnemyCharacter* Enemy, const UExecutionAbilityData* Ability, EThresholdAlignment Mine) const;
	ABaseEnemyCharacter* FindTarget(const UExecutionAbilityData* Ability, EThresholdAlignment Mine) const;
	void RefreshTarget();

	void BeginSequence(const UExecutionAbilityData* Ability, ABaseEnemyCharacter* NewTarget);
	void EndSequence(bool bAborted);
	void DoTeleport();
	void DoStrike(bool bDissolve);
	void PlayPlayerMontage();
	void PlayVictimMontage(ABaseEnemyCharacter* Victim);
	void FaceEachOther(float DeltaTime);
	void StartChannelShake();
	void StopChannelShake();
	void SpawnAfterimage();
	void SpawnWeapon();
	void StopRibbon();
	void SpawnHalves(ABaseEnemyCharacter* Victim);
	void SpawnVfx(class UNiagaraSystem* System, const FVector& Location) const;
	void LockAllEnemies(bool bLocked);

	UFUNCTION()
	void HandleOwnerDeath(AActor* Killer);

	EPhase Phase = EPhase::None;
	float PhaseTime = 0.f;
	FVector TargetStart = FVector::ZeroVector;

	/** Kept alive by the AngelicAbility / DemonicAbility properties. */
	const UExecutionAbilityData* Active = nullptr;

	TWeakObjectPtr<ABaseEnemyCharacter> Target;
	TWeakObjectPtr<AActor> AimedTarget;
	TMap<TWeakObjectPtr<const UExecutionAbilityData>, float> CooldownUntil;

	UPROPERTY()
	TObjectPtr<ACharacter> Char;
	UPROPERTY()
	TObjectPtr<UPlayerCombatComponent> Combat;
	UPROPERTY()
	TObjectPtr<UHealthComponent> Health;
	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;
	UPROPERTY()
	TObjectPtr<UAnimMontage> PlayingMontage;
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> TargetVfxComp;
	UPROPERTY()
	TObjectPtr<UAnimMontage> VictimMontagePlaying;
	UPROPERTY()
	TObjectPtr<UCameraShakeBase> ChannelShakeInstance;
	UPROPERTY()
	TObjectPtr<AActor> Weapon;
	UPROPERTY()
	TObjectPtr<UNiagaraComponent> RibbonComp;

	bool bSliceNotified = false;
	bool IsPlayerMontagePlaying() const;

	bool bPrevDesiredRotation = false;
	bool bPrevOrientToMovement = false;
	FTimerHandle TargetTimer;
};
