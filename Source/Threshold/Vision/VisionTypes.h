#pragma once

#include "CoreMinimal.h"
#include "VisionTypes.generated.h"

/**
 * What a Vision target is. The value is written to the custom stencil buffer,
 * so the post-process material can colour each kind differently
 * (1 = demonic red, 2 = angelic gold, 3 = passage blue, 4 = marker white).
 */
UENUM(BlueprintType)
enum class EVisionKind : uint8
{
	None    = 0,
	Demonic = 1,
	Angelic = 2,
	Passage = 3 UMETA(DisplayName = "Hidden Passage"),
	Marker  = 4 UMETA(DisplayName = "Marker / Interactable")
};
