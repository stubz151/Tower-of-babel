#include "Animation/BabelAnimInstance.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

namespace BabelLocomotion
{
	float PelvisOffsetFor(float LeftGroundOffset, float RightGroundOffset, float MaxDrop)
	{
		// Only ever drop: raising the pelvis would lift both feet off flat ground.
		return FMath::Clamp(FMath::Min3(LeftGroundOffset, RightGroundOffset, 0.f), -MaxDrop, 0.f);
	}

	FRotator FootRotationFromNormal(const FVector& Normal, const FRotator& Facing, float MaxAngle)
	{
		if (Normal.IsNearlyZero())
		{
			return FRotator::ZeroRotator;
		}
		const FVector Local = Facing.UnrotateVector(Normal.GetSafeNormal());
		// Slope rising ahead tilts the toes up (negative pitch on the local X), sideways slope rolls the ankle.
		const float Pitch = -FMath::RadiansToDegrees(FMath::Atan2(Local.X, Local.Z));
		const float Roll = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.Z));
		return FRotator(FMath::Clamp(Pitch, -MaxAngle, MaxAngle), 0.f, FMath::Clamp(Roll, -MaxAngle, MaxAngle));
	}

	float StepRootYawOffset(float Offset, float CapsuleYawDelta, bool bStanding, float Threshold, float TurnRate,
		float DeltaSeconds, bool& bInOutTurning)
	{
		if (!bStanding)
		{
			// Moving: locomotion owns facing. Bleed any leftover offset away quickly.
			bInOutTurning = false;
			return FMath::FInterpTo(Offset, 0.f, DeltaSeconds, 12.f);
		}
		Offset = FRotator::NormalizeAxis(Offset - CapsuleYawDelta);
		if (!bInOutTurning && FMath::Abs(Offset) > Threshold)
		{
			bInOutTurning = true;
		}
		if (bInOutTurning)
		{
			const float Step = TurnRate * DeltaSeconds;
			Offset = FMath::Abs(Offset) <= Step ? 0.f : Offset - FMath::Sign(Offset) * Step;
			if (FMath::IsNearlyZero(Offset, 1.f))
			{
				Offset = 0.f;
				bInOutTurning = false;
			}
		}
		return Offset;
	}
}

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

	const float CapsuleYawDelta = FMath::FindDeltaAngleDegrees(LastYaw, Facing.Yaw);
	if (DeltaSeconds > KINDA_SMALL_NUMBER)
	{
		const float RawRate = CapsuleYawDelta / DeltaSeconds;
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

	const FBabelWeaponArt* ActiveMove = Champion->GetActiveMove();
	bInSpecialMove = ActiveMove != nullptr;
	if (ActiveMove)
	{
		SpecialMoveKind = ActiveMove->Kind;
	}
	bLeaping = ActiveMove && ActiveMove->Kind == EBabelArtKind::Leap && Champion->GetCharacterMovement() && Champion->GetCharacterMovement()->IsFalling();
	bEmpowered = Champion->GetActiveBuffs().Num() > 0;
	CastPose = Champion->GetCastPose(CastPhase);
	CastStyle = Champion->GetActiveCastStyle();
	DashChain = Champion->GetDashChainIndex();
	DashCharges = Champion->GetDashCharges().Charges;
	bDashStrike = Champion->IsDashStriking();
	bHasBorrowed = Champion->HasBorrowed();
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

	if (bIsDodging)
	{
		DodgeKind = Champion->GetPendingDodgeShape().Kind;
	}

	UpdateGait(DeltaSeconds, Facing);
	UpdateTurnInPlace(DeltaSeconds, CapsuleYawDelta);
	UpdateFootIK(DeltaSeconds);
}

void UBabelAnimInstance::UpdateGait(float DeltaSeconds, const FRotator& Facing)
{
	const UBabelMovementComponent* BabelMove = Champion->GetBabelMovement();
	if (!BabelMove)
	{
		Gait = bIsMoving ? EBabelGait::Moving : EBabelGait::Idle;
		bStarting = bStopping = bPivoting = bSprinting = false;
		return;
	}
	Gait = BabelMove->GetGait();
	GaitTime = BabelMove->GetGaitTime();
	bStarting = Gait == EBabelGait::Starting;
	bStopping = Gait == EBabelGait::Stopping;
	bPivoting = Gait == EBabelGait::Pivoting;
	bSprinting = BabelMove->IsSprinting();
	DistanceToStop = BabelMove->GetPredictedStopDistance();
	PivotAngle = FMath::FindDeltaAngleDegrees(Facing.Yaw, BabelMove->GetPivotYaw());

	if (Gait == EBabelGait::Starting && LastGait != EBabelGait::Starting)
	{
		const FVector Accel = BabelMove->GetCurrentAcceleration();
		if (!Accel.IsNearlyZero())
		{
			const FVector Local = Facing.UnrotateVector(Accel.GetSafeNormal2D());
			StartAngle = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
		}
	}
	LastGait = Gait;

	// Lean into a start or a sprint, settle back when cruising, rock back on a stop.
	float TargetLean = 0.f;
	if (bSprinting)
	{
		TargetLean = 0.6f;
	}
	else if (bStarting)
	{
		TargetLean = 0.45f;
	}
	else if (bStopping || bPivoting)
	{
		TargetLean = -0.35f;
	}
	AccelLean = FMath::FInterpTo(AccelLean, TargetLean, DeltaSeconds, 7.f);
}

