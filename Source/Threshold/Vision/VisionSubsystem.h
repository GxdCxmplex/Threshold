#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "VisionSubsystem.generated.h"

class UVisionTargetComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnVisionActiveChanged, bool /*bActive*/);

/**
 * Knows every Vision target in the level and whether Vision is on.
 * Targets register themselves; the player's Vision component flips the switch.
 * Nothing here knows about the player, the camera or the post-process.
 */
UCLASS()
class THRESHOLD_API UVisionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void RegisterTarget(UVisionTargetComponent* Target);
	void UnregisterTarget(UVisionTargetComponent* Target);

	void SetVisionActive(bool bNewActive);
	bool IsVisionActive() const { return bActive; }

	FOnVisionActiveChanged OnVisionActiveChanged;

private:
	TArray<TWeakObjectPtr<UVisionTargetComponent>> Targets;
	bool bActive = false;
};
