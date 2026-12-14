#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Data/BabelItemTypes.h"
#include "Combat/BabelWeaponArt.h"
#include "Movement/BabelMovementComponent.h"
#include "BabelAnimInstance.generated.h"

class ABabelCharacter;

/** Small, testable pieces of locomotion math. */
namespace BabelLocomotion
{
	/**
	 * Pelvis drop for foot IK: the body sinks to the lower foot's ground so the high foot can bend up onto a step,
	 * instead of the low foot dangling in the air. Offsets are ground height minus capsule-floor height (cm), negative = lower.
	 */
	TOWEROFBABEL_API float PelvisOffsetFor(float LeftGroundOffset, float RightGroundOffset, float MaxDrop);

	/** Foot rotation (pitch, roll in degrees) to lie flat on a surface with the given normal, for a body facing Forward. */
	TOWEROFBABEL_API FRotator FootRotationFromNormal(const FVector& Normal, const FRotator& Facing, float MaxAngle);

	/**
	 * Turn in place. While standing, the capsule turns but the feet should not: RootYawOffset absorbs the turn.
	 * Past Threshold the feet step round (TurnRate deg/s) and the offset winds back to zero.
	 * Returns the new offset; bOutTurning is true while stepping.
	 */
	TOWEROFBABEL_API float StepRootYawOffset(float Offset, float CapsuleYawDelta, bool bStanding, float Threshold, float TurnRate,
		float DeltaSeconds, bool& bInOutTurning);
}

/**
 * C++ parent for champion Animation Blueprints. Computes everything the AnimGraph needs once per frame
 * on the game thread, so the graph stays a thin state machine (Idle/Move, Strafe when locked on,
 * Block layer, Dead). Works alongside Motion Matching: feed these into the chooser as extra context.
 */
