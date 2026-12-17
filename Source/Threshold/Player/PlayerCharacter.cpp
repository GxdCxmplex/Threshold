#include "PlayerCharacter.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Components/CapsuleComponent.h"
#include "Threshold/Components/HealthComponent.h"
#include "Threshold/Components/PlayerCombatComponent.h"
#include "Threshold/Components/FormVfxComponent.h"
#include "Threshold/Vision/ThresholdVisionComponent.h"
#include "Threshold/Abilities/ExecutionComponent.h"
#include "Threshold/Abilities/DashAttackComponent.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "Engine/World.h"

APlayerCharacter::APlayerCharacter()
{
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 300.f;
	CameraBoom->bUsePawnControlRotation = true;
	// Pivot around the upper body instead of the capsule center
	CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 60.f));

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	Health = CreateDefaultSubobject<UHealthComponent>(TEXT("Health"));
	Combat = CreateDefaultSubobject<UPlayerCombatComponent>(TEXT("Combat"));
	FormVfx = CreateDefaultSubobject<UFormVfxComponent>(TEXT("FormVfx"));
	Vision = CreateDefaultSubobject<UThresholdVisionComponent>(TEXT("Vision"));
	Execution = CreateDefaultSubobject<UExecutionComponent>(TEXT("Execution"));
	Dash = CreateDefaultSubobject<UDashAttackComponent>(TEXT("Dash"));

	// Strafing: the character smoothly turns to face where the camera looks,
	// so attacks go toward the camera and directional dodges make sense.
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	Movement->bOrientRotationToMovement = false;
	Movement->bUseControllerDesiredRotation = true;
	Movement->RotationRate = FRotator(0.f, 720.f, 0.f);
}

void APlayerCharacter::BeginPlay()
{
	Super::BeginPlay();
	if (Health)
	{
		Health->OnDeath.AddDynamic(this, &APlayerCharacter::HandleDeath);
	}
	// Limit how far the camera can look up and down
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->ViewPitchMin = MinPitch;
			PC->PlayerCameraManager->ViewPitchMax = MaxPitch;
		}
	}
}

void APlayerCharacter::HandleDeath(AActor* Killer)
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	UAnimMontage* Montage = DeathMontage.LoadSynchronous();
	UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	if (Montage && Anim)
	{
		Anim->Montage_Play(Montage);
		// Hold the last frame instead of standing back up
		FTimerHandle FreezeHandle;
		GetWorldTimerManager().SetTimer(FreezeHandle, [this]() { if (GetMesh()) GetMesh()->bPauseAnims = true; },
			FMath::Max(0.1f, Montage->GetPlayLength() - 0.05f), false);
	}
	else if (GetMesh())
	{
		GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
		GetMesh()->SetSimulatePhysics(true);
	}

	GetWorldTimerManager().SetTimer(RestartTimer, this, &APlayerCharacter::RestartLevel, RestartDelay, false);
}

void APlayerCharacter::RestartLevel()	
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (auto* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction) EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Move);
		if (LookAction) EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::Look);
		if (AttackAction) EIC->BindAction(AttackAction, ETriggerEvent::Started, this, &APlayerCharacter::OnAttack);
		if (DodgeAction) EIC->BindAction(DodgeAction, ETriggerEvent::Started, this, &APlayerCharacter::OnDodge);
		if (SwitchFormAction) EIC->BindAction(SwitchFormAction, ETriggerEvent::Started, this, &APlayerCharacter::OnSwitchForm);
		if (VisionAction) EIC->BindAction(VisionAction, ETriggerEvent::Started, this, &APlayerCharacter::OnVisionBegin);
		if (VisionAction) EIC->BindAction(VisionAction, ETriggerEvent::Completed, this, &APlayerCharacter::OnVisionEnd);
		if (ExecuteAction) EIC->BindAction(ExecuteAction, ETriggerEvent::Started, this, &APlayerCharacter::StartExecution);
		if (DashAction) EIC->BindAction(DashAction, ETriggerEvent::Triggered, this, &APlayerCharacter::TryDash);
	}
}

void APlayerCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void APlayerCharacter::Look(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

void APlayerCharacter::OnAttack()
{
	Combat->TryLightAttack();
}

void APlayerCharacter::OnDodge()
{
	Combat->TryDodge();
}

void APlayerCharacter::OnSwitchForm()
{
	Combat->CycleForm();
}

void APlayerCharacter::OnVisionBegin()
{
	Vision->SetVisionActive(true);
}

void APlayerCharacter::OnVisionEnd()
{
	Vision->SetVisionActive(false);
}

void APlayerCharacter::StartExecution()
{
	Execution->TryExecute();
}

void APlayerCharacter::TryDash()
{
	Dash->TryDash();
}
