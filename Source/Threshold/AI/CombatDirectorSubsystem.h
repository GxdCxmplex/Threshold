#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CombatDirectorSubsystem.generated.h"

class ABaseEnemyCharacter;

/**
 * Shares a fight between the enemies around the player.
 *
 *  - Inner ring: the InnerCount nearest enemies. They take turns attacking: only
 *    MaxSimultaneousAttackers hold an attack token at once. The one without it circles close.
 *  - Outer enemies: everyone else near the player. They circle farther out and never attack
 *    until an inner slot frees up.
 *
 * The token goes to the inner enemy closest to the player, so it keeps attacking until someone else
 * is closer (RetryDelay above 0 makes the turn rotate instead).
 *
 * Roles are sticky (an enemy keeps its slot until it dies or leaves). A token is taken back when the
 * attack ends, when the enemy is staggered or dies, or after TokenMaxHoldTime without an attack, and
 * the enemy waits RetryDelay before it can take one again, so the turn passes on.
 *
 * Enemies only take part once the Attack Tokens service has registered them, so a Behavior Tree
 * without that service behaves exactly as before.
 */
UCLASS()
class THRESHOLD_API UCombatDirectorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(ABaseEnemyCharacter* Enemy, AActor* Target);
	bool IsRegistered(const ABaseEnemyCharacter* Enemy) const;

	/** Inner-ring enemies may take part in attacking; outer ones only circle. */
	bool IsInner(const ABaseEnemyCharacter* Enemy) const;

	/** True if the enemy holds a token after this call. Only inner-ring enemies can get one. */
	bool RequestToken(ABaseEnemyCharacter* Enemy);
	bool HasToken(const ABaseEnemyCharacter* Enemy) const;
	void ReleaseToken(ABaseEnemyCharacter* Enemy, bool bStartCooldown);

	/** +1 or -1: which way around the player this enemy circles. Kept between steps so it does not zig-zag. */
	float GetCircleDir(const ABaseEnemyCharacter* Enemy) const;
	void SetCircleDir(const ABaseEnemyCharacter* Enemy, float Dir);

	/** True if no other living enemy is within MinSeparation of Location. */
	bool IsSpotClear(const ABaseEnemyCharacter* Enemy, const FVector& Location, float MinSeparation) const;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCombatDirectorSubsystem, STATGROUP_Tickables); }

private:
	struct FEntry
	{
		bool bInner = false;
		bool bHasToken = false;
		bool bAttackStarted = false;
		float HeldFor = 0.f;
		float CooldownUntil = 0.f;
		float CircleDir = 1.f;
	};

	int32 CountTokens() const;
	/** True if fewer than Slots living inner enemies are closer to the player than this one. */
	bool IsAmongClosest(const ABaseEnemyCharacter* Enemy, int32 Slots) const;
	void UpdateRoles();

	TMap<TWeakObjectPtr<ABaseEnemyCharacter>, FEntry> Entries;
	TWeakObjectPtr<AActor> PlayerTarget;
};
