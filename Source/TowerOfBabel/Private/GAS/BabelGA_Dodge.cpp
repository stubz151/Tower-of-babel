#include "GAS/BabelGA_Dodge.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/RootMotionSource.h"

UBabelGA_Dodge::UBabelGA_Dodge()
{
	ActivationBlockedTags.AddTag(BabelTags::State_Attacking);
	ActivationBlockedTags.AddTag(BabelTags::State_Dodging);
}

void UBabelGA_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASC->AddLooseGameplayTag(BabelTags::State_Dodging);
	ASC->AddLooseGameplayTag(BabelTags::State_Invulnerable);
	bHoldsDodging = true;
	bHoldsInvulnerable = true;

	Character->SpendStamina(StaminaCost);

	const FVector Direction = Character->PendingDodgeDirection.IsNearlyZero()
		? -Character->GetActorForwardVector()
		: Character->PendingDodgeDirection;
	Character->SetActorRotation(Direction.Rotation());

	if (UAnimMontage* Montage = Character->GetDodgeMontage())
	{
		Character->PlayAnimMontage(Montage);
	}

	UAbilityTask_ApplyRootMotionConstantForce* Move = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Dodge"), Direction, Distance / Duration, Duration,
		/*bIsAdditive*/ false, /*StrengthOverTime*/ nullptr,
		ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, /*ClampVelocityOnFinish*/ 150.f,
		/*bEnableGravity*/ true);
	Move->OnFinish.AddDynamic(this, &UBabelGA_Dodge::OnMoveFinished);
	Move->ReadyForActivation();

	UAbilityTask_WaitDelay* WaitIFrames = UAbilityTask_WaitDelay::WaitDelay(this, InvulnerableTime);
	WaitIFrames->OnFinish.AddDynamic(this, &UBabelGA_Dodge::OnInvulnerabilityEnd);
	WaitIFrames->ReadyForActivation();
}

void UBabelGA_Dodge::OnInvulnerabilityEnd()
{
	ReleaseInvulnerable();
}

void UBabelGA_Dodge::OnMoveFinished()
{
	UAbilityTask_WaitDelay* WaitRecovery = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.01f, Recovery));
	WaitRecovery->OnFinish.AddDynamic(this, &UBabelGA_Dodge::OnRecovered);
	WaitRecovery->ReadyForActivation();
}

void UBabelGA_Dodge::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UBabelGA_Dodge::ReleaseInvulnerable()
{
	if (bHoldsInvulnerable)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(BabelTags::State_Invulnerable);
		}
		bHoldsInvulnerable = false;
	}
}

void UBabelGA_Dodge::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ReleaseInvulnerable();
	if (bHoldsDodging)
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
		{
			ASC->RemoveLooseGameplayTag(BabelTags::State_Dodging);
		}
		bHoldsDodging = false;
	}
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
