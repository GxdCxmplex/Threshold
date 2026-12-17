#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DissolveComponent.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;
class UMaterialInstanceDynamic;

/**
 * Sweeps a world-height dissolve plane up a character's body (feet to head) and rides a
 * Niagara ember emitter along the glowing edge. The materials read the same height value
 * through a scalar parameter, so nothing has to be sampled from the material.
 *
 * Replace THRESHOLD_API if your module's API macro is named differently.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UDissolveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDissolveComponent();

	/** Starts the sweep. Embers is optional: a Niagara system spawned at the dissolve line. */
	void StartDissolve(float InDuration, UNiagaraSystem* InEmbers = nullptr);

	/** Restores the mesh and stops the embers (use when the execution is aborted). */
	void CancelDissolve();

	/** Name of the scalar parameter in the NPC material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dissolve")
	FName HeightParameter = TEXT("DissolveHeight");

	/** Extra range above and below the body. Keep it >= the material's Noisiness. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Dissolve")
	float Margin = 50.f;

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Finish();

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	UPROPERTY()
	TObjectPtr<UNiagaraComponent> EmberComp;

	float Duration = 1.f;
	float Elapsed = 0.f;
	float BottomOffset = 0.f; // relative to the actor's Z, so lifting the actor keeps working
	float TopOffset = 0.f;
};
