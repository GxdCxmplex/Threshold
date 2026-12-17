#include "VisionTargetComponent.h"
#include "VisionSubsystem.h"
#include "Threshold/Enemies/BaseEnemyCharacter.h"
#include "Threshold/Data/EnemyCombatData.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Engine/World.h"

UVisionTargetComponent::UVisionTargetComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UVisionTargetComponent::BeginPlay()
{
	Super::BeginPlay();

	if (bKindFromEnemyAlignment)
	{
		if (const ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(GetOwner()))
		{
			if (const UEnemyCombatData* Data = Enemy->GetCombatData())
			{
				switch (Data->Alignment)
				{
				case EThresholdAlignment::Demonic: Kind = EVisionKind::Demonic; break;
				case EThresholdAlignment::Angelic: Kind = EVisionKind::Angelic; break;
				default: break; // Neutral keeps the Kind set on the component
				}
			}
		}
	}

	SetupVisionOnlyEffects();

	if (UWorld* World = GetWorld())
	{
		if (UVisionSubsystem* Vision = World->GetSubsystem<UVisionSubsystem>())
		{
			Vision->RegisterTarget(this);
		}
	}
}

void UVisionTargetComponent::SetupVisionOnlyEffects()
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	// The component's own settings win; otherwise an enemy's data asset provides them
	UNiagaraSystem* Aura = AuraSystem;
	UMaterialInterface* Overlay = OverlayMaterial;
	if (const ABaseEnemyCharacter* Enemy = Cast<ABaseEnemyCharacter>(Owner))
	{
		if (const UEnemyCombatData* Data = Enemy->GetCombatData())
		{
			if (!Aura) Aura = Data->VisionAura.LoadSynchronous();
			if (!Overlay) Overlay = Data->VisionOverlay.LoadSynchronous();
		}
	}
	ActiveOverlay = Overlay;
	if (Overlay)
	{
		// Own instance per enemy so each one sweeps independently
		OverlayMID = UMaterialInstanceDynamic::Create(Overlay, this);
		if (OverlayMID) OverlayMID->SetScalarParameterValue(RevealHeightParameter, HiddenHeight);
	}

	if (Aura)
	{
		USceneComponent* AttachTo = Owner->FindComponentByClass<USkeletalMeshComponent>();
		if (!AttachTo) AttachTo = Owner->GetRootComponent();
		if (AttachTo)
		{
			// Created switched off: it only exists while Vision is on
			AuraComp = UNiagaraFunctionLibrary::SpawnSystemAttached(Aura, AttachTo, NAME_None,
				FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
				/*bAutoDestroy*/ false, /*bAutoActivate*/ false);
			if (AuraComp) AuraComp->SetVisibility(false);
		}
	}
}

void UVisionTargetComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UVisionSubsystem* Vision = World->GetSubsystem<UVisionSubsystem>())
		{
			Vision->UnregisterTarget(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UVisionTargetComponent::SetRevealHeight(float Height)
{
	if (OverlayMID) OverlayMID->SetScalarParameterValue(RevealHeightParameter, Height);
	if (AuraComp) AuraComp->SetVariableFloat(RevealHeightParameter, Height);
}

void UVisionTargetComponent::BeginSweep()
{
	AActor* Owner = GetOwner();
	if (!Owner) return;

	// Union of mesh bounds (meshes only, so big collision capsules or triggers do not skew it)
	FBox Box(ForceInit);
	TInlineComponentArray<UMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		if (Mesh->IsVisible()) Box += Mesh->Bounds.GetBox();
	}

	if (RevealDuration <= KINDA_SMALL_NUMBER || !Box.IsValid)
	{
		bSweeping = false;
		SetComponentTickEnabled(false);
		SetRevealHeight(RevealedHeight);
		return;
	}

	SweepBottom = Box.Min.Z - RevealMargin;
	SweepTop = Box.Max.Z + RevealMargin;
	SweepElapsed = 0.f;
	bSweeping = true;
	SetRevealHeight(bSweepUpwards ? SweepBottom : SweepTop);
	SetComponentTickEnabled(true);
}

void UVisionTargetComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!bSweeping) { SetComponentTickEnabled(false); return; }

	// Real time: Vision holds global slow motion the whole time it is on
	SweepElapsed += FApp::GetDeltaTime();
	const float Alpha = FMath::Clamp(SweepElapsed / RevealDuration, 0.f, 1.f);
	const float Eased = FMath::InterpEaseOut(0.f, 1.f, Alpha, 2.f);

	if (Alpha >= 1.f)
	{
		bSweeping = false;
		SetComponentTickEnabled(false);
		SetRevealHeight(RevealedHeight); // fully open, whatever the mesh bounds were
		return;
	}

	const float From = bSweepUpwards ? SweepBottom : SweepTop;
	const float To = bSweepUpwards ? SweepTop : SweepBottom;
	SetRevealHeight(FMath::Lerp(From, To, Eased));
}

void UVisionTargetComponent::ApplyReveal(bool bVisionOn)
{
	bVisionOnCached = bVisionOn;

	AActor* Owner = GetOwner();
	if (!Owner) return;

	const bool bShow = bVisionOn && bRevealable;
	const bool bWasShowing = bShowing;
	bShowing = bShow;

	if (!bShow)
	{
		// Snap back, no smoothing
		bSweeping = false;
		SetComponentTickEnabled(false);
		SetRevealHeight(HiddenHeight);
	}
	else if (!bWasShowing)
	{
		SetRevealHeight(HiddenHeight);
	}

	TInlineComponentArray<UMeshComponent*> Meshes;
	Owner->GetComponents(Meshes);
	for (UMeshComponent* Mesh : Meshes)
	{
		Mesh->SetCustomDepthStencilValue(static_cast<int32>(Kind));
		Mesh->SetRenderCustomDepth(bShow);
		if (ActiveOverlay)
		{
			UMaterialInterface* Mat = OverlayMID ? static_cast<UMaterialInterface*>(OverlayMID.Get()) : ActiveOverlay.Get();
			Mesh->SetOverlayMaterial(bShow ? Mat : nullptr);
		}
	}

	if (AuraComp)
	{
		if (bShow)
		{
			AuraComp->SetVisibility(true);
			AuraComp->Activate(true);
		}
		else
		{
			AuraComp->Deactivate();
			AuraComp->SetVisibility(false);
		}
	}

	// Start the sweep only on the off -> on transition (repeat calls must not restart it)
	if (bShow && !bWasShowing)
	{
		BeginSweep();
	}
}

void UVisionTargetComponent::SetRevealable(bool bNewRevealable)
{
	if (bRevealable == bNewRevealable) return;
	bRevealable = bNewRevealable;
	ApplyReveal(bVisionOnCached);
}
