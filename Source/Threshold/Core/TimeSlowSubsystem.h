#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TimeSlowSubsystem.generated.h"

/** One slowdown. Put it in an ability's data asset and pass it to RequestSlowdown. All times are real seconds. */
USTRUCT(BlueprintType)
struct THRESHOLD_API FTimeSlowSettings
{
	GENERATED_BODY()

	/** 1 = normal speed, 0.3 = 30% speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float TimeScale = 0.3f;

	/** Time to drop into the slowdown. Short keeps it punchy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float BlendIn = 0.05f;

	/** Time spent at the slow speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float Hold = 0.25f;

	/** Time to ease back to normal. A longer ease feels smoother than a snap. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float BlendOut = 0.25f;
};

/**
 * Global slow-motion with an ease in, a hold and an ease out, measured in REAL time
 * (so a 0.25s hold is 0.25s on the clock, not 0.25s of slowed game time).
 *
 * Only ticks while a slowdown is running. If two requests overlap, the deeper one wins.
 * Note: hitstop uses world-time timers, so a hit landing during a slowdown freezes for longer.
 */
UCLASS()
class THRESHOLD_API UTimeSlowSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	void RequestSlowdown(const FTimeSlowSettings& Settings);

	/**
	 * Slow down and stay slow until EndHeldSlowdown. Uses TimeScale and BlendIn from Settings
	 * (Hold and BlendOut are ignored; BlendOut is given when you end it).
	 */
	void BeginHeldSlowdown(const FTimeSlowSettings& Settings);
	void EndHeldSlowdown(float BlendOut);

	bool IsSlowing() const { return Phase != EPhase::Idle; }

	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return Phase != EPhase::Idle; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTimeSlowSubsystem, STATGROUP_Tickables); }
	virtual void Deinitialize() override;

private:
	enum class EPhase : uint8 { Idle, BlendIn, Hold, BlendOut };

	void ApplyScale(float Scale);

	EPhase Phase = EPhase::Idle;
	FTimeSlowSettings Active;
	float PhaseTime = 0.f;
	float StartScale = 1.f;
	float CurrentScale = 1.f;
	bool bHeld = false;
};
