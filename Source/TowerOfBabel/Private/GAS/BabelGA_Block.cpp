#include "GAS/BabelGA_Block.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/CharacterMovementComponent.h"

UBabelGA_Block::UBabelGA_Block()
{
	ActivationBlockedTags.AddTag(BabelTags::State_Attacking);
	ActivationBlockedTags.AddTag(BabelTags::State_Dodging);
	ActivationBlockedTags.AddTag(BabelTags::State_Blocking);
}

void UBabelGA_Block::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASC->AddLooseGameplayTag(BabelTags::State_Blocking);
	ASC->AddLooseGameplayTag(BabelTags::State_Parrying);
	bHoldsBlocking = true;
	bHoldsParrying = true;

	Character->SpendStamina(RaiseCost);
	Character->FaceBestTarget();
	if (UAnimMontage* Montage = Character->GetBlockMontage())
	{
		Character->PlayAnimMontage(Montage);
	}

	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	SavedWalkSpeed = Move->MaxWalkSpeed;
	Move->MaxWalkSpeed = SavedWalkSpeed * GuardMoveSpeedScale;

	UAbilityTask_WaitDelay* WaitParry = UAbilityTask_WaitDelay::WaitDelay(this, ParryWindow);
	WaitParry->OnFinish.AddDynamic(this, &UBabelGA_Block::OnParryWindowClosed);
	WaitParry->ReadyForActivation();
}

void UBabelGA_Block::OnParryWindowClosed()
{
	RemoveTagIfHeld(BabelTags::State_Parrying, bHoldsParrying);
}

void UBabelGA_Block::RemoveTagIfHeld(const FGameplayTag& Tag, bool& bHeld)
{
	if (bHeld)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(Tag);
		}
		bHeld = false;
	}
}

void UBabelGA_Block::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	RemoveTagIfHeld(BabelTags::State_Parrying, bHoldsParrying);
	RemoveTagIfHeld(BabelTags::State_Blocking, bHoldsBlocking);

	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		if (SavedWalkSpeed > 0.f)
		{
			Character->GetCharacterMovement()->MaxWalkSpeed = SavedWalkSpeed;
			SavedWalkSpeed = 0.f;
		}
		if (UAnimMontage* Montage = Character->GetBlockMontage())
		{
			Character->StopAnimMontage(Montage);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
