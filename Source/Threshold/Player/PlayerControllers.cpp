// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerControllers.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedInputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "InputMappingContext.h"
#include "Threshold/ThresholdGameModeBase.h"
#include "GameFramework/CharacterMovementComponent.h"

void APlayerControllers::BeginPlay()
{
    Super::BeginPlay();

    if (auto* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
    {
        if (DefaultContext) Sub->AddMappingContext(DefaultContext, 0);
    }
}

void APlayerControllers::SetupInputComponent()
{
	Super::SetupInputComponent();
	if (auto* EnhancedInputComponent = Cast<UEnhancedInputComponent>(InputComponent))
	{
		if (RestartAction)
		{
			EnhancedInputComponent->BindAction(RestartAction, ETriggerEvent::Triggered, this, &APlayerControllers::OnRestart);
		}
	}
}

void APlayerControllers::OnRestart()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}
