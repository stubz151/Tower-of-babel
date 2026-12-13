#include "GAS/BabelGA_Attack.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"

UBabelGA_Attack::UBabelGA_Attack()
{
	// Pressing attack again inside the chain window restarts the swing (combo into the next hit).
	bRetriggerInstancedAbility = true;

	ActivationBlockedTags.AddTag(BabelTags::State_Attacking);
	ActivationBlockedTags.AddTag(BabelTags::State_Dodging);
}

void UBabelGA_Attack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FBabelAttack& Attack = Character->GetAttack(bHeavy);

	GetAbilitySystemComponentFromActorInfo()->AddLooseGameplayTag(BabelTags::State_Attacking);
	bHoldsAttackingTag = true;

	Character->SpendStamina(Attack.StaminaCost);
	Character->FaceBestTarget();
	Character->BeginAttack(Attack);

	const float Windup = FMath::Max(0.01f, Attack.Windup * Character->GetWindupMultiplier());
	UAbilityTask_WaitDelay* WaitWindup = UAbilityTask_WaitDelay::WaitDelay(this, Windup);
	WaitWindup->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnHitFrame);
	WaitWindup->ReadyForActivation();
}

void UBabelGA_Attack::OnHitFrame()
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const FBabelAttack& Attack = Character->GetAttack(bHeavy);

	// Greybox lunge when there is no root motion montage to move us.
	if (!Attack.Montage && Attack.LungeDistance > 0.f)
	{
		Character->LaunchCharacter(Character->GetActorForwardVector() * Attack.LungeDistance * 6.f, true, false);
	}

	Character->PerformAttackHit(Attack);

	const float BeforeChain = FMath::Max(0.01f, Attack.Recovery - Attack.ChainWindow);
	UAbilityTask_WaitDelay* WaitChain = UAbilityTask_WaitDelay::WaitDelay(this, BeforeChain);
	WaitChain->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnChainWindowOpen);
	WaitChain->ReadyForActivation();
}

void UBabelGA_Attack::OnChainWindowOpen()
{
	ReleaseAttackingTag();

	ABabelCharacter* Character = GetBabelCharacter();
	const float Remaining = Character ? FMath::Max(0.01f, Character->GetAttack(bHeavy).ChainWindow) : 0.01f;
	UAbilityTask_WaitDelay* WaitEnd = UAbilityTask_WaitDelay::WaitDelay(this, Remaining);
	WaitEnd->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnRecovered);
	WaitEnd->ReadyForActivation();
}

void UBabelGA_Attack::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBabelGA_Attack::ReleaseAttackingTag()
{
	if (bHoldsAttackingTag)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(BabelTags::State_Attacking);
		}
		bHoldsAttackingTag = false;
	}
}

void UBabelGA_Attack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ReleaseAttackingTag();

	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		Character->EndTelegraph();
		const FBabelAttack& Attack = Character->GetAttack(bHeavy);
		if (bWasCancelled && Attack.Montage)
		{
			Character->StopAnimMontage(Attack.Montage);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
