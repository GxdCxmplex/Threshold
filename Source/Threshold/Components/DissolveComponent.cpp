#include "Threshold/Components/DissolveComponent.h"

#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

namespace
{
	// Must match the default of DissolveHeight in the material: far below everything = body intact
	constexpr float IntactHeight = -100000.f;
}

UDissolveComponent::UDissolveComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UDissolveComponent::StartDissolve(float InDuration, UNiagaraSystem* InEmbers)
{
	ACharacter* Char = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Char ? Char->GetMesh() : nullptr;
	if (!Mesh) return;

	Duration = FMath::Max(InDuration, 0.1f);
	Elapsed = 0.f;

	// One dynamic instance per material slot, so every slot receives the same height
	Materials.Reset();
	for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
	{
		if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(i))
		{
			Materials.Add(MID);
		}
	}

	// Sweep range, stored relative to the actor so the telekinesis lift doesn't break it
	const FBox Box = Mesh->Bounds.GetBox();
	const float BaseZ = Char->GetActorLocation().Z;
	BottomOffset = Box.Min.Z - BaseZ - Margin;
	TopOffset = Box.Max.Z - BaseZ + Margin;

	if (InEmbers)
	{
		const FVector Loc = Char->GetActorLocation();
		// Spawned unattached, so it stays in world space and we move it by hand
		EmberComp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(), InEmbers, FVector(Loc.X, Loc.Y, Loc.Z + BottomOffset));
	}

	SetComponentTickEnabled(true);
}

void UDissolveComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		Finish();
		return;
	}

	Elapsed += DeltaTime;
	const float Alpha = FMath::Clamp(Elapsed / Duration, 0.f, 1.f);

	const FVector Loc = Owner->GetActorLocation();
	const float Height = Loc.Z + FMath::Lerp(BottomOffset, TopOffset, Alpha);

	for (UMaterialInstanceDynamic* MID : Materials)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(HeightParameter, Height);
		}
	}

	if (EmberComp)
	{
		EmberComp->SetWorldLocation(FVector(Loc.X, Loc.Y, Height));
	}

	if (Alpha >= 1.f)
	{
		Finish();
	}
}

void UDissolveComponent::CancelDissolve()
{
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		if (MID)
		{
			MID->SetScalarParameterValue(HeightParameter, IntactHeight);
		}
	}
	Finish();
}

void UDissolveComponent::Finish()
{
	SetComponentTickEnabled(false);
	if (EmberComp)
	{
		EmberComp->Deactivate(); // no new embers; existing ones finish, then it cleans itself up
		EmberComp = nullptr;
	}
}

void UDissolveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Finish();
	Super::EndPlay(EndPlayReason);
}
