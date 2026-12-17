#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Threshold/Vision/VisionTypes.h"
#include "VisionTargetComponent.generated.h"

/**
 * Add to anything Threshold Vision should reveal (an enemy, a weak point mesh, a hidden door).
 * While Vision is on, the owner's meshes write their Kind into the custom stencil buffer
 * and the Vision post-process draws them through walls. While it is off they cost nothing.
 */
class UNiagaraSystem;
class UNiagaraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UCLASS(ClassGroup = (Vision), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UVisionTargetComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UVisionTargetComponent();

	/** Called by the subsystem. Writes or clears custom depth on the owner's meshes. */
	void ApplyReveal(bool bVisionOn);

	/** Gameplay can hide a target (a dead enemy, a passage that was already found). */
	UFUNCTION(BlueprintCallable, Category = "Vision")
	void SetRevealable(bool bNewRevealable);

	UFUNCTION(BlueprintPure, Category = "Vision")
	EVisionKind GetKind() const { return Kind; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision")
	EVisionKind Kind = EVisionKind::Demonic;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision")
	bool bRevealable = true;

	/** On enemies: take Kind from the enemy data's Alignment (Demonic or Angelic). Neutral keeps the Kind set here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision")
	bool bKindFromEnemyAlignment = true;

	/** Vision-only aura for non-enemy targets. Enemies take theirs from the data asset unless this is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision")
	TObjectPtr<UNiagaraSystem> AuraSystem;

	/** Vision-only overlay material for non-enemy targets. Enemies take theirs from the data asset unless this is set. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision")
	TObjectPtr<UMaterialInterface> OverlayMaterial;

	/** Seconds for the reveal to sweep through the body when Vision turns on. 0 = instant. Uses real time, so Vision slow-mo does not stretch it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision|Reveal", meta = (ClampMin = "0.0"))
	float RevealDuration = 0.6f;

	/** Scalar parameter on the overlay material (and optional Niagara user float on the aura). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision|Reveal")
	FName RevealHeightParameter = TEXT("RevealHeight");

	/** Value that hides everything. Applied instantly when Vision turns off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision|Reveal")
	float HiddenHeight = -100000.f;

	/** Value that shows everything. Held after the sweep finishes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision|Reveal")
	float RevealedHeight = 100000.f;

	/** Extra height above and below the body so the sweep fully clears it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision|Reveal")
	float RevealMargin = 50.f;

	/** Sweep from feet to head (true) or head to feet (false). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vision|Reveal")
	bool bSweepUpwards = true;

private:
	void SetupVisionOnlyEffects();
	void SetRevealHeight(float Height);
	void BeginSweep();

	bool bShowing = false;
	bool bSweeping = false;
	float SweepElapsed = 0.f;
	float SweepBottom = 0.f; // world Z
	float SweepTop = 0.f;    // world Z

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> OverlayMID;

	bool bVisionOnCached = false;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> AuraComp;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ActiveOverlay;
};
