#include "Movement/BabelMovementComponent.h"
#include "Engine/World.h"

#include "Characters/BabelCharacter.h"
#include "Animation/BabelProceduralAnimComponent.h"
#include "Audio/BabelAudioSubsystem.h"
#include "Movement/BabelMoveFeel.h"

namespace BabelMovement
{
	float AccelerationAt(float SpeedFrac, float StartAccel, float TopAccel)
	{
		// Ease-out: most of the drop happens near the top, so the first steps stay punchy.
		const float T = FMath::Clamp(SpeedFrac, 0.f, 1.f);
		return FMath::Lerp(StartAccel, TopAccel, T * T);
	}

	float TurnRateAt(float SpeedFrac, float SlowTurnRate, float FastTurnRate)
	{
		return FMath::Lerp(SlowTurnRate, FastTurnRate, FMath::SmoothStep(0.f, 1.f, FMath::Clamp(SpeedFrac, 0.f, 1.f)));
	}

	bool IsPivot(const FVector& Velocity, const FVector& InputDir, float MaxSpeed, float ThresholdDeg, float MinSpeedFrac)
	{
		const FVector V = Velocity * FVector(1.f, 1.f, 0.f);
		const FVector I = InputDir * FVector(1.f, 1.f, 0.f);
		if (MaxSpeed <= 0.f || V.Size() < MaxSpeed * MinSpeedFrac || I.IsNearlyZero())
		{
			return false;
		}
		const float Cos = FVector::DotProduct(V.GetSafeNormal(), I.GetSafeNormal());
		return Cos < FMath::Cos(FMath::DegreesToRadians(ThresholdDeg));
	}

	float StrafeSpeedScale(float LocalDirectionDeg, float SideScale, float BackScale)
	{
		const float A = FMath::Abs(FRotator::NormalizeAxis(LocalDirectionDeg));
		if (A <= 90.f)
		{
			return FMath::Lerp(1.f, SideScale, A / 90.f);
		}
		return FMath::Lerp(SideScale, BackScale, (A - 90.f) / 90.f);
	}

	float StopDistance(float Speed, float Deceleration)
	{
		return Deceleration > 0.f ? Speed * Speed / (2.f * Deceleration) : 0.f;
	}

	EBabelDodgeKind ClassifyDodge(float LocalDirectionDeg)
	{
		const float A = FRotator::NormalizeAxis(LocalDirectionDeg);
		if (FMath::Abs(A) <= 50.f)
		{
			return EBabelDodgeKind::Roll;
		}
		if (FMath::Abs(A) >= 130.f)
		{
			return EBabelDodgeKind::Backstep;
		}
		return A > 0.f ? EBabelDodgeKind::SidestepRight : EBabelDodgeKind::SidestepLeft;
	}

	FVector2D ShapeStick(const FVector2D& Raw, float DeadZone)
	{
		const float Mag = Raw.Size();
		if (Mag <= DeadZone || Mag < KINDA_SMALL_NUMBER)
		{
			return FVector2D::ZeroVector;
		}
		const float T = FMath::Clamp((Mag - DeadZone) / FMath::Max(0.01f, 1.f - DeadZone), 0.f, 1.f);
		// Blend of linear and squared: fine control low, full speed reachable.
		const float Curved = 0.4f * T + 0.6f * T * T;
		return Raw / Mag * Curved;
	}

