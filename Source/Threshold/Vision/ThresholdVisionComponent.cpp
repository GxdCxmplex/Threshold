#include "ThresholdVisionComponent.h"
#include "VisionSubsystem.h"
#include "Threshold/Core/TimeSlowSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Engine/World.h"

UThresholdVisionComponent::UThresholdVisionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // only ticks while fading
}

void UThresholdVisionComponent::BeginPlay()
{
	Super::BeginPlay();

	Camera = GetOwner() ? GetOwner()->FindComponentByClass<UCameraComponent>() : nullptr;
	if (!Camera || !VisionMaterial)
	{
		UE_LOG(LogTemp, Warning, TEXT("ThresholdVision: needs a camera on the owner and a VisionMaterial"));
		return;
	}

	VisionMID = UMaterialInstanceDynamic::Create(VisionMaterial, this);
	Camera->PostProcessSettings.AddBlendable(VisionMID, 0.f); // weight 0: the pass is skipped while Vision is off
}

void UThresholdVisionComponent::SetVisionActive(bool bNewActive)
{
	if (bActive == bNewActive) return;
	bActive = bNewActive;

	if (bActive)
	{
		// Reveal first, fade the screen effect in on top of it
		if (UVisionSubsystem* Vision = GetWorld()->GetSubsystem<UVisionSubsystem>())
		{
			Vision->SetVisionActive(true);
		}
		if (bSlowTimeWhileActive)
		{
			if (UTimeSlowSubsystem* Slow = GetWorld()->GetSubsystem<UTimeSlowSubsystem>())
			{
				Slow->BeginHeldSlowdown(ActiveSlowdown);
			}
		}
	}
	else if (bSlowTimeWhileActive)
	{
		if (UTimeSlowSubsystem* Slow = GetWorld()->GetSubsystem<UTimeSlowSubsystem>())
		{
			Slow->EndHeldSlowdown(ActiveSlowdown.BlendOut);
		}
	}

	SetComponentTickEnabled(true);
	OnVisionToggled.Broadcast(bActive);
}

void UThresholdVisionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const float Target = bActive ? 1.f : 0.f;
	const float Time = bActive ? FadeInTime : FadeOutTime;
	Alpha = FMath::FInterpConstantTo(Alpha, Target, DeltaTime, 1.f / Time);
	ApplyAlpha();

	if (FMath::IsNearlyEqual(Alpha, Target))
	{
		if (!bActive)
		{
			// Fully faded out: now the targets can stop writing stencil
			if (UVisionSubsystem* Vision = GetWorld()->GetSubsystem<UVisionSubsystem>())
			{
				Vision->SetVisionActive(false);
			}
		}
		SetComponentTickEnabled(false);
	}
}

void UThresholdVisionComponent::ApplyAlpha()
{
	if (!Camera || !VisionMID) return;

	VisionMID->SetScalarParameterValue(AlphaParameterName, Alpha);
	for (FWeightedBlendable& Blendable : Camera->PostProcessSettings.WeightedBlendables.Array)
	{
		if (Blendable.Object == VisionMID)
		{
			Blendable.Weight = Alpha;
		}
	}
}
