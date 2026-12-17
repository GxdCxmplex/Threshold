#include "EncounterActor.h"
#include "EncounterData.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Components/HealthComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "AIController.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "NavigationSystem.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Engine/World.h"
#include "TimerManager.h"

AEncounterActor::AEncounterActor()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	StartTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("StartTrigger"));
	StartTrigger->SetupAttachment(Root);
	StartTrigger->SetBoxExtent(FVector(400.f, 400.f, 200.f));
	StartTrigger->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
	StartTrigger->SetGenerateOverlapEvents(true);
}

void AEncounterActor::BeginPlay()
{
	Super::BeginPlay();

	StartTrigger->OnComponentBeginOverlap.AddDynamic(this, &AEncounterActor::HandleTriggerOverlap);

	if (bAutoStart)
	{
		StartEncounter();
	}
}

void AEncounterActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(WaveTimer);
	GetWorldTimerManager().ClearTimer(SpawnTimer);
	if (PlayerHealth)
	{
		PlayerHealth->OnDeath.RemoveDynamic(this, &AEncounterActor::HandlePlayerDeath);
	}
	Super::EndPlay(EndPlayReason);
}

int32 AEncounterActor::GetTotalWaves() const
{
	return Data ? Data->Waves.Num() : 0;
}

int32 AEncounterActor::GetEnemiesRemaining() const
{
	int32 Count = SpawnQueue.Num();
	for (const TWeakObjectPtr<ABaseEnemyCharacter>& E : Alive)
	{
		if (E.IsValid()) ++Count;
	}
	return Count;
}

// ---------------------------------------------------------------------------
// Starting
// ---------------------------------------------------------------------------

void AEncounterActor::HandleTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	const APawn* Pawn = Cast<APawn>(OtherActor);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		StartEncounter();
	}
}

void AEncounterActor::StartEncounter()
{
	if (State != EEncounterState::Idle) return;
	if (!Data || Data->Waves.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no Encounter Data or it has no waves."), *GetName());
		return;
	}

	Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player.IsValid()) return;

	if (SpawnPoints.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no spawn points set; enemies will spawn around the encounter actor."), *GetName());
	}

	PlayerHealth = Player->FindComponentByClass<UHealthComponent>();
	if (PlayerHealth)
	{
		PlayerHealth->OnDeath.AddDynamic(this, &AEncounterActor::HandlePlayerDeath);
	}

	OnEncounterStarted.Broadcast();
	BeginWave(0);
}

// ---------------------------------------------------------------------------
// Waves
// ---------------------------------------------------------------------------

void AEncounterActor::BeginWave(int32 Index)
{
	if (!Data || !Data->Waves.IsValidIndex(Index)) { Finish(true); return; }

	WaveIndex = Index;
	State = EEncounterState::WaveDelay;

	const float Delay = Data->Waves[Index].DelayBeforeWave;
	if (Delay <= KINDA_SMALL_NUMBER)
	{
		StartSpawningWave();
	}
	else
	{
		GetWorldTimerManager().SetTimer(WaveTimer, this, &AEncounterActor::StartSpawningWave, Delay, false);
	}
}

void AEncounterActor::StartSpawningWave()
{
	const FEncounterWave& Wave = Data->Waves[WaveIndex];

	SpawnQueue.Reset();
	for (const FEncounterSpawn& Entry : Wave.Enemies)
	{
		for (int32 i = 0; i < Entry.Count; ++i)
		{
			if (Entry.EnemyClass) SpawnQueue.Add(Entry.EnemyClass);
		}
	}
	// Shuffle so demonic and angelic enemies do not always arrive in the order they were listed
	for (int32 i = SpawnQueue.Num() - 1; i > 0; --i)
	{
		SpawnQueue.Swap(i, FMath::RandRange(0, i));
	}

	State = EEncounterState::Spawning;
	OnWaveStarted.Broadcast(WaveIndex, GetTotalWaves());
	OnEnemiesRemainingChanged.Broadcast(GetEnemiesRemaining());

	if (SpawnQueue.Num() == 0) { CheckProgress(); return; }

	if (Wave.SpawnInterval <= KINDA_SMALL_NUMBER)
	{
		while (SpawnQueue.Num() > 0) SpawnNext();
	}
	else
	{
		SpawnNext(); // the first one at once
		if (SpawnQueue.Num() > 0)
		{
			GetWorldTimerManager().SetTimer(SpawnTimer, this, &AEncounterActor::SpawnNext, Wave.SpawnInterval, true);
		}
	}
}

void AEncounterActor::SpawnNext()
{
	if (SpawnQueue.Num() == 0 || State == EEncounterState::Failed || State == EEncounterState::Completed)
	{
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		return;
	}

	const TSubclassOf<ABaseEnemyCharacter> EnemyClass = SpawnQueue.Pop();
	SpawnEnemy(EnemyClass);

	if (SpawnQueue.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		State = EEncounterState::Active;
		CheckProgress();
	}
}