UCLASS()
class TOWEROFBABEL_API UBabelAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	/** Ground speed, cm/s. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float Speed = 0.f;

	/** Ground speed divided by max walk speed, 0..1. Use for blend spaces. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float SpeedNormalized = 0.f;

	/** Movement direction relative to facing, -180..180 degrees. For strafing blend spaces. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float Direction = 0.f;

	/** Turn rate in degrees per second, smoothed. Drive an additive lean with it. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float YawRate = 0.f;

	/** -1..1 lean into turns. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float Lean = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bIsMoving = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bIsAccelerating = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bIsInAir = false;

	/** Strafe locomotion instead of turn-to-move. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsLockedOn = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsAttacking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsDodging = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsBlocking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsStaggered = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsDead = false;

	/** 0..1, low stamina: blend in a tired idle / heavier breathing. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	float Fatigue = 0.f;

	/** 0..1 through the current wind-up. Drive an additive "coil" pose so wind-ups read even with placeholder anims. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	float WindupAlpha = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bIsInRecovery = false;

	/** Direction the last hit came from relative to facing, -180..180 (0 = from the front). Pick a directional hit react. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Hit React")
	float HitReactDirection = 0.f;

	/** 1 the frame a hit lands, eases to 0 over HitReactBlendOut. Weight of an additive flinch. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Hit React")
	float HitReactAlpha = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Hit React")
	bool bHitReactHeavy = false;

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Hit React")
	float HitReactBlendOut = 0.4f;

	/** Equipped weapon family: pick the idle stance and locomotion set (two-handed greatsword vs daggers vs staff). */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Weapon")
	EBabelWeaponFamily WeaponFamily = EBabelWeaponFamily::None;

	/** Greatswords, mauls and polearms: heavier, two-handed stance. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Weapon")
	bool bTwoHanded = false;

	/** Chilled: blend a stiff, hunched additive. Burning: flicker a pained additive. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Status")
	bool bIsChilled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Status")
	bool bIsBurning = false;

	/** A special move (weapon art or skill) is running: blend out locomotion, drive the cast pose. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Skills")
	bool bInSpecialMove = false;

	/** Which kind, for picking a procedural or layered pose when there's no montage yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Skills")
	EBabelArtKind SpecialMoveKind = EBabelArtKind::Burst;

	/**
	 * Cast animation for every ability: the body language (overhead, slam, sweep, thrust, throw, draw, point,
	 * channel, roar, stomp, vanish, charge), where in the cast we are, and the pose as channels to blend
	 * additive poses by. With a cast montage playing these still update, so layered extras can key off them.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Cast")
	EBabelCastStyle CastStyle = EBabelCastStyle::Auto;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Cast")
	EBabelCastPhase CastPhase = EBabelCastPhase::None;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Cast")
	FBabelCastPose CastPose;

	/** Dashing right now, and how many dashes into a chain (0 = first). Chains can pick snappier dash clips. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Flow")
	int32 DashChain = 0;

	/** Dash charges available, for an idle fidget or a glow on the boots. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Flow")
	int32 DashCharges = 0;

	/** A dash strike is running: lunge clip instead of the first light swing. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Flow")
	bool bDashStrike = false;

	/** Holding a borrowed move: a faint second-voice aura. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Flow")
	bool bHasBorrowed = false;

	/** In the air on a leap: tuck the legs, raise the weapon overhead. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Skills")
	bool bLeaping = false;

	/** A war cry, smoke or fortune buff is up: drive an aura additive or a prouder stance. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Skills")
	bool bEmpowered = false;

	/** True for a moment after a perfect dodge: a stylish recovery pose. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	bool bPerfectDodge = false;

	// ---- No foot sliding ----
	/**
	 * Ground speed the run animation was authored at (the speed at which feet don't slide at play rate 1).
	 * UE5 mannequin jog is about 400.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Babel|Locomotion")
	float AuthoredRunSpeed = 400.f;

	/** Play rate for the locomotion cycle: Speed / AuthoredRunSpeed, clamped so it never looks sped up. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float LocomotionPlayRate = 1.f;

	/**
	 * What the play rate couldn't cover goes to Stride Warping (Animation Warping plugin): feed this into
	 * the Stride Warping node's Stride Scale. Together they keep feet planted at any speed.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float StrideScale = 1.f;

	/**
	 * For the Orientation Warping node while strafing (locked on): the hips twist toward the travel
	 * direction, the upper body stays on the target. Clamped to +-90, backpedal beyond that.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	float OrientationWarpAngle = 0.f;

	/** Strafing backwards (locked on, moving away from the target). Use a backpedal cycle. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Locomotion")
	bool bBackpedal = false;

	// ---- Gait: starts, stops, pivots, sprint ----
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	EBabelGait Gait = EBabelGait::Idle;

	/** Seconds in the current gait. Drive start/stop sequence evaluators by time. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	float GaitTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	bool bStarting = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	bool bStopping = false;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	bool bPivoting = false;

	/** Pivot heading relative to facing, -180..180. Pick the left or right foot plant. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	float PivotAngle = 0.f;

	/**
	 * Distance left before the body stops, cm. Feed a Distance Matching stop (Sequence Evaluator by distance)
	 * so the stop animation's feet plant exactly where the capsule ends up.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	float DistanceToStop = 0.f;

	/** Start direction relative to facing, latched when the start begins. Picks a start-left / start-back clip. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	float StartAngle = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	bool bSprinting = false;

	/** Extra forward lean while sprinting or accelerating hard, 0..1. Additive. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Gait")
	float AccelLean = 0.f;

	/** Which dodge is playing, for an ABP that drives dodges procedurally instead of by montage. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Combat")
	EBabelDodgeKind DodgeKind = EBabelDodgeKind::Roll;

	// ---- Turn in place ----
	/** Feed a Rotate Root Bone node (yaw) so feet stay planted while the capsule turns on the spot. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Turn")
	float RootYawOffset = 0.f;

	/** Stepping round to catch up with the capsule. Play a turn-in-place clip, sign of RootYawOffset picks left/right. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Turn")
	bool bTurningInPlace = false;

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Turn")
	float TurnInPlaceThreshold = 70.f;

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Turn")
	float TurnInPlaceRate = 360.f;

	// ---- Foot IK ----
	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	bool bEnableFootIK = true;

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	FName LeftFootBone = TEXT("foot_l");

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	FName RightFootBone = TEXT("foot_r");

	/** How far above and below the capsule floor to look for ground, cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	float FootTraceReach = 50.f;

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	float MaxPelvisDrop = 35.f;

	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	float MaxFootAngle = 30.f;

	/** Ankle height above the sole on the skeleton, cm. */
	UPROPERTY(EditDefaultsOnly, Category = "Babel|Foot IK")
	float AnkleHeight = 9.f;

	/** Component-space Z offsets for two-bone IK on each leg (already net of the pelvis drop). */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Foot IK")
	float FootOffsetL = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Foot IK")
	float FootOffsetR = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Foot IK")
	FRotator FootRotationL = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "Babel|Foot IK")
	FRotator FootRotationR = FRotator::ZeroRotator;

	/** Pelvis Z offset; apply to the pelvis bone before leg IK. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Foot IK")
	float PelvisOffset = 0.f;

	/** 0..1 weight for the IK: full when standing, fades out while running, attacking in the air or dodging. */
	UPROPERTY(BlueprintReadOnly, Category = "Babel|Foot IK")
	float FootIKAlpha = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<ABabelCharacter> Champion;

private:
	void UpdateGait(float DeltaSeconds, const FRotator& Facing);
	void UpdateTurnInPlace(float DeltaSeconds, float CapsuleYawDelta);
	void UpdateFootIK(float DeltaSeconds);
	/** Ground offset (cm, relative to capsule floor) under a foot bone, and the ground normal. False if no ground. */
	bool TraceFoot(FName Bone, float& OutOffset, FVector& OutNormal) const;

	float LastYaw = 0.f;
	EBabelGait LastGait = EBabelGait::Idle;
};
