#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "GameplayTagContainer.h"
#include "BabelAnimNotifyState_GrantTag.generated.h"

/**
 * Grants a gameplay tag to the owner for the length of the notify state. Put it on montages to author
 * combat windows on the animation itself, frame-accurate:
 *   State.HyperArmor   - the swing's armoured frames (heavy attacks, enemy slams)
 *   State.Invulnerable - the dodge roll's i-frames
 *   State.Parrying     - the parry's active frames
 * Counted, so overlapping windows and the code's own tags don't remove each other.
 */
UCLASS(meta = (DisplayName = "Babel: Grant Tag Window"))
class TOWEROFBABEL_API UBabelAnimNotifyState_GrantTag : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel")
	FGameplayTag Tag;
};