FVector AEncounterActor::PickSpawnLocation(const AActor* PlayerActor, FRotator& OutFacing) const
{
	// Prefer spawn points that are not right next to the player
	TArray<const AActor*> Candidates;
	for (const AActor* Point : SpawnPoints)
	{
		if (!Point) continue;
		if (!PlayerActor || FVector::Dist2D(Point->GetActorLocation(), PlayerActor->GetActorLocation()) >= Data->MinSpawnDistanceFromPlayer)
		{
			Candidates.Add(Point);
		}
	}
	if (Candidates.Num() == 0)
	{
		for (const AActor* Point : SpawnPoints) if (Point) Candidates.Add(Point);
	}

	FVector Base = GetActorLocation();
	if (Candidates.Num() > 0) Base = Candidates[FMath::RandRange(0, Candidates.Num() - 1)]->GetActorLocation();

	const FVector2D Spread = FMath::RandPointInCircle(Data->SpawnSpread);
	FVector Location = Base + FVector(Spread.X, Spread.Y, 0.f);

	if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()))
	{
		FNavLocation Projected;
		if (Nav->ProjectPointToNavigation(Location, Projected, FVector(300.f, 300.f, 400.f)))
		{
			Location = Projected.Location;
		}
	}

	OutFacing = FRotator::ZeroRotator;
	if (PlayerActor)
	{
		OutFacing.Yaw = (PlayerActor->GetActorLocation() - Location).Rotation().Yaw;
	}
	return Location;
}

void AEncounterActor::SpawnEnemy(TSubclassOf<ABaseEnemyCharacter> EnemyClass)
{
	if (!EnemyClass) return;

	FRotator Facing;
	const FVector Location = PickSpawnLocation(Player.Get(), Facing);

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	ABaseEnemyCharacter* Enemy = GetWorld()->SpawnActor<ABaseEnemyCharacter>(EnemyClass, Location + FVector(0.f, 0.f, 90.f), Facing, Params);
	if (!Enemy) return;

	Enemy->OnDied.AddDynamic(this, &AEncounterActor::HandleEnemyDied);
	Alive.Add(Enemy);

	if (UNiagaraSystem* Vfx = Data->SpawnVfx.LoadSynchronous())
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), Vfx, Location);
	}

	if (Data->bEnemiesStartAlerted)
	{
		EngageEnemy(Enemy, 0);
	}
	OnEnemiesRemainingChanged.Broadcast(GetEnemiesRemaining());
}

void AEncounterActor::EngageEnemy(TWeakObjectPtr<ABaseEnemyCharacter> WeakEnemy, int32 Attempt)
{
	ABaseEnemyCharacter* Enemy = WeakEnemy.Get();
	if (!Enemy || Enemy->IsDead() || !Player.IsValid()) return;

	// The controller and its Blackboard appear a moment after the spawn: retry a few times
	AAIController* AI = Cast<AAIController>(Enemy->GetController());
	UBlackboardComponent* BB = AI ? AI->GetBlackboardComponent() : nullptr;
	if (!BB)
	{
		if (Attempt < 10)
		{
			FTimerHandle Handle;
			GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateUObject(this, &AEncounterActor::EngageEnemy, WeakEnemy, Attempt + 1), 0.15f, false);
		}
		return;
	}

	BB->SetValueAsObject(TargetKeyName, Player.Get());
	Enemy->SetAwareness(EEnemyAwareness::Alerted);
}

// ---------------------------------------------------------------------------
// Progress
// ---------------------------------------------------------------------------

void AEncounterActor::HandleEnemyDied(ABaseEnemyCharacter* Enemy)
{
	Alive.RemoveAll([Enemy](const TWeakObjectPtr<ABaseEnemyCharacter>& E) { return !E.IsValid() || E.Get() == Enemy; });
	OnEnemiesRemainingChanged.Broadcast(GetEnemiesRemaining());
	CheckProgress();
}

void AEncounterActor::CheckProgress()
{
	if (State != EEncounterState::Active && State != EEncounterState::Spawning) return;
	if (SpawnQueue.Num() > 0) return; // still spawning this wave

	int32 Living = 0;
	for (const TWeakObjectPtr<ABaseEnemyCharacter>& E : Alive) if (E.IsValid()) ++Living;

	const bool bLastWave = WaveIndex >= GetTotalWaves() - 1;
	const int32 Threshold = bLastWave ? 0 : Data->Waves[WaveIndex].NextWaveWhenAliveAtMost;
	if (Living > Threshold) return;

	OnWaveCleared.Broadcast(WaveIndex);
	if (bLastWave)
	{
		Finish(true);
	}
	else
	{
		BeginWave(WaveIndex + 1);
	}
}

void AEncounterActor::HandlePlayerDeath(AActor* Killer)
{
	Finish(false);
}

void AEncounterActor::Finish(bool bSuccess)
{
	if (State == EEncounterState::Completed || State == EEncounterState::Failed) return;

	GetWorldTimerManager().ClearTimer(WaveTimer);
	GetWorldTimerManager().ClearTimer(SpawnTimer);
	SpawnQueue.Reset();

	State = bSuccess ? EEncounterState::Completed : EEncounterState::Failed;
	if (bSuccess) OnEncounterCompleted.Broadcast();
	else OnEncounterFailed.Broadcast();
}
