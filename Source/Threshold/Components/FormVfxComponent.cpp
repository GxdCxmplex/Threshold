#include "FormVfxComponent.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Threshold/Data/ThresholdFormData.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

void UFormVfxComponent::BeginPlay()
{
	Super::BeginPlay();

	if (auto* Combat = GetOwner()->FindComponentByClass<UPlayerCombatComponent>())
	{
		Combat->OnFormChanged.AddDynamic(this, &UFormVfxComponent::HandleFormChanged);
		ApplyForm(Combat->GetCurrentForm()); // starting form
	}
}

void UFormVfxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (auto* Combat = GetOwner() ? GetOwner()->FindComponentByClass<UPlayerCombatComponent>() : nullptr)
	{
		Combat->OnFormChanged.RemoveAll(this);
	}
	ClearVfx();
	Super::EndPlay(EndPlayReason);
}

void UFormVfxComponent::HandleFormChanged(UThresholdFormData* NewForm, UThresholdFormData* OldForm)
{
	ApplyForm(NewForm);
}

void UFormVfxComponent::ApplyForm(const UThresholdFormData* Form)
{
	ClearVfx();

	const ACharacter* Char = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Char ? Char->GetMesh() : nullptr;
	if (!Form || !Mesh) return;

	for (const FFormAttachedVfx& Entry : Form->ArmVfx)
	{
		UNiagaraSystem* System = Entry.System.LoadSynchronous();
		if (!System) continue;

		if (!Mesh->DoesSocketExist(Entry.AttachSocket))
		{
			UE_LOG(LogTemp, Warning, TEXT("FormVfx: socket/bone %s does not exist on the mesh"), *Entry.AttachSocket.ToString());
			continue;
		}

		UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Mesh, Entry.AttachSocket,
			Entry.LocationOffset, Entry.RotationOffset, Entry.Scale,
			EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ false, ENCPoolMethod::None);

		if (Comp)
		{
			Comp->SetVariableLinearColor(TEXT("FormColor"), Form->ThemeColor);
			ActiveVfx.Add(Comp);
		}
	}
}

void UFormVfxComponent::ClearVfx()
{
	for (UNiagaraComponent* Comp : ActiveVfx)
	{
		if (Comp) Comp->DestroyComponent();
	}
	ActiveVfx.Reset();
}
