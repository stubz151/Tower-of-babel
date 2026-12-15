#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelCastStyle.h"

/**
 * Attack controls, tuned the way the best isometric action games feel in the hands:
 *
 *  - Charged heavy. Press and hold heavy: the body coils (slower walk, a rising creak). Release early for the
 *    plain heavy. Hold past the first mark for a Charged heavy, past the second for a Full one. Let go inside the
 *    short gleam right after the Full mark for a Perfect release: the biggest hit in the kit, and stamina back.
 *    Over-hold and it fires by itself, without the Perfect bonus: commit, don't camp.
 *  - Hold light to keep swinging. Each swing still waits for its own chain window, so holding is never faster
 *    than good timing; it only spares the thumb.
 *  - The swing goes where the stick points. Aim assist only bends it toward an enemy close to that line, so you
 *    can always choose to hit the one on the left instead of the nearest.
 *
 * Plain functions and structs so they can be tested without a world.
 */
enum class EBabelChargeTier : uint8
{
	Tap,      // released before the first mark: the weapon's plain heavy
	Charged,  // past the first mark
	Full      // past the second mark
};

struct FBabelChargeRelease
{
	EBabelChargeTier Tier = EBabelChargeTier::Tap;
	bool bPerfect = false;
	/** Fired by itself after being held too long. */
	bool bOverheld = false;
	float HeldSeconds = 0.f;
};

namespace BabelControls
{
	/** Seconds to reach Charged and Full. DEX shortens both (see ChargeSpeed). */
	constexpr float ChargedMark = 0.38f;
	constexpr float FullMark = 0.85f;
	/** The gleam after Full where a release is Perfect. */
	constexpr float PerfectWindow = 0.16f;
	/** Held this long, the heavy fires on its own. */
	constexpr float OverholdSeconds = 1.7f;
	/** Walk speed while coiling. */
	constexpr float ChargeWalkScale = 0.45f;
	/** Stamina back on a Perfect release. */
	constexpr float PerfectStaminaRefund = 18.f;
	/** Aim assist bends a swing toward an enemy only this close to the stick's line (degrees). */
	constexpr float AimAssistDegrees = 35.f;
	/** Stick past this length counts as aiming. */
	constexpr float AimStickThreshold = 0.45f;
	/** Holding light queues the next swing no faster than this. */
	constexpr float HoldRepeatInterval = 0.08f;

	/** DEX charges faster: 1.0 at modifier 0, +6% per modifier, clamped to [0.8, 1.4]. */
	TOWEROFBABEL_API float ChargeSpeed(int32 Dexterity);

	/** The tier reached after holding for Held seconds at the given speed. */
	TOWEROFBABEL_API EBabelChargeTier TierAt(float Held, float Speed = 1.f);

	/** True while Held is inside the Perfect gleam. */
	TOWEROFBABEL_API bool IsPerfectAt(float Held, float Speed = 1.f);

	/** 0..1 toward the next mark (for the meter), 1 at Full. */
	TOWEROFBABEL_API float MeterAt(float Held, float Speed = 1.f);

	/** The release for a hold of Held seconds. bForced: it fired itself (overheld). */
	TOWEROFBABEL_API FBabelChargeRelease Release(float Held, float Speed = 1.f, bool bForced = false);

	/** Shape the weapon's heavy by the release: more damage, reach, poise and push; Full and up gets hyper armor. */
	TOWEROFBABEL_API void ApplyCharge(FBabelAttack& Heavy, const FBabelChargeRelease& Release);

	/** Damage multiplier for a release (for the HUD and tests). */
	TOWEROFBABEL_API float ChargeDamageScale(const FBabelChargeRelease& Release);

	/**
	 * Where a swing goes. Locked on: the target. Otherwise, with the stick pushed: the stick, bent onto an enemy
	 * only if that enemy lies within AimAssistDegrees of it. Stick at rest: the enemy, else straight ahead.
	 * All directions are flat (Z ignored); returns a unit vector.
	 */
	TOWEROFBABEL_API FVector ResolveSwingDirection(const FVector& Stick, float StickLength, const FVector& ToTarget, bool bHasTarget, bool bLocked,
		const FVector& Facing);

	/** Hold-to-repeat: true when the held light button should queue another swing now. */
	TOWEROFBABEL_API bool ShouldRepeat(bool bHeld, bool bAlreadyBuffered, float SinceLastQueue);

	/** The coil while charging: the weapon drawn back over the rear shoulder, hips dropping as the meter fills. */
	TOWEROFBABEL_API FBabelCastPose ChargePose(float Meter, bool bGleam);

	TOWEROFBABEL_API FString TierName(EBabelChargeTier Tier, bool bPerfect);
}