void UBabelAnimInstance::UpdateTurnInPlace(float DeltaSeconds, float CapsuleYawDelta)
{
	// Only on the ground, standing, and not busy: attacks and dodges own their own facing.
	const bool bStanding = !bIsMoving && !bIsInAir && !bIsAttacking && !bIsDodging && !bInSpecialMove && !bIsStaggered && !bIsDead;
	RootYawOffset = BabelLocomotion::StepRootYawOffset(RootYawOffset, CapsuleYawDelta, bStanding,
		TurnInPlaceThreshold, TurnInPlaceRate, DeltaSeconds, bTurningInPlace);
}

bool UBabelAnimInstance::TraceFoot(FName Bone, float& OutOffset, FVector& OutNormal) const
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const UCapsuleComponent* Capsule = Champion ? Champion->GetCapsuleComponent() : nullptr;
	UWorld* World = GetWorld();
	if (!Mesh || !Capsule || !World || Mesh->GetBoneIndex(Bone) == INDEX_NONE)
	{
		return false;
	}
	const FVector FootWorld = Mesh->GetSocketLocation(Bone);
	const float FloorZ = Capsule->GetComponentLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	const FVector Start(FootWorld.X, FootWorld.Y, FloorZ + FootTraceReach);
	const FVector End(FootWorld.X, FootWorld.Y, FloorZ - FootTraceReach);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(BabelFootIK), false, Champion);
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		return false;
	}
	OutOffset = Hit.ImpactPoint.Z - FloorZ;
	OutNormal = Hit.ImpactNormal;
	return true;
}

void UBabelAnimInstance::UpdateFootIK(float DeltaSeconds)
{
	// Planted feet matter most standing or walking slowly; a run's own cycle handles itself.
	const bool bAllowed = bEnableFootIK && !bIsInAir && !bIsDodging && !bIsDead;
	const float TargetAlpha = bAllowed ? FMath::GetMappedRangeValueClamped(FVector2D(0.3f, 0.8f), FVector2D(1.f, 0.f), SpeedNormalized) : 0.f;
	FootIKAlpha = FMath::FInterpTo(FootIKAlpha, TargetAlpha, DeltaSeconds, 10.f);

	float OffsetL = 0.f;
	float OffsetR = 0.f;
	FVector NormalL = FVector::UpVector;
	FVector NormalR = FVector::UpVector;
	if (FootIKAlpha > 0.01f)
	{
		if (!TraceFoot(LeftFootBone, OffsetL, NormalL))
		{
			OffsetL = 0.f;
			NormalL = FVector::UpVector;
		}
		if (!TraceFoot(RightFootBone, OffsetR, NormalR))
		{
			OffsetR = 0.f;
			NormalR = FVector::UpVector;
		}
	}

	const float TargetPelvis = BabelLocomotion::PelvisOffsetFor(OffsetL, OffsetR, MaxPelvisDrop) * FootIKAlpha;
	// Pelvis moves a little slower than feet so steps read as weight shifting, not popping.
	PelvisOffset = FMath::FInterpTo(PelvisOffset, TargetPelvis, DeltaSeconds, 9.f);

	const FRotator Facing = Champion->GetActorRotation();
	const float TargetL = (OffsetL - TargetPelvis / FMath::Max(FootIKAlpha, 0.01f)) * FootIKAlpha;
	const float TargetR = (OffsetR - TargetPelvis / FMath::Max(FootIKAlpha, 0.01f)) * FootIKAlpha;
	FootOffsetL = FMath::FInterpTo(FootOffsetL, TargetL, DeltaSeconds, 15.f);
	FootOffsetR = FMath::FInterpTo(FootOffsetR, TargetR, DeltaSeconds, 15.f);
	FootRotationL = FMath::RInterpTo(FootRotationL, BabelLocomotion::FootRotationFromNormal(NormalL, Facing, MaxFootAngle) * FootIKAlpha, DeltaSeconds, 15.f);
	FootRotationR = FMath::RInterpTo(FootRotationR, BabelLocomotion::FootRotationFromNormal(NormalR, Facing, MaxFootAngle) * FootIKAlpha, DeltaSeconds, 15.f);
}
