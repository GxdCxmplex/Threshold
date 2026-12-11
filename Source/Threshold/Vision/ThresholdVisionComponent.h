#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Threshold/Core/TimeSlowSubsystem.h"
#include "ThresholdVisionComponent.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVisionToggled, bool, bActive);

/**
 * Player side of Threshold Vision. Turns the world-level reveal on (through UVisionSubsystem)
 * and fades the post-process in and out on the player's camera.
 *
 * Fade out keeps the stencil on until the effect has faded, so targets don't pop off.
 */
UCLASS(ClassGroup = (Vision), meta = (BlueprintSpawnableComponent))
class THRESHOLD_API UThresholdVisionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UThresholdVisionComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Vision")
	void SetVisionActive(bool bNewActive);

	UFUNCTION(BlueprintPure, Category = "Vision")
	bool IsVisionActive() const { return bActive; }

	/** 0 = off, 1 = fully on. Useful for UI or audio. */
	UFUNCTION(BlueprintPure, Category = "Vision")
	float GetVisionAlpha() const { return Alpha; }

	UPROPERTY(BlueprintAssignable, Category = "Vision")
	FOnVisionToggled OnVisionToggled;

protected:
	virtual void BeginPlay() override;

	/** The Vision post-process material (M_PP_ThresholdVision). */
	UPROPERTY(EditAnywhere, Category = "Vision")
	TObjectPtr<UMaterialInterface> VisionMaterial;

	/** Scalar parameter in the material that receives 0..1. */
	UPROPERTY(EditAnywhere, Category = "Vision")
	FName AlphaParameterName = TEXT("VisionAlpha");

	/** Slow the world for as long as Vision is held. Uses TimeScale and BlendIn; BlendOut is below. Hold is ignored. */
	UPROPERTY(EditAnywhere, Category = "Vision")
	bool bSlowTimeWhileActive = true;

	UPROPERTY(EditAnywhere, Category = "Vision", meta = (EditCondition = "bSlowTimeWhileActive"))
	FTimeSlowSettings ActiveSlowdown = { 0.4f, 0.1f, 0.f, 0.3f };

	UPROPERTY(EditAnywhere, Category = "Vision", meta = (ClampMin = "0.01"))
	float FadeInTime = 0.25f;

	UPROPERTY(EditAnywhere, Category = "Vision", meta = (ClampMin = "0.01"))
	float FadeOutTime = 0.4f;

private:
	void ApplyAlpha();

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> VisionMID;

	UPROPERTY()
	TObjectPtr<UCameraComponent> Camera;

	bool bActive = false;
	float Alpha = 0.f;
};
