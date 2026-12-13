#include "GAS/BabelGameplayAbility.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"

UBabelGameplayAbility::UBabelGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	ActivationBlockedTags.AddTag(BabelTags::State_Dead);
	ActivationBlockedTags.AddTag(BabelTags::State_Staggered);
}

ABabelCharacter* UBabelGameplayAbility::GetBabelCharacter() const
{
	return Cast<ABabelCharacter>(GetAvatarActorFromActorInfo());
}

bool UBabelGameplayAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const ABabelCharacter* Character = ActorInfo ? Cast<ABabelCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character && !Character->IsDead() && Character->GetStamina() >= MinStaminaToActivate;
}
