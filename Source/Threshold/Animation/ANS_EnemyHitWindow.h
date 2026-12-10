#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ANS_EnemyHitWindow.generated.h"

/**
 * Place on an enemy attack montage over the frames where the strike can hurt.
 * Everything before it is the wind-up the player gets to read and dodge.
 */
UCLASS()
class THRESHOLD_API UANS_EnemyHitWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	/** Sockets or bones the sweep follows, e.g. hand_r for a right-hand swing. */
	UPROPERTY(EditAnywhere, Category = "Hit")
	TArray<FName> Sockets = { FName(TEXT("hand_r")) };
};
