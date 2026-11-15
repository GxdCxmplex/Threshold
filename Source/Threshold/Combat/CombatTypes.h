#pragma once

#include "CoreMinimal.h"
#include "CombatTypes.generated.h"

/**
 * Single source of truth for what a combatant is doing right now.
 * Every "can I do X?" question (attack, dodge, switch form) is answered by
 * looking at this state instead of juggling separate bools.
 */
UENUM(BlueprintType)
enum class ECombatState : uint8
{
	Idle,
	Attacking,      // Startup + active frames of an attack
	Recovering,     // Post-attack recovery, cancel windows live here
	Dodging,
	Staggered,
	Transforming,   // Weapon form change in progress
	Dead
};

UENUM(BlueprintType)
enum class EThresholdForm : uint8
{
	Edge,   // Fast, precise
	Weight, // Slow, heavy, breaks armor
	Reach   // Longer range, piercing (added later)
};

/** Helper: states in which the combatant may start a new action. */
FORCEINLINE bool CanStartAction(ECombatState State)
{
	return State == ECombatState::Idle;
}
