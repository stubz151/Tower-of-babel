#include "Animation/BabelAnimInstance.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/CharacterMovementComponent.h"

void UBabelAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	Champion = Cast<ABabelCharacter>(TryGetPawnOwner());
	if (Champion)
	{
		LastYaw = Champion->GetActorRotation().Yaw;
	}
}

void UBabelAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!Champion)
	{
		Champion = Cast<ABabelCharacter>(TryGetPawnOwner());
		if (!Champion)
		{
			return;
		}
	}

	const UCharacterMovementComponent* Move = Champion->GetCharacterMovement();
	const FVector Velocity = Champion->GetVelocity();
	const FRotator Facing = Champion->GetActorRotation();

	Speed = Velocity.Size2D();
	SpeedNormalized = Move && Move->MaxWalkSpeed > 0.f ? FMath::Clamp(Speed / Move->MaxWalkSpeed, 0.f, 1.f) : 0.f;
	bIsMoving = Speed > 5.f;
	bIsAccelerating = Move && !Move->GetCurrentAcceleration().IsNearlyZero();
	bIsInAir = Move && Move->IsFalling();

	// Direction of travel relative to where we face, without pulling in AnimGraphRuntime.
	if (bIsMoving)
	{
		const FVector Local = Facing.UnrotateVector(Velocity.GetSafeNormal2D());
		Direction = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
	}
	else
	{
		Direction = 0.f;
	}

	if (DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		const float RawRate = FMath::FindDeltaAngleDegrees(LastYaw, Facing.Yaw) / DeltaSeconds;
		YawRate = FMath::FInterpTo(YawRate, RawRate, DeltaSeconds, 6.f);
		LastYaw = Facing.Yaw;
	}
	const float TargetLean = bIsMoving ? FMath::Clamp(YawRate / 360.f, -1.f, 1.f) * SpeedNormalized : 0.f;
	Lean = FMath::FInterpTo(Lean, TargetLean, DeltaSeconds, 8.f);

	bIsLockedOn = Champion->IsLockedOn();
	bIsAttacking = Champion->HasStateTag(BabelTags::State_Attacking);
	bIsDodging = Champion->HasStateTag(BabelTags::State_Dodging);
	bIsBlocking = Champion->HasStateTag(BabelTags::State_Blocking);
	bIsStaggered = Champion->HasStateTag(BabelTags::State_Staggered);
	bIsDead = Champion->IsDead();

	const float StaminaFrac = Champion->GetStamina() / FMath::Max(1.f, Champion->GetMaxStamina());
	Fatigue = FMath::FInterpTo(Fatigue, 1.f - FMath::Clamp(StaminaFrac * 2.f, 0.f, 1.f), DeltaSeconds, 3.f);

	WindupAlpha = Champion->GetWindupAlpha();

	WeaponFamily = Champion->GetWeaponFamily();
	bTwoHanded = WeaponFamily == EBabelWeaponFamily::Blunt || WeaponFamily == EBabelWeaponFamily::Polearms
		|| (WeaponFamily == EBabelWeaponFamily::Blades && Champion->GetLightCombo().Num() <= 3 && Champion->GetAttack(false).HitsPerSwing == 1);
	bIsChilled = Champion->GetStatusEffects().Has(EBabelStatus::Chill);
	bIsBurning = Champion->GetStatusEffects().Has(EBabelStatus::Burn);

	const FBabelWeaponArt* Move = Champion->GetActiveMove();
	bInSpecialMove = Move != nullptr;
	if (Move)
	{
		SpecialMoveKind = Move->Kind;
	}
	bLeaping = Move && Move->Kind == EBabelArtKind::Leap && Champion->GetCharacterMovement() && Champion->GetCharacterMovement()->IsFalling();
	bEmpowered = Champion->GetActiveBuffs().Num() > 0;
	bIsInRecovery = Champion->IsInRecovery();

	// Hit reacts: direction relative to facing, and a weight that decays with an ease-out.
	const float Now = Champion->GetWorld()->GetTimeSeconds();
	const float SinceHit = Now - Champion->GetLastHitTime();
	if (SinceHit >= 0.f && SinceHit < HitReactBlendOut)
	{
		const FVector From = -Champion->GetLastHitDirection();
		const FVector Local = Facing.UnrotateVector(From.GetSafeNormal2D());
		HitReactDirection = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
		const float T = SinceHit / HitReactBlendOut;
		HitReactAlpha = 1.f - T * T;
		bHitReactHeavy = Champion->GetLastHitStrength() > 1.5f;
	}
	else
	{
		HitReactAlpha = 0.f;
	}
	bPerfectDodge = Now - Champion->GetLastPerfectDodgeTime() < 0.5f;

	// Foot planting: play rate covers 0.8x-1.25x, stride warping covers the rest.
	if (bIsMoving && AuthoredRunSpeed > 0.f)
	{
		const float Ratio = Speed / AuthoredRunSpeed;
		LocomotionPlayRate = FMath::Clamp(Ratio, 0.8f, 1.25f);
		StrideScale = FMath::Clamp(Ratio / LocomotionPlayRate, 0.5f, 1.5f);
	}
	else
	{
		LocomotionPlayRate = 1.f;
		StrideScale = 1.f;
	}

	if (bIsLockedOn && bIsMoving)
	{
		bBackpedal = FMath::Abs(Direction) > 100.f;
		// Backpedalling flips the frame: warp relative to straight back.
		const float Warp = bBackpedal ? FMath::FindDeltaAngleDegrees(180.f, Direction) : Direction;
		OrientationWarpAngle = FMath::FInterpTo(OrientationWarpAngle, FMath::Clamp(Warp, -90.f, 90.f), DeltaSeconds, 10.f);
	}
	else
	{
		bBackpedal = false;
		OrientationWarpAngle = FMath::FInterpTo(OrientationWarpAngle, 0.f, DeltaSeconds, 10.f);
	}
}
