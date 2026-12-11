#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Engine/DamageEvents.h"
#include "Threshold/Combat/CombatTypes.h"
#include "Threshold/Combat/AlignmentTypes.h"

/**
 * Damage event that carries combat context. Send it with AActor::TakeDamage so the
 * receiver knows which form hit it (compatibility) and how much stagger it carries.
 * Receivers that don't care just see a normal FDamageEvent, so HealthComponent
 * and the player work unchanged.
 */
struct FThresholdDamageEvent : public FDamageEvent
{
	/** Must be unique among FDamageEvent subclasses (engine uses 0, 1, 2). */
	static constexpr int32 ClassID = 100;

	virtual int32 GetTypeID() const override { return FThresholdDamageEvent::ClassID; }
	virtual bool IsOfType(int32 InID) const override
	{
		return (FThresholdDamageEvent::ClassID == InID) || FDamageEvent::IsOfType(InID);
	}

	EThresholdForm Form = EThresholdForm::Edge;

	/** Demonic, angelic or neutral. A hit whose alignment matches the enemy's can interrupt its wind-up. */
	EThresholdAlignment Alignment = EThresholdAlignment::Neutral;

	/** Stagger the hit builds on the target before the target's own compatibility is applied. */
	float StaggerPower = 0.f;

	FVector HitLocation = FVector::ZeroVector;

	/** Horizontal direction from attacker to target. */
	FVector HitDirection = FVector::ForwardVector;
};
