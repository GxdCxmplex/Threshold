#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ANS_AttackTrail.generated.h"

class UNiagaraSystem;

/**
 * Place on an attack montage over the frames where the ribbon should draw.
 * TrailSockets decides which sockets/bones carry it (e.g. hand_r for a right
 * punch, hand_l for a left punch, both for a double strike).
 * The Niagara system comes from the active form's AttackTrail unless
 * OverrideSystem is set here.
 */
UCLASS()
class THRESHOLD_API UANS_AttackTrail : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	UPROPERTY(EditAnywhere, Category = "Trail")
	TArray<FName> TrailSockets = { FName(TEXT("hand_r")) };

	/** Leave empty to use the current form's AttackTrail. */
	UPROPERTY(EditAnywhere, Category = "Trail")
	TSoftObjectPtr<UNiagaraSystem> OverrideSystem;
};
