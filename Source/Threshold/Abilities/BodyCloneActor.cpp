#include "BodyCloneActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BodyInstance.h"

ABodyCloneActor::ABodyCloneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);

	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SetRootComponent(Mesh);

	Poseable = CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("Poseable"));
	Poseable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Poseable->SetupAttachment(Mesh);
}

void ABodyCloneActor::Init(USkeletalMeshComponent* Source, const FBodyCloneSettings& InSettings)
{
	Settings = InSettings;
	if (!Source || !Source->GetSkeletalMeshAsset()) { Destroy(); return; }

	SetActorTransform(Source->GetComponentTransform());

	if (Settings.bSimulatePhysics)
	{
		Shown = Mesh;
		Poseable->DestroyComponent();
		Mesh->SetSkeletalMesh(Source->GetSkeletalMeshAsset());
		if (UPhysicsAsset* Phys = Source->GetPhysicsAsset()) Mesh->SetPhysicsAsset(Phys);
		Mesh->SetAnimationMode(EAnimationMode::AnimationCustomMode);
	}
	else
	{
		Shown = Poseable; // the root skeletal mesh has no asset, so it draws nothing
		Poseable->SetRelativeTransform(FTransform::Identity);
		Poseable->SetSkinnedAssetAndUpdate(Source->GetSkeletalMeshAsset());
		Poseable->CopyPoseFromSkeletalComponent(Source); // snapshot of the current pose
		Poseable->SetVisibility(true);
		Poseable->SetHiddenInGame(false);
		Poseable->SetBoundsScale(4.f); // never culled by a stale bound
		Poseable->SetCastShadow(false);
		Poseable->MarkRenderStateDirty();
	}

	// Own material instance per slot so the fade can be driven
	if (Settings.Material)
	{
		const int32 Num = Shown->GetNumMaterials();
		for (int32 i = 0; i < Num; ++i)
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Settings.Material, this);
			Shown->SetMaterial(i, Mid);
			Mids.Add(Mid);
		}
	}
	SetFadeValue(Settings.FadeFrom);

	if (!Settings.bSimulatePhysics)
	{
		SetActorEnableCollision(false);
		return;
	}

	// Collides with the world only: never with the player, enemies, the camera, or the other half
	Mesh->SetCollisionObjectType(ECC_PhysicsBody);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Mesh->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetSimulatePhysics(true);

	// Put every physics body where the source bone is, so the ragdoll starts from the pose on screen
	for (FBodyInstance* Body : Mesh->Bodies)
	{
		if (!Body || !Body->BodySetup.IsValid()) continue;
		const FName Bone = Body->BodySetup->BoneName;
		if (Source->GetBoneIndex(Bone) == INDEX_NONE) continue;
		Body->SetBodyTransform(Source->GetSocketTransform(Bone, RTS_World), ETeleportType::TeleportPhysics);
	}

	if (!Settings.StartVelocity.IsNearlyZero())
	{
		Mesh->SetAllPhysicsLinearVelocity(Settings.StartVelocity);
	}
}

void ABodyCloneActor::SetFadeValue(float Value)
{
	if (Settings.FadeParam.IsNone()) return;
	for (UMaterialInstanceDynamic* Mid : Mids)
	{
		if (Mid) Mid->SetScalarParameterValue(Settings.FadeParam, Value);
	}
}

void ABodyCloneActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	Elapsed += DeltaTime;
	if (Elapsed < Settings.FadeDelay) return;

	if (!bFadeStarted)
	{
		bFadeStarted = true;
		if (Settings.FadeMaterial && Shown)
		{
			Mids.Reset();
			const int32 Num = Shown->GetNumMaterials();
			for (int32 i = 0; i < Num; ++i)
			{
				UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Settings.FadeMaterial, this);
				Shown->SetMaterial(i, Mid);
				if (Settings.SliceSide != 0.f)
				{
					// Same cut as the slice material: keep only this half
					Mid->SetScalarParameterValue(Settings.SliceEnabledParam, 1.f);
					Mid->SetScalarParameterValue(Settings.KeepSideParam, Settings.SliceSide);
				}
				else
				{
					Mid->SetScalarParameterValue(Settings.SliceEnabledParam, 0.f);
				}
				Mids.Add(Mid);
			}
			SetFadeValue(Settings.FadeFrom);
		}
	}

	const float Alpha = FMath::Clamp((Elapsed - Settings.FadeDelay) / FMath::Max(Settings.FadeDuration, 0.01f), 0.f, 1.f);
	SetFadeValue(FMath::Lerp(Settings.FadeFrom, Settings.FadeTo, Alpha));
	if (Alpha >= 1.f) Destroy();
}
