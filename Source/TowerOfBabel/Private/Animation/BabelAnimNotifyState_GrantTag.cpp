#include "Animation/BabelAnimNotifyState_GrantTag.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	UAbilitySystemComponent* FindASC(USkeletalMeshComponent* MeshComp)
	{
		return MeshComp ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(MeshComp->GetOwner()) : nullptr;
	}
}

void UBabelAnimNotifyState_GrantTag::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (UAbilitySystemComponent* ASC = FindASC(MeshComp); ASC && Tag.IsValid())
	{
		ASC->AddLooseGameplayTag(Tag);
	}
}

void UBabelAnimNotifyState_GrantTag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	if (UAbilitySystemComponent* ASC = FindASC(MeshComp); ASC && Tag.IsValid())
	{
		ASC->RemoveLooseGameplayTag(Tag);
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UBabelAnimNotifyState_GrantTag::GetNotifyName_Implementation() const
{
	return Tag.IsValid() ? Tag.ToString() : TEXT("Babel Tag Window");
}
