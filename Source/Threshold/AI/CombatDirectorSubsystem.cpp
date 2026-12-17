#include "CombatDirectorSubsystem.h"
#include "CombatDirectorSettings.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Engine/World.h"
#include "DrawDebugHelpers.h"

void UCombatDirectorSubsystem::Register(ABaseEnemyCharacter* Enemy, AActor* Target)
{
	if (!Enemy) return;
	if (Target) PlayerTarget = Target;
	if (!Entries.Contains(Enemy))
	{
		FEntry& E = Entries.Add(Enemy);
		E.CircleDir = FMath::RandBool() ? 1.f : -1.f;
	}
}

bool UCombatDirectorSubsystem::IsRegistered(const ABaseEnemyCharacter* Enemy) const
{
	return Entries.Contains(const_cast<ABaseEnemyCharacter*>(Enemy));
}

bool UCombatDirectorSubsystem::IsInner(const ABaseEnemyCharacter* Enemy) const
{
	const FEntry* E = Entries.Find(const_cast<ABaseEnemyCharacter*>(Enemy));
	return E && E->bInner;
}

bool UCombatDirectorSubsystem::HasToken(const ABaseEnemyCharacter* Enemy) const
{
	const FEntry* E = Entries.Find(const_cast<ABaseEnemyCharacter*>(Enemy));
	return E && E->bHasToken;
}

float UCombatDirectorSubsystem::GetCircleDir(const ABaseEnemyCharacter* Enemy) const
{
	const FEntry* E = Entries.Find(const_cast<ABaseEnemyCharacter*>(Enemy));
	return E ? E->CircleDir : 1.f;
}

void UCombatDirectorSubsystem::SetCircleDir(const ABaseEnemyCharacter* Enemy, float Dir)
{
	if (FEntry* E = Entries.Find(const_cast<ABaseEnemyCharacter*>(Enemy))) E->CircleDir = Dir >= 0.f ? 1.f : -1.f;
}

bool UCombatDirectorSubsystem::IsSpotClear(const ABaseEnemyCharacter* Enemy, const FVector& Location, float MinSeparation) const
{
	for (const auto& Pair : Entries)
	{
		const ABaseEnemyCharacter* Other = Pair.Key.Get();
		if (!Other || Other == Enemy || Other->IsDead()) continue;
		if (FVector::Dist2D(Other->GetActorLocation(), Location) < MinSeparation) return false;
	}
	return true;
}

int32 UCombatDirectorSubsystem::CountTokens() const
{
	int32 Count = 0;
	for (const auto& Pair : Entries)
	{
		if (Pair.Value.bHasToken && Pair.Key.IsValid()) ++Count;
	}
	return Count;
}

bool UCombatDirectorSubsystem::IsAmongClosest(const ABaseEnemyCharacter* Enemy, int32 Slots) const
{
	const AActor* Target = PlayerTarget.Get();
	if (!Target || !Enemy) return true;

	const float Mine = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());
	int32 Closer = 0;
	for (const auto& Pair : Entries)
	{
		const ABaseEnemyCharacter* Other = Pair.Key.Get();
		if (!Other || Other == Enemy || Other->IsDead() || !Pair.Value.bInner) continue;
		if (FVector::Dist2D(Other->GetActorLocation(), Target->GetActorLocation()) < Mine) ++Closer;
	}
	return Closer < Slots;
}

bool UCombatDirectorSubsystem::RequestToken(ABaseEnemyCharacter* Enemy)
{
	if (!Enemy) return false;
	FEntry* E = Entries.Find(Enemy);
	if (!E) return false;
	if (E->bHasToken) return true;
	if (!E->bInner) return false; // outer enemies only circle

	const UCombatDirectorSettings* Settings = GetDefault<UCombatDirectorSettings>();
	if (GetWorld()->GetTimeSeconds() < E->CooldownUntil) return false;
	if (CountTokens() >= Settings->MaxSimultaneousAttackers) return false;
	if (!IsAmongClosest(Enemy, Settings->MaxSimultaneousAttackers)) return false; // the closest inner enemy gets the turn

	E->bHasToken = true;
	E->bAttackStarted = false;
	E->HeldFor = 0.f;
	return true;
}

