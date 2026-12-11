#include "VisionSubsystem.h"
#include "VisionTargetComponent.h"

void UVisionSubsystem::RegisterTarget(UVisionTargetComponent* Target)
{
	if (!Target) return;
	Targets.AddUnique(Target);
	Target->ApplyReveal(bActive); // a target spawned mid-vision shows up immediately
}

void UVisionSubsystem::UnregisterTarget(UVisionTargetComponent* Target)
{
	Targets.Remove(Target);
}

void UVisionSubsystem::SetVisionActive(bool bNewActive)
{
	if (bActive == bNewActive) return;
	bActive = bNewActive;

	Targets.RemoveAll([](const TWeakObjectPtr<UVisionTargetComponent>& T) { return !T.IsValid(); });
	for (const TWeakObjectPtr<UVisionTargetComponent>& T : Targets)
	{
		T->ApplyReveal(bActive);
	}
	OnVisionActiveChanged.Broadcast(bActive);
}
