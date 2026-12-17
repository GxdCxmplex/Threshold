#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BodyCloneActor.generated.h"

class USkeletalMeshComponent;
class UPoseableMeshComponent;
class USkinnedMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** How a clone looks and behaves. Ghost (afterimage) and cut half are both just settings of this. */
USTRUCT()
struct FBodyCloneSettings
{
	GENERATED_BODY()

	/** Applied to every material slot. */
	UPROPERTY() TObjectPtr<UMaterialInterface> Material;

	/** Optional: swapped in when the fade starts (a dedicated death-fade material). Empty keeps Material. */
	UPROPERTY() TObjectPtr<UMaterialInterface> FadeMaterial;

	/** Ragdoll the clone (cut halves) or freeze it in the copied pose (afterimage, no collision). */
	bool bSimulatePhysics = false;
	FVector StartVelocity = FVector::ZeroVector;

	/** Scalar parameter driven from FadeFrom to FadeTo after FadeDelay, over FadeDuration. The clone is destroyed at the end. */
	FName FadeParam;
	float FadeFrom = 1.f;
	float FadeTo = 0.f;
	float FadeDelay = 0.f;
	float FadeDuration = 0.5f;

	/** Cut halves: -1 left, +1 right, 0 = not a half. Sent to the fade material so it keeps only that side. */
	float SliceSide = 0.f;
	FName SliceEnabledParam = TEXT("SliceEnabled");
	FName KeepSideParam = TEXT("KeepSide");
};

/**
 * A disposable copy of a character's current pose: the Ruin afterimage and the two halves of a cut enemy.
 * Spawned by UExecutionComponent, destroys itself when its fade is done.
 */
UCLASS(NotBlueprintable)
class THRESHOLD_API ABodyCloneActor : public AActor
{
	GENERATED_BODY()

public:
	ABodyCloneActor();

	void Init(USkeletalMeshComponent* Source, const FBodyCloneSettings& InSettings);

	virtual void Tick(float DeltaTime) override;

private:
	void SetFadeValue(float Value);

	/** Physics clone (cut halves): a real skeletal mesh that ragdolls. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	/** Frozen clone (afterimage): a poseable mesh holds the copied pose reliably. */
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPoseableMeshComponent> Poseable;

	/** Whichever of the two is in use. */
	UPROPERTY()
	TObjectPtr<USkinnedMeshComponent> Shown;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids;

	FBodyCloneSettings Settings;
	float Elapsed = 0.f;
	bool bFadeStarted = false;
};
