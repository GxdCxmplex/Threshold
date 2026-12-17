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
	Recovering,     // Post-hit recovery; dodge may cancel from here
	Dodging,
	Staggered,
	Transforming,   // Weapon form change in progress
	Dead,
	Executing,      // Special attack or finishing move; blocks all other actions
};

UENUM(BlueprintType)
enum class EThresholdForm : uint8
{
	Edge,   // Fast, precise
	Weight, // Slow, heavy, breaks armor
	Reach   // Longer range, piercing (added later)
};

/** Dodge directions, relative to where the character is facing. */
UENUM(BlueprintType)
enum class EDodgeDirection : uint8
{
	Forward,
	Back,
	Left,
	Right
};

/** Helper: states in which the combatant may start a new action. */
FORCEINLINE bool CanStartAction(ECombatState State)
{
	return State == ECombatState::Idle;
}
