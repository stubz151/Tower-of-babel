#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "BabelMovementComponent.generated.h"

/** What the feet are doing this frame. The anim instance picks start, stop and pivot animations from it. */
UENUM(BlueprintType)
enum class EBabelGait : uint8
{
	Idle,
	Starting, // first steps out of idle: lean into it
	Moving,
	Pivoting, // hard reversal at speed: plant, turn, push off
	Stopping  // no input, still carrying speed: plant to a stop
};

/** Which way a dodge reads relative to where the body faces. Locked on, each has its own animation and timing. */
UENUM(BlueprintType)
enum class EBabelDodgeKind : uint8
{
	Roll,      // forward: full distance, full i-frames
	SidestepLeft,
	SidestepRight,
	Backstep   // short hop back: quick, little distance, few i-frames
};

/** Timing for one dodge. Scales applied to the ability's base distance, duration and i-frames. */
USTRUCT(BlueprintType)
struct FBabelDodgeShape
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Babel")
	EBabelDodgeKind Kind = EBabelDodgeKind::Roll;

	UPROPERTY(BlueprintReadOnly, Category = "Babel")
	float DistanceScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel")
	float DurationScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel")
	float InvulnerableScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel")
	float RecoveryScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel")
	float StaminaScale = 1.f;
};

/**
 * Pure movement math, separate from the component so it can be unit tested without a world.
 * Everything here is what makes a body read as heavy instead of a sliding capsule.
 */
namespace BabelMovement
{
	/** Fast to get going, eases into top speed (a body leaning in, not a car with a speed limiter). */
	TOWEROFBABEL_API float AccelerationAt(float SpeedFrac, float StartAccel, float TopAccel);

	/** Snappy turns when slow, wide committed arcs at a run. Degrees per second. */
	TOWEROFBABEL_API float TurnRateAt(float SpeedFrac, float SlowTurnRate, float FastTurnRate);

	/** A hard reversal: the wanted direction is more than ThresholdDeg away from travel at speed. */
	TOWEROFBABEL_API bool IsPivot(const FVector& Velocity, const FVector& InputDir, float MaxSpeed, float ThresholdDeg, float MinSpeedFrac);

	/** Locked-on strafing: full speed forward, a little slower sideways, slowest backwards. */
	TOWEROFBABEL_API float StrafeSpeedScale(float LocalDirectionDeg, float SideScale, float BackScale);

	/** How far a body sliding at Speed travels before it stops, with constant deceleration. For distance matching stops. */
	TOWEROFBABEL_API float StopDistance(float Speed, float Deceleration);

	/** Which dodge a direction makes, from its angle to the facing (0 = ahead, +90 = right). */
	TOWEROFBABEL_API EBabelDodgeKind ClassifyDodge(float LocalDirectionDeg);

	/** Distance, timing and cost for a dodge kind. Free (not locked on) dodges are always rolls. */
	TOWEROFBABEL_API FBabelDodgeShape DodgeShape(EBabelDodgeKind Kind);

	/**
	 * Stick shaping: a radial dead zone (no drift, no snapping to axes), then a gentle curve so half tilt
	 * is a deliberate walk and full tilt a run. Direction is kept exactly.
	 */
	TOWEROFBABEL_API FVector2D ShapeStick(const FVector2D& Raw, float DeadZone);

	/**
	 * Aim assist for attacks (Hades style): how good a target is for a swing aimed along InputDir.
	 * Lower is better; negative means outside the cone or out of reach. No input: plain distance.
	 */
	TOWEROFBABEL_API float AimScore(const FVector& ToTarget, const FVector& InputDir, float MaxDistance, float ConeDegrees);

	/**
	 * How far an attack's step-in should carry you: enough to end at a good striking distance from the
	 * target, never past it, never more than 2.5x the attack's base lunge. No target: the base lunge.
	 */
	TOWEROFBABEL_API float MagnetLunge(float DistanceToTarget, float AttackRange, float BaseLunge, bool bHasTarget);
}

