#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DashAttackComponent.generated.h"

class UDashAttackData;
struct FDashWeapon;
class UPlayerCombatComponent;
class UCameraComponent;
class ABaseEnemyCharacter;
class ACharacter;
class UAnimMontage;
class AActor;
class UNiagaraComponent;

/**
 * The player's dash attack: closes the gap to the enemy near the crosshair, then strikes.
 * Movement is driven from code (speed, stop distance, timing live in the data asset),
 * the strike lands on the montage's "DashHit" Ability Event notify.
 * Uses the same combat lock as the finishers, so nothing else can start during the dash.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UDashAttackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDashAttackComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Dash")
	bool TryDash();

	UFUNCTION(BlueprintPure, Category = "Dash")
	bool IsDashing() const { return bActive; }

	/** Called by the Ability Event notify. */
	void HandleAbilityEvent(FName EventName);

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Dash")
	TObjectPtr<UDashAttackData> DashData;

private:
	ABaseEnemyCharacter* FindTarget() const;
	FVector GetAimDirection() const;
	void ApplyStrike();
	void EndDash();
	const FDashWeapon* GetFormEntry() const;
	void SpawnWeapon();
	void StopRibbon();
	void UpdateRibbon();

	bool bActive = false;
	bool bMoving = false;
	bool bStruck = false;
	float StrikeTime = 0.f;
	float ArriveTime = -1.f;
	bool bMontageStarted = false;
	float Elapsed = 0.f;
	float NextDashTime = 0.f;
	FVector FixedDir = FVector::ForwardVector; // used when there is no target
	float MissRemaining = 0.f;

	TWeakObjectPtr<ABaseEnemyCharacter> Target;

	UPROPERTY() TObjectPtr<ACharacter> Char;
	UPROPERTY() TObjectPtr<UPlayerCombatComponent> Combat;
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<UAnimMontage> PlayingMontage;
	UPROPERTY() TObjectPtr<AActor> Weapon;
	UPROPERTY() TObjectPtr<UNiagaraComponent> RibbonComp;
};
