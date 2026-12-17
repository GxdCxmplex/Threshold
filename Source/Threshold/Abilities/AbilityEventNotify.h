#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "AbilityEventNotify.generated.h"

/**
 * One notify for every ability timing point. Put it on a montage and type the event name:
 *   Ruin montage:  "Slice" (the cut lands), "RibbonOff" (the sword trail stops)
 *   Dash montage:  "DashHit" (the strike lands)
 * It forwards the name to the owner's execution and dash components.
 */
UCLASS(meta = (DisplayName = "Ability Event"))
class THRESHOLD_API UAbilityEventNotify : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ability")
	FName EventName;

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override { return EventName.IsNone() ? TEXT("Ability Event") : EventName.ToString(); }
};
