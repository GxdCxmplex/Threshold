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

private:
	void SetupVisionOnlyEffects();

	bool bVisionOnCached = false;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> AuraComp;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ActiveOverlay;
};