	float AimScore(const FVector& ToTarget, const FVector& InputDir, float MaxDistance, float ConeDegrees)
	{
		const FVector Flat(ToTarget.X, ToTarget.Y, 0.f);
		const float Dist = Flat.Size();
		if (Dist > MaxDistance)
		{
			return -1.f;
		}
		const FVector In(InputDir.X, InputDir.Y, 0.f);
		if (In.IsNearlyZero() || Dist < 1.f)
		{
			return Dist;
		}
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Flat / Dist, In.GetSafeNormal()), -1.f, 1.f)));
		if (Angle > ConeDegrees)
		{
			return -1.f;
		}
		// Angle matters as much as distance: the enemy you're pushing toward beats the nearest one.
		return Dist * (1.f + 1.5f * Angle / FMath::Max(1.f, ConeDegrees));
	}

	float MagnetLunge(float DistanceToTarget, float AttackRange, float BaseLunge, bool bHasTarget)
	{
		if (!bHasTarget)
		{
			return BaseLunge;
		}
		const float Ideal = AttackRange * 0.65f;
		return FMath::Clamp(DistanceToTarget - Ideal, 0.f, BaseLunge * 2.5f);
	}

	FBabelDodgeShape DodgeShape(EBabelDodgeKind Kind)
	{
		FBabelDodgeShape Shape;
		Shape.Kind = Kind;
		switch (Kind)
		{
		case EBabelDodgeKind::SidestepLeft:
		case EBabelDodgeKind::SidestepRight:
			// A quick lateral shuffle: keeps you in range to punish.
			Shape.DistanceScale = 0.75f;
			Shape.DurationScale = 0.8f;
			Shape.InvulnerableScale = 0.85f;
			Shape.RecoveryScale = 0.7f;
			Shape.StaminaScale = 0.85f;
			break;
		case EBabelDodgeKind::Backstep:
			// A hop back. Cheap and fast, but the i-frames are thin: it spaces, it doesn't pass through.
			Shape.DistanceScale = 0.55f;
			Shape.DurationScale = 0.65f;
			Shape.InvulnerableScale = 0.55f;
			Shape.RecoveryScale = 0.5f;
			Shape.StaminaScale = 0.7f;
			break;
		default:
			break;
		}
		return Shape;
	}
}

UBabelMovementComponent::UBabelMovementComponent()
{
	bOrientRotationToMovement = true;
	RotationRate = FRotator(0.f, 600.f, 0.f);
	MaxWalkSpeed = 420.f;
	MaxAcceleration = 1400.f;
	BrakingDecelerationWalking = 1700.f;
	GroundFriction = 8.f;
	bUseSeparateBrakingFriction = true;
	BrakingFriction = 4.f;
	// Slopes and steps: step up kerbs, don't skate down ramps.
	MaxStepHeight = 40.f;
	SetWalkableFloorAngle(46.f);
	bMaintainHorizontalGroundVelocity = true;
}

bool UBabelMovementComponent::IsLockedOn() const
{
	const ABabelCharacter* Owner = Cast<ABabelCharacter>(CharacterOwner);
	return Owner && Owner->IsLockedOn();
}

float UBabelMovementComponent::LocalTravelAngle() const
{
	if (!CharacterOwner)
	{
		return 0.f;
	}
	const FVector Dir = GetCurrentAcceleration().IsNearlyZero() ? Velocity : GetCurrentAcceleration();
	if (Dir.IsNearlyZero())
	{
		return 0.f;
	}
	const FVector Local = CharacterOwner->GetActorRotation().UnrotateVector(Dir.GetSafeNormal2D());
	return FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
}

float UBabelMovementComponent::GetSpeedFraction() const
{
	return MaxWalkSpeed > 0.f ? Velocity.Size2D() / MaxWalkSpeed : 0.f;
}

float UBabelMovementComponent::GetMaxSpeed() const
{
	float Speed = Super::GetMaxSpeed();
	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking)
	{
		return Speed;
	}
	Speed *= ExternalSpeedScale;
	if (bSprinting)
	{
		Speed *= SprintSpeedScale;
	}
	else if (IsLockedOn())
	{
		Speed *= BabelMovement::StrafeSpeedScale(LocalTravelAngle(), StrafeSideScale, StrafeBackScale);
	}
	return Speed;
}

float UBabelMovementComponent::GetMaxAcceleration() const
{
	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking)
	{
		return Super::GetMaxAcceleration();
	}
	return BabelMovement::AccelerationAt(FMath::Min(1.f, GetSpeedFraction()), StartAcceleration, TopAcceleration);
}

float UBabelMovementComponent::GetMaxBrakingDeceleration() const
{
	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking)
	{
		return Super::GetMaxBrakingDeceleration();
	}
	return Gait == EBabelGait::Pivoting ? PivotBraking : StopDeceleration;
}

FRotator UBabelMovementComponent::GetDeltaRotation(float DeltaTime) const
{
	// Pivots whip round; otherwise the faster you go, the wider you turn.
	const float Rate = Gait == EBabelGait::Pivoting ? SlowTurnRate * 1.5f
		: BabelMovement::TurnRateAt(FMath::Min(1.f, GetSpeedFraction()), SlowTurnRate, FastTurnRate);
	return FRotator(0.f, Rate * DeltaTime, 0.f);
}

