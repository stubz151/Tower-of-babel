#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Data/BabelItemTypes.h"
#include "Combat/BabelWeaponArt.h"
#include "BabelAnimInstance.generated.h"

class ABabelCharacter;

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

	UPROPERTY(Transient)
	TObjectPtr<ABabelCharacter> Champion;

private:
	float LastYaw = 0.f;
};
