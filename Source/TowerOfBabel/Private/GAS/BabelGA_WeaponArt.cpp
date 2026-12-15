#include "GAS/BabelGA_WeaponArt.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "Magic/BabelSpellFeel.h"
#include "GameFramework/RootMotionSource.h"

UBabelGA_WeaponArt::UBabelGA_WeaponArt()
{
	ActivationBlockedTags.AddTag(BabelTags::State_Attacking);
	ActivationBlockedTags.AddTag(BabelTags::State_Dodging);
	MinStaminaToActivate = 10.f;
}

bool UBabelGA_WeaponArt::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const ABabelCharacter* Character = ActorInfo ? Cast<ABabelCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Character && Character->IsPendingMoveReady();
}

void UBabelGA_WeaponArt::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASC->AddLooseGameplayTag(BabelTags::State_Attacking);
	bHoldsAttacking = true;

	// Spends stamina, starts the cooldown (the art's or the skill slot's), faces the target, plays the montage.
	bDrawChecked = false;
	Art = Character->BeginSpecialMove(MoveSlot);
	if (Art.bHyperArmor)
	{
		ASC->AddLooseGameplayTag(BabelTags::State_HyperArmor);
		bHoldsHyperArmor = true;
	}

	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.01f, Art.Windup * Character->GetWindupMultiplier()));
	Wait->OnFinish.AddDynamic(this, &UBabelGA_WeaponArt::OnWindupDone);
	Wait->ReadyForActivation();
}

void UBabelGA_WeaponArt::OnWindupDone()
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	// A word whose key is still held is drawn out: it waits at the top of the wind-up and grows.
	if (!bDrawChecked)
	{
		bDrawChecked = true;
		if (Character->WantsToDrawMove())
		{
			Character->BeginDraw();
			ScheduleDrawTick();
			return;
		}
	}
	ReleaseMove();
}

void UBabelGA_WeaponArt::ScheduleDrawTick()
{
	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, BabelSpellFeel::DrawPoll);
	Wait->OnFinish.AddDynamic(this, &UBabelGA_WeaponArt::OnDrawTick);
	Wait->ReadyForActivation();
}

void UBabelGA_WeaponArt::OnDrawTick()
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}
	if (Character->TickDraw())
	{
		ScheduleDrawTick();
		return;
	}
	Character->FinishDraw(Art);
	ReleaseMove();
}

void UBabelGA_WeaponArt::ReleaseMove()
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	ReleaseTag(BabelTags::State_HyperArmor, bHoldsHyperArmor);
	Character->ReleaseSpecialMove(Art, MoveSlot);

	// Leaps: untouchable in the air, land, then recover.
	const float TravelTime = ABabelCharacter::GetMoveTravelTime(Art);
	if (TravelTime > 0.f)
	{
		GetAbilitySystemComponentFromActorInfo()->AddLooseGameplayTag(BabelTags::State_Invulnerable);
		bHoldsInvulnerable = true;
		UAbilityTask_WaitDelay* Air = UAbilityTask_WaitDelay::WaitDelay(this, TravelTime);
		Air->OnFinish.AddDynamic(this, &UBabelGA_WeaponArt::OnTravelDone);
		Air->ReadyForActivation();
		return;
	}

	if (Art.Kind == EBabelArtKind::Dash && Art.TravelDistance > 0.f)
	{
		// Untouchable for the whole dash: that's the point of it.
		GetAbilitySystemComponentFromActorInfo()->AddLooseGameplayTag(BabelTags::State_Invulnerable);
		bHoldsInvulnerable = true;

		UAbilityTask_ApplyRootMotionConstantForce* Move = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
			this, TEXT("WeaponArtDash"), Character->GetActorForwardVector(), Art.TravelDistance / DashDuration, DashDuration,
			/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr,
			ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, /*ClampVelocityOnFinish*/ 100.f,
			/*bEnableGravity*/ true);
		Move->OnFinish.AddDynamic(this, &UBabelGA_WeaponArt::OnTravelDone);
		Move->ReadyForActivation();
		return;
	}
	StartRecovery();
}

void UBabelGA_WeaponArt::OnTravelDone()
{
	ReleaseTag(BabelTags::State_Invulnerable, bHoldsInvulnerable);
	StartRecovery();
}

void UBabelGA_WeaponArt::StartRecovery()
{
	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		Character->NotifySpecialMoveRecovering();
	}
	UAbilityTask_WaitDelay* Wait = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.01f, Art.Recovery));
	Wait->OnFinish.AddDynamic(this, &UBabelGA_WeaponArt::OnRecovered);
	Wait->ReadyForActivation();
}

void UBabelGA_WeaponArt::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBabelGA_WeaponArt::ReleaseTag(FGameplayTag Tag, bool& bHeld)
{
	if (!bHeld)
	{
		return;
	}
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
	{
		ASC->RemoveLooseGameplayTag(Tag);
	}
	bHeld = false;
}

void UBabelGA_WeaponArt::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ReleaseTag(BabelTags::State_Invulnerable, bHoldsInvulnerable);
	ReleaseTag(BabelTags::State_HyperArmor, bHoldsHyperArmor);
	ReleaseTag(BabelTags::State_Attacking, bHoldsAttacking);
	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		Character->NotifySpecialMoveEnded();
		Character->NotifyAttackFinished(bWasCancelled);
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
