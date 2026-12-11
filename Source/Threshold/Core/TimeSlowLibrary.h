#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "TimeSlowLibrary.generated.h"

/** Blueprint access to the slowdown, handy for testing before abilities exist. */
UCLASS()
class THRESHOLD_API UTimeSlowLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Threshold|Time", meta = (WorldContext = "WorldContextObject"))
	static void SlowTime(const UObject* WorldContextObject, float TimeScale = 0.3f, float BlendIn = 0.05f,
		float Hold = 0.25f, float BlendOut = 0.25f);
};
