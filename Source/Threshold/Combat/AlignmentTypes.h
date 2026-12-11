#pragma once

#include "CoreMinimal.h"
#include "AlignmentTypes.generated.h"

/**
 * Which side an enemy belongs to. Abilities can deal more or less damage depending on it,
 * and Threshold Vision outlines each alignment in its own colour.
 */
UENUM(BlueprintType)
enum class EThresholdAlignment : uint8
{
	Neutral,
	Demonic,
	Angelic
};
