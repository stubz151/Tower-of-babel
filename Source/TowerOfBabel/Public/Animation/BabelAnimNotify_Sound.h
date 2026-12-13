#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Audio/BabelAudioTypes.h"
#include "BabelAnimNotify_Sound.generated.h"

/**
 * Put on the frame a foot hits the ground in a walk, run or stop animation. Plays the character's footstep
 * (heavy or light, louder at speed). Set bFootstepsFromAnimNotifies on the character so stride tracking stops.
 */
UCLASS(meta = (DisplayName = "Babel Footstep"))
class TOWEROFBABEL_API UBabelAnimNotify_Footstep : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override { return TEXT("Babel Footstep"); }
};

/** Any Babel sound cue on a frame: a swing whoosh, a grunt, a cloth swish, a weapon scrape. */
UCLASS(meta = (DisplayName = "Babel Sound Cue"))
class TOWEROFBABEL_API UBabelAnimNotify_SoundCue : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel")
	EBabelSoundCue Cue = EBabelSoundCue::SwingLight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel")
	float Intensity = 1.f;
};
