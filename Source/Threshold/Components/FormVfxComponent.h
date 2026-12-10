#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FormVfxComponent.generated.h"

class UThresholdFormData;
class UNiagaraComponent;

/**
 * Keeps the active form's ArmVfx attached to the character.
 * Listens to UPlayerCombatComponent::OnFormChanged, so combat code never
 * has to know about presentation.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UFormVfxComponent : public UActorComponent
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void HandleFormChanged(UThresholdFormData* NewForm, UThresholdFormData* OldForm);

	void ApplyForm(const UThresholdFormData* Form);
	void ClearVfx();

	UPROPERTY()
	TArray<TObjectPtr<UNiagaraComponent>> ActiveVfx;
};
