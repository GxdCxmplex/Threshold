#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Animation/AnimMontage.h"
#include "Threshold/Combat/CombatTypes.h"
#include "DodgeData.generated.h"

/**
 * Dodge tuning and animations (DA_Dodge). One montage per direction;
 * diagonal input snaps to the nearest of the four.
 */
UCLASS(BlueprintType)
class THRESHOLD_API UDodgeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TSoftObjectPtr<UAnimMontage> ForwardMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TSoftObjectPtr<UAnimMontage> BackMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TSoftObjectPtr<UAnimMontage> LeftMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Montages")
	TSoftObjectPtr<UAnimMontage> RightMontage;

	/** Seconds after a dodge ends before the next one is allowed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float Cooldown = 0.4f;

	/** Speed of the dodge movement (the animations are expected to be in-place). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
	float DodgeSpeed = 700.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (ClampMin = "0.1"))
	float PlayRate = 1.f;

	UAnimMontage* GetMontage(EDodgeDirection Direction) const
	{
		switch (Direction)
		{
		case EDodgeDirection::Forward: return ForwardMontage.LoadSynchronous();
		case EDodgeDirection::Back:    return BackMontage.LoadSynchronous();
		case EDodgeDirection::Left:    return LeftMontage.LoadSynchronous();
		case EDodgeDirection::Right:   return RightMontage.LoadSynchronous();
		}
		return nullptr;
	}
};
