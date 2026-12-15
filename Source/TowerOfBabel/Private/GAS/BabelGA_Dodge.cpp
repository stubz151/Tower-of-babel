#include "GAS/BabelGA_Dodge.h"

#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/RootMotionSource.h"
#include "Animation/AnimMontage.h"
#include "Movement/BabelMovementComponent.h"
#include "Movement/BabelMoveFeel.h"

UBabelGA_Dodge::UBabelGA_Dodge()
{
	ActivationBlockedTags.AddTag(BabelTags::State_Attacking);
	ActivationBlockedTags.AddTag(BabelTags::State_Dodging);

	// Dodging out of a block is allowed (TryDodge drops the guard first).
}

void UBabelGA_Dodge::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	ABabelCharacter* Character = GetBabelCharacter();
	if (!Character || Character->IsRecoveringFromLanding() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	ASC->AddLooseGameplayTag(BabelTags::State_Dodging);
	ASC->AddLooseGameplayTag(BabelTags::State_Invulnerable);
	bHoldsDodging = true;
	bHoldsInvulnerable = true;

	const FBabelDodgeShape Shape = Character->GetPendingDodgeShape();
	Character->SpendStamina(StaminaCost * Shape.StaminaScale);

	const FVector Direction = Character->ConsumeDodgeDirection();
	if (!Character->IsLockedOn())
	{
		// Free rolls turn the body; locked-on dodges keep eyes on the target.
		Character->SetActorRotation(Direction.Rotation());
	}

	const float ThisDuration = FMath::Max(0.1f, Duration * Shape.DurationScale);
	const float ThisDistance = Distance * Shape.DistanceScale;
	const float ThisIFrames = FMath::Min(ThisDuration, InvulnerableTime * Shape.InvulnerableScale);
	CurrentRecovery = Recovery * Shape.RecoveryScale;

	if (UAnimMontage* Montage = Character->GetDodgeMontageFor(Shape.Kind))
	{
		// Stretch the clip to the dodge's real length so feet land when the body does.
		const float Length = Montage->GetPlayLength();
		const float Rate = Length > 0.f ? FMath::Clamp(Length / (ThisDuration + CurrentRecovery), 0.6f, 1.8f) : 1.f;
		Character->PlayAnimMontage(Montage, Rate);
	}

	// Momentum carry: dash where you're steering and the run picks up at full speed out of it; dash against
	// your input (or with the stick let go) and you plant at the end, ready to swing.
	const FVector Steer = Character->GetLastMovementInputVector().GetSafeNormal2D();
	const float SteerDot = Steer.IsNearlyZero() ? 0.f : FVector::DotProduct(Steer, Direction.GetSafeNormal2D());
	const float WalkSpeed = Character->GetCharacterMovement() ? Character->GetCharacterMovement()->MaxWalkSpeed : 600.f;
	const float ExitSpeed = BabelMoveFeel::DashExitSpeed(SteerDot, WalkSpeed, Shape.Kind == EBabelDodgeKind::Backstep);

	UAbilityTask_ApplyRootMotionConstantForce* Move = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Dodge"), Direction, ThisDistance / ThisDuration, ThisDuration,
		/*bIsAdditive*/ false, /*StrengthOverTime*/ GetDashCurve(),
		ERootMotionFinishVelocityMode::SetVelocity, Direction.GetSafeNormal2D() * ExitSpeed, /*ClampVelocityOnFinish*/ 0.f,
		/*bEnableGravity*/ true);
	Move->OnFinish.AddDynamic(this, &UBabelGA_Dodge::OnMoveFinished);
	Move->ReadyForActivation();

	UAbilityTask_WaitDelay* WaitIFrames = UAbilityTask_WaitDelay::WaitDelay(this, ThisIFrames);
	WaitIFrames->OnFinish.AddDynamic(this, &UBabelGA_Dodge::OnInvulnerabilityEnd);
	WaitIFrames->ReadyForActivation();
}

UCurveFloat* UBabelGA_Dodge::GetDashCurve()
{
	if (!DashCurve)
	{
		DashCurve = NewObject<UCurveFloat>(this, TEXT("DashProfile"));
		for (int32 i = 0; i < BabelMoveFeel::DashCurveKeys; ++i)
		{
			const float Alpha = static_cast<float>(i) / (BabelMoveFeel::DashCurveKeys - 1);
			const FKeyHandle Key = DashCurve->FloatCurve.AddKey(Alpha, BabelMoveFeel::DashProfile(Alpha));
			DashCurve->FloatCurve.SetKeyInterpMode(Key, RCIM_Cubic);
		}
	}
	return DashCurve;
}

void UBabelGA_Dodge::OnInvulnerabilityEnd()
{
	ReleaseInvulnerable();
}

void UBabelGA_Dodge::OnMoveFinished()
{
	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		// The travel is over: the recovery from here can be cut into a dash strike, a chained dash or a skill.
		Character->NotifyDodgeTravelEnded();
	}
	UAbilityTask_WaitDelay* WaitRecovery = UAbilityTask_WaitDelay::WaitDelay(this, FMath::Max(0.01f, CurrentRecovery));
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
	if (ABabelCharacter* Character = GetBabelCharacter())
	{
		Character->NotifyDodgeEnded();
	}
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
