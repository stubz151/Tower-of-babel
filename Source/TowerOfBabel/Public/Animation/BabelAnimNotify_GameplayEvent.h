#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "BabelAnimNotify_GameplayEvent.generated.h"

/**
 * Drop on an attack montage frame to drive combat timing from the animation:
 * "Event.Attack.Hit" on the impact frame, "Event.Attack.ChainOpen" where recovery may be cancelled.
 */
UCLASS(meta = (DisplayName = "Babel Gameplay Event"))
class TOWEROFBABEL_API UBabelAnimNotify_GameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel", meta = (Categories = "Event"))
	FGameplayTag EventTag;
};