void UCombatDirectorSubsystem::ReleaseToken(ABaseEnemyCharacter* Enemy, bool bStartCooldown)
{
	FEntry* E = Entries.Find(Enemy);
	if (!E || !E->bHasToken) return;

	E->bHasToken = false;
	E->bAttackStarted = false;
	E->HeldFor = 0.f;
	if (bStartCooldown)
	{
		E->CooldownUntil = GetWorld()->GetTimeSeconds() + GetDefault<UCombatDirectorSettings>()->RetryDelay;
	}
}

void UCombatDirectorSubsystem::UpdateRoles()
{
	const AActor* Target = PlayerTarget.Get();
	if (!Target) return;

	const UCombatDirectorSettings* Settings = GetDefault<UCombatDirectorSettings>();
	const float Keep = Settings->EngageDistance * 1.4f;

	// Inner enemies keep their slot unless they die or wander far away
	int32 InnerCount = 0;
	for (auto& Pair : Entries)
	{
		const ABaseEnemyCharacter* Enemy = Pair.Key.Get();
		if (!Pair.Value.bInner) continue;
		if (!Enemy || Enemy->IsDead() || FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation()) > Keep)
		{
			Pair.Value.bInner = false;
			continue;
		}
		++InnerCount;
	}

	// Fill free slots with the nearest enemies
	while (InnerCount < Settings->InnerCount)
	{
		FEntry* Best = nullptr;
		float BestDist = Settings->EngageDistance;
		for (auto& Pair : Entries)
		{
			const ABaseEnemyCharacter* Enemy = Pair.Key.Get();
			if (!Enemy || Enemy->IsDead() || Pair.Value.bInner) continue;
			const float D = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());
			if (D <= BestDist) { BestDist = D; Best = &Pair.Value; }
		}
		if (!Best) break;
		Best->bInner = true;
		++InnerCount;
	}
}

void UCombatDirectorSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const UCombatDirectorSettings* Settings = GetDefault<UCombatDirectorSettings>();
	const float Now = GetWorld()->GetTimeSeconds();

	for (auto It = Entries.CreateIterator(); It; ++It)
	{
		ABaseEnemyCharacter* Enemy = It.Key().Get();
		if (!Enemy || Enemy->IsDead())
		{
			It.RemoveCurrent(); // gone or dead: its token and slot go with it
			continue;
		}

		FEntry& E = It.Value();
		if (!E.bHasToken) continue;

		E.HeldFor += DeltaTime;
		const ECombatState State = Enemy->GetState();

		if (State == ECombatState::Attacking)
		{
			E.bAttackStarted = true;
		}
		else if (E.bAttackStarted || State == ECombatState::Staggered || Enemy->IsBeingExecuted() || !E.bInner)
		{
			// Attack finished (or the enemy was knocked out of it): pass the turn on
			E.bHasToken = false;
			E.bAttackStarted = false;
			E.HeldFor = 0.f;
			E.CooldownUntil = Now + Settings->RetryDelay;
		}
		else if (E.HeldFor > Settings->TokenMaxHoldTime)
		{
			// Never got to attack (path blocked, wrong angle): give someone else a chance
			E.bHasToken = false;
			E.HeldFor = 0.f;
			E.CooldownUntil = Now + Settings->RetryDelay;
		}
	}

	UpdateRoles();

	if (Settings->bDebugDraw)
	{
		for (const auto& Pair : Entries)
		{
			const ABaseEnemyCharacter* Enemy = Pair.Key.Get();
			if (!Enemy) continue;
			const FEntry& E = Pair.Value;
			const FString Text = FString::Printf(TEXT("%s%s"), E.bInner ? TEXT("INNER") : TEXT("OUTER"), E.bHasToken ? TEXT(" +TOKEN") : TEXT(""));
			DrawDebugString(GetWorld(), Enemy->GetActorLocation() + FVector(0, 0, 130), Text, nullptr,
				E.bHasToken ? FColor::Red : (E.bInner ? FColor::Yellow : FColor::Cyan), 0.f, true);
		}
	}
}
