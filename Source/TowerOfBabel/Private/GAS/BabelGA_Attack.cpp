#include "GAS/BabelGA_Attack.h"

#include "AbilitySystemComponent.h"
#include "Animation/BabelMontageTiming.h"
#include "Core/BabelFeel.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "Animation/AnimMontage.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"

UBabelGA_Attack::UBabelGA_Attack()
{
	// Pressing attack again inside the chain window restarts the ability with the next combo step.
	bRetriggerInstancedAbility = true;

	ActivationBlockedTags.AddTag(BabelTags::State_Attacking);
	ActivationBlockedTags.AddTag(BabelTags::State_Dodging);
}

bool UBabelGA_Attack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const ABabelCharacter* Character = ActorInfo ? Cast<ABabelCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	// Untrained weapons only get their basic attack.
	return !bHeavy || (Character && Character->CanHeavyAttack());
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

	bHitDone = false;
	bChainOpened = false;
	CurrentAttack = Character->ConsumeNextAttack(bHeavy);

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASC->AddLooseGameplayTag(BabelTags::State_Attacking);
	bHoldsAttackingTag = true;
	if (CurrentAttack.bHyperArmor)
	{
		ASC->AddLooseGameplayTag(BabelTags::State_HyperArmor);
		bHoldsHyperArmor = true;
	}

	// Leaving a block to attack drops the guard.
	Character->StopBlocking();
	Character->SpendStamina(Character->GetAttackStaminaCost(CurrentAttack));
	Character->FaceBestTarget();
	Character->BeginAttack(CurrentAttack);

	const float WindupMul = Character->GetWindupMultiplier();
	bMontageDriven = CurrentAttack.Montage && CurrentAttack.bMontageDrivesTiming;
	if (bMontageDriven)
	{
		// The code's tuned wind-up drives the real animation: stretch the montage so its hit frame lands on time.
		float Rate = 1.f / FMath::Max(0.1f, WindupMul);
		const float AuthoredHit = BabelMontageTiming::FindEventTime(CurrentAttack.Montage, BabelTags::Event_Attack_Hit, CurrentAttack.MontageSection);
		if (BabelFeel::FitMontages() && AuthoredHit > 0.f)
		{
			Rate = BabelMontageTiming::FitPlayRate(AuthoredHit, CurrentAttack.Windup * WindupMul);
		}
		StartMontageDrivenSwing(Rate);
	}
	else
	{
		if (CurrentAttack.Montage)
		{
			// Visual only: the timers below decide when the hit lands.
			Character->PlayAnimMontage(CurrentAttack.Montage, 1.f / FMath::Max(0.1f, WindupMul), CurrentAttack.MontageSection);
		}
		StartTimerDrivenSwing(FMath::Max(0.01f, CurrentAttack.Windup * WindupMul));
	}
}

void UBabelGA_Attack::StartTimerDrivenSwing(float Windup)
{
	UAbilityTask_WaitDelay* WaitWindup = UAbilityTask_WaitDelay::WaitDelay(this, Windup);
	WaitWindup->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnHitFrame);
	WaitWindup->ReadyForActivation();
}

void UBabelGA_Attack::StartMontageDrivenSwing(float PlayRate)
{
	UAbilityTask_PlayMontageAndWait* Play = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
		this, TEXT("AttackMontage"), CurrentAttack.Montage, PlayRate, CurrentAttack.MontageSection, /*bStopWhenAbilityEnds*/ true);
	Play->OnCompleted.AddDynamic(this, &UBabelGA_Attack::OnMontageEnded);
	Play->OnBlendOut.AddDynamic(this, &UBabelGA_Attack::OnMontageEnded);
	Play->OnInterrupted.AddDynamic(this, &UBabelGA_Attack::OnMontageEnded);
	Play->OnCancelled.AddDynamic(this, &UBabelGA_Attack::OnMontageEnded);
	Play->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* WaitHit = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BabelTags::Event_Attack_Hit, nullptr, /*OnlyTriggerOnce*/ true);
	WaitHit->EventReceived.AddDynamic(this, &UBabelGA_Attack::OnHitEvent);
	WaitHit->ReadyForActivation();

	UAbilityTask_WaitGameplayEvent* WaitChain = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, BabelTags::Event_Attack_ChainOpen, nullptr, true);
	WaitChain->EventReceived.AddDynamic(this, &UBabelGA_Attack::OnChainEvent);
	WaitChain->ReadyForActivation();

	// Safety net: a montage without a hit notify still lands its hit, a little after the authored windup.
	ABabelCharacter* Character = GetBabelCharacter();
	const float Fallback = (CurrentAttack.Windup * (Character ? Character->GetWindupMultiplier() : 1.f)) + 0.25f;
	UAbilityTask_WaitDelay* Safety = UAbilityTask_WaitDelay::WaitDelay(this, Fallback);
	Safety->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnHitFrame);
	Safety->ReadyForActivation();
}

void UBabelGA_Attack::OnHitEvent(FGameplayEventData Payload)
{
	OnHitFrame();
}

void UBabelGA_Attack::OnHitFrame()
{
	if (bHitDone)
	{
		return;
	}
	bHitDone = true;
	ReleaseHyperArmor();

	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	// Greybox lunge when there is no root motion montage to move us.
	if (!CurrentAttack.Montage && CurrentAttack.LungeDistance > 0.f)
	{
		// Magnetised: carries you to striking distance of the target you're swinging at, no further.
		Character->LaunchCharacter(Character->GetActorForwardVector() * Character->GetAttackLungeDistance(CurrentAttack) * 6.f, true, false);
	}

	Character->PerformAttackHit(CurrentAttack);

	if (!bMontageDriven)
	{
		const float BeforeChain = FMath::Max(0.01f, CurrentAttack.Recovery - CurrentAttack.ChainWindow * BabelFeel::CancelWindowScale());
		UAbilityTask_WaitDelay* WaitChain = UAbilityTask_WaitDelay::WaitDelay(this, BeforeChain);
		WaitChain->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnChainWindowOpen);
		WaitChain->ReadyForActivation();
	}
}

void UBabelGA_Attack::OnChainEvent(FGameplayEventData Payload)
{
	if (!bHitDone)
	{
		OnHitFrame();
	}
	bChainOpened = true;
	ReleaseAttackingTag();
}

void UBabelGA_Attack::OnChainWindowOpen()
{
	bChainOpened = true;
	ReleaseAttackingTag();

	UAbilityTask_WaitDelay* WaitEnd = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.01f, CurrentAttack.ChainWindow * BabelFeel::CancelWindowScale()));
	WaitEnd->OnFinish.AddDynamic(this, &UBabelGA_Attack::OnRecovered);
	WaitEnd->ReadyForActivation();
}

void UBabelGA_Attack::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBabelGA_Attack::OnMontageEnded()
{
	if (!bHitDone)
	{
		OnHitFrame();
	}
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

void UBabelGA_Attack::ReleaseHyperArmor()
{
	if (bHoldsHyperArmor)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(BabelTags::State_HyperArmor);
		}
		bHoldsHyperArmor = false;
	}
}

void UBabelGA_Attack::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ReleaseAttackingTag();
	ReleaseHyperArmor();

	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		Character->EndTelegraph();
		Character->NotifyAttackFinished(bWasCancelled);
		if (bWasCancelled && !bMontageDriven && CurrentAttack.Montage && !bChainOpened)
		{
			Character->StopAnimMontage(CurrentAttack.Montage);
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
