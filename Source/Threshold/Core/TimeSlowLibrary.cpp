#include "TimeSlowLibrary.h"
#include "TimeSlowSubsystem.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

void UTimeSlowLibrary::SlowTime(const UObject* WorldContextObject, float TimeScale, float BlendIn, float Hold, float BlendOut)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	if (!World) return;

	if (UTimeSlowSubsystem* Slow = World->GetSubsystem<UTimeSlowSubsystem>())
	{
		FTimeSlowSettings Settings;
		Settings.TimeScale = FMath::Clamp(TimeScale, 0.01f, 1.f);
		Settings.BlendIn = BlendIn;
		Settings.Hold = Hold;
		Settings.BlendOut = BlendOut;
		Slow->RequestSlowdown(Settings);
	}
}
