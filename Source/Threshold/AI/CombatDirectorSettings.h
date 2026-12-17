#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "CombatDirectorSettings.generated.h"

/** Project Settings > Threshold > Combat Director. Tunes how enemies share a fight with the player. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Combat Director"))
class THRESHOLD_API UCombatDirectorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UCombatDirectorSettings() { CategoryName = TEXT("Threshold"); }

	/** Draws each registered enemy's role and token above its head. If an enemy shows nothing, the Attack Tokens service is not running for it. */
	UPROPERTY(Config, EditAnywhere, Category = "Debug")
	bool bDebugDraw = true;

	// --- Roles ----------------------------------------------------------------

	/** How many enemies form the inner ring (the ones that take turns attacking). The rest circle farther out. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles", meta = (ClampMin = "1"))
	int32 InnerCount = 2;

	/** Enemies closer than this to the player take part. Farther ones just chase. */
	UPROPERTY(Config, EditAnywhere, Category = "Roles", meta = (ClampMin = "100.0"))
	float EngageDistance = 1100.f;

	// --- Attacking ------------------------------------------------------------

	/** How many enemies attack at the same moment. 1 = strictly one at a time. */
	UPROPERTY(Config, EditAnywhere, Category = "Attacking", meta = (ClampMin = "1"))
	int32 MaxSimultaneousAttackers = 1;

	/** A token that has not turned into an attack after this long is taken back (blocked path, bad angle). */
	UPROPERTY(Config, EditAnywhere, Category = "Attacking", meta = (ClampMin = "0.5"))
	float TokenMaxHoldTime = 4.f;

	/** Pause before an enemy can take a token again after attacking. 0 = the closest enemy keeps attacking; raise it to make the turn rotate. */
	UPROPERTY(Config, EditAnywhere, Category = "Attacking", meta = (ClampMin = "0.0"))
	float RetryDelay = 0.f;

	// --- Circling -------------------------------------------------------------

	/** Distance from the player at which inner-ring enemies circle while waiting for their turn. */
	UPROPERTY(Config, EditAnywhere, Category = "Circling", meta = (ClampMin = "100.0"))
	float InnerRadius = 350.f;

	/** Distance from the player at which the outer enemies circle. */
	UPROPERTY(Config, EditAnywhere, Category = "Circling", meta = (ClampMin = "200.0"))
	float OuterRadius = 550.f;

	/** Random +/- added to the radius so the ring does not look drawn with a compass. */
	UPROPERTY(Config, EditAnywhere, Category = "Circling", meta = (ClampMin = "0.0"))
	float RadiusJitter = 60.f;

	/** Each step moves the enemy this many degrees around the player (min / max). Small steps keep it from crossing over. */
	UPROPERTY(Config, EditAnywhere, Category = "Circling", meta = (ClampMin = "5.0", ClampMax = "90.0"))
	float StepMinDegrees = 25.f;

	UPROPERTY(Config, EditAnywhere, Category = "Circling", meta = (ClampMin = "5.0", ClampMax = "120.0"))
	float StepMaxDegrees = 55.f;

	/** Circling points closer than this to another enemy are avoided. */
	UPROPERTY(Config, EditAnywhere, Category = "Circling", meta = (ClampMin = "0.0"))
	float MinSeparation = 200.f;
};
