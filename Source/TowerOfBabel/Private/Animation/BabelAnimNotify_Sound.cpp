#include "Animation/BabelAnimNotify_Sound.h"

#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelCharacter.h"
#include "Components/SkeletalMeshComponent.h"

void UBabelAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (ABabelCharacter* Character = MeshComp ? Cast<ABabelCharacter>(MeshComp->GetOwner()) : nullptr)
	{
		Character->PlayFootstep();
	}
}

void UBabelAnimNotify_SoundCue::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);
	if (MeshComp && MeshComp->GetOwner())
	{
		UBabelAudioSubsystem::Play(MeshComp, Cue, MeshComp->GetComponentLocation(), Intensity);
	}
}

FString UBabelAnimNotify_SoundCue::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("Babel Sound: %s"), *BabelAudio::CueName(Cue));
}