/**
 * Champion movement. On top of the engine's walking:
 *  - an acceleration curve (quick first step, eased top speed) and a heavier stop;
 *  - turn rate that falls with speed, so running turns are arcs and standing turns are snappy;
 *  - pivots: reversing at speed brakes hard and turns fast for a moment, so the feet plant instead of skating;
 *  - locked-on strafing slower to the sides and slower still backing away;
 *  - sprint (hold dodge) that drains stamina;
 *  - gait and stop prediction published for the anim instance (start, stop and pivot animations, distance matching).
 */
UCLASS()
class TOWEROFBABEL_API UBabelMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UBabelMovementComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual float GetMaxSpeed() const override;
	virtual float GetMaxAcceleration() const override;
	virtual float GetMaxBrakingDeceleration() const override;
	virtual FRotator GetDeltaRotation(float DeltaTime) const override;

	// ---- Sprint ----
	void SetSprinting(bool bWants);
	bool IsSprinting() const { return bSprinting; }

	/** Extra speed scale from the owner (blocking walk, buffs). 1 = none. */
	void SetSpeedScale(float Scale) { ExternalSpeedScale = FMath::Max(0.f, Scale); }

	// ---- For animation ----
	EBabelGait GetGait() const { return Gait; }
	float GetGaitTime() const { return GaitTime; }
	/** Where the pivot is heading, world yaw. */
	float GetPivotYaw() const { return PivotYaw; }
	/** Distance the body will slide before stopping, cm. Feed distance matching on stop animations. */
	float GetPredictedStopDistance() const { return PredictedStopDistance; }
	/** Speed over max walk speed, before sprint. 1.3+ while sprinting. */
	float GetSpeedFraction() const;
	/** Smoothed turn rate of the travel direction, degrees per second (+ = turning right). */
	float GetYawRate() const { return SmoothedYawRate; }
	/** Bank angle into the current turn, degrees. */
	float GetBankDegrees() const { return BankAngle; }
	/** Skids so far (a hard plant from a run). The anim instance can play a skid clip when this changes. */
	int32 GetSkidCount() const { return SkidCount; }

	/** Stamina per second while sprinting. The character spends it. */
	UPROPERTY(EditAnywhere, Category = "Babel|Sprint")
	float SprintStaminaPerSecond = 14.f;

protected:
	UPROPERTY(EditAnywhere, Category = "Babel|Accel")
	float StartAcceleration = 2600.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Accel")
	float TopAcceleration = 1000.f;

	/** Braking from a run. Lower = a step or two to plant. */
	UPROPERTY(EditAnywhere, Category = "Babel|Accel")
	float StopDeceleration = 1700.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Turning")
	float SlowTurnRate = 900.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Turning")
	float FastTurnRate = 420.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Pivot")
	float PivotAngle = 130.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Pivot")
	float PivotMinSpeedFraction = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Babel|Pivot")
	float PivotDuration = 0.2f;

	UPROPERTY(EditAnywhere, Category = "Babel|Pivot")
	float PivotBraking = 4200.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Sprint")
	float SprintSpeedScale = 1.45f;

	UPROPERTY(EditAnywhere, Category = "Babel|Strafe")
	float StrafeSideScale = 0.88f;

	UPROPERTY(EditAnywhere, Category = "Babel|Strafe")
	float StrafeBackScale = 0.72f;

	/** Degrees of bank at a full-speed hard turn. */
	UPROPERTY(EditAnywhere, Category = "Babel|Feel")
	float MaxBankDegrees = 9.f;

	/** How long a fresh start counts as Starting. */
	UPROPERTY(EditAnywhere, Category = "Babel|Gait")
	float StartDuration = 0.25f;

private:
	void UpdateGait(float DeltaTime);
	void UpdateFeel(float DeltaTime);
	void SetGait(EBabelGait NewGait);
	bool IsLockedOn() const;
	float LocalTravelAngle() const;

	EBabelGait Gait = EBabelGait::Idle;
	float GaitTime = 0.f;
	float PivotYaw = 0.f;
	float PredictedStopDistance = 0.f;
	float ExternalSpeedScale = 1.f;
	bool bSprinting = false;
	float LastTravelYaw = 0.f;
	float SmoothedYawRate = 0.f;
	float BankAngle = 0.f;
	float LastSkidTime = -10.f;
	int32 SkidCount = 0;
};
