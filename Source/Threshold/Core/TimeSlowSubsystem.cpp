#include "TimeSlowSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Engine/World.h"

void UTimeSlowSubsystem::RequestSlowdown(const FTimeSlowSettings& Settings)
{
	// A deeper slowdown already running wins over a lighter one
	if (Phase != EPhase::Idle && Settings.TimeScale > Active.TimeScale)
	{
		return;
	}

	Active = Settings;
	StartScale = CurrentScale;
	PhaseTime = 0.f;
	Phase = (Active.BlendIn > 0.f) ? EPhase::BlendIn : EPhase::Hold;
}

void UTimeSlowSubsystem::Tick(float DeltaTime)
{
	// FApp::GetDeltaTime is the real frame time, unaffected by global time dilation
	PhaseTime += FApp::GetDeltaTime();

	switch (Phase)
	{
	case EPhase::BlendIn:
	{
		const float Alpha = FMath::Clamp(PhaseTime / FMath::Max(Active.BlendIn, KINDA_SMALL_NUMBER), 0.f, 1.f);
		ApplyScale(FMath::Lerp(StartScale, Active.TimeScale, Alpha));
		if (Alpha >= 1.f) { Phase = EPhase::Hold; PhaseTime = 0.f; }
		break;
	}
	case EPhase::Hold:
		ApplyScale(Active.TimeScale);
		if (PhaseTime >= Active.Hold) { Phase = EPhase::BlendOut; PhaseTime = 0.f; }
		break;

	case EPhase::BlendOut:
	{
		const float Alpha = FMath::Clamp(PhaseTime / FMath::Max(Active.BlendOut, KINDA_SMALL_NUMBER), 0.f, 1.f);
		ApplyScale(FMath::Lerp(Active.TimeScale, 1.f, Alpha));
		if (Alpha >= 1.f) { ApplyScale(1.f); Phase = EPhase::Idle; }
		break;
	}
	default:
		break;
	}
}

void UTimeSlowSubsystem::ApplyScale(float Scale)
{
	CurrentScale = Scale;
	UGameplayStatics::SetGlobalTimeDilation(this, Scale);
}

void UTimeSlowSubsystem::Deinitialize()
{
	if (Phase != EPhase::Idle)
	{
		ApplyScale(1.f);
		Phase = EPhase::Idle;
	}
	Super::Deinitialize();
}
