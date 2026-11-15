// Fill out your copyright notice in the Description page of Project Settings.


#include "ThresholdGameModeBase.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"


void AThresholdGameModeBase::HandlePlayerDeath(AController* DeadController)
{
    GetWorldTimerManager().SetTimer(RestartTimer, this, &AThresholdGameModeBase::ReloadLevel, RestartDelay, false);
}

void AThresholdGameModeBase::ReloadLevel()
{
    UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}
