// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ThresholdGameModeBase.generated.h"

/**
 * 
 */
UCLASS()
class THRESHOLD_API AThresholdGameModeBase : public AGameModeBase
{
	GENERATED_BODY()

public:
    void HandlePlayerDeath(AController* DeadController);

protected:
    UPROPERTY(EditDefaultsOnly, Category = "Flow", meta = (ClampMin = "0.0"))
    float RestartDelay = 3.f;

    void ReloadLevel();
    FTimerHandle RestartTimer;
	
};