void UBabelMovementComponent::SetSprinting(bool bWants)
{
	// Needs a direction to run in: holding the button while standing doesn't burn stamina.
	bSprinting = bWants && !IsLockedOn() && IsMovingOnGround() && !GetCurrentAcceleration().IsNearlyZero();
}

void UBabelMovementComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdateGait(DeltaTime);
	UpdateFeel(DeltaTime);

	// No input or no stamina: the sprint ends by itself.
	if (bSprinting && (GetCurrentAcceleration().IsNearlyZero() || !IsMovingOnGround()))
	{
		bSprinting = false;
	}
}

void UBabelMovementComponent::UpdateFeel(float DeltaTime)
{
	if (DeltaTime <= 0.f)
	{
		return;
	}
	const float Speed = Velocity.Size2D();
	float RawRate = 0.f;
	if (Speed > 60.f)
	{
		const float Yaw = Velocity.Rotation().Yaw;
		RawRate = FMath::FindDeltaAngleDegrees(LastTravelYaw, Yaw) / DeltaTime;
		LastTravelYaw = Yaw;
	}
	// Smooth hard: a single-frame snap (a pivot, a dash) must not throw the body sideways.
	SmoothedYawRate = FMath::FInterpTo(SmoothedYawRate, FMath::Clamp(RawRate, -720.f, 720.f), DeltaTime, 8.f);
	const bool bBanks = IsMovingOnGround() && Gait != EBabelGait::Pivoting && Gait != EBabelGait::Stopping;
	const float TargetBank = bBanks ? BabelMoveFeel::BankDegrees(SmoothedYawRate, GetSpeedFraction(), MaxBankDegrees) : 0.f;
	BankAngle = FMath::FInterpTo(BankAngle, TargetBank, DeltaTime, 10.f);

	if (ABabelCharacter* Babel = Cast<ABabelCharacter>(GetCharacterOwner()))
	{
		if (UBabelProceduralAnimComponent* Anim = Babel->GetProceduralAnim())
		{
			Anim->SetBank(BankAngle);
		}
	}
}

void UBabelMovementComponent::SetGait(EBabelGait NewGait)
{
	if (Gait != NewGait)
	{
		// A hard plant from a run: scuff the feet (at most twice a second, so a jittery stick can't spam it).
		const bool bPlant = NewGait == EBabelGait::Stopping || NewGait == EBabelGait::Pivoting;
		const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		if (BabelMoveFeel::IsSkid(GetSpeedFraction(), bPlant) && Now - LastSkidTime > 0.5f && CharacterOwner)
		{
			LastSkidTime = Now;
			++SkidCount;
			UBabelAudioSubsystem::Play(CharacterOwner, EBabelSoundCue::DodgeStep,
				CharacterOwner->GetActorLocation() - FVector(0.f, 0.f, CharacterOwner->GetSimpleCollisionHalfHeight()), 0.7f);
		}
		Gait = NewGait;
		GaitTime = 0.f;
	}
}

void UBabelMovementComponent::UpdateGait(float DeltaTime)
{
	GaitTime += DeltaTime;
	const float Speed = Velocity.Size2D();
	const FVector Input = GetCurrentAcceleration();
	const bool bHasInput = !Input.IsNearlyZero();
	PredictedStopDistance = bHasInput ? 0.f : BabelMovement::StopDistance(Speed, StopDeceleration);

	if (!IsMovingOnGround())
	{
		SetGait(Speed > 10.f ? EBabelGait::Moving : EBabelGait::Idle);
		return;
	}

	// A pivot runs its course before anything else can happen.
	if (Gait == EBabelGait::Pivoting && GaitTime < PivotDuration)
	{
		return;
	}
	if (bHasInput && BabelMovement::IsPivot(Velocity, Input, MaxWalkSpeed, PivotAngle, PivotMinSpeedFraction))
	{
		PivotYaw = Input.Rotation().Yaw;
		SetGait(EBabelGait::Pivoting);
		return;
	}

	if (bHasInput)
	{
		if (Gait == EBabelGait::Idle || Gait == EBabelGait::Stopping)
		{
			SetGait(EBabelGait::Starting);
		}
		else if (Gait == EBabelGait::Starting && GaitTime >= StartDuration)
		{
			SetGait(EBabelGait::Moving);
		}
		else if (Gait == EBabelGait::Pivoting)
		{
			SetGait(EBabelGait::Moving);
		}
	}
	else
	{
		SetGait(Speed > 40.f ? EBabelGait::Stopping : EBabelGait::Idle);
	}
}
