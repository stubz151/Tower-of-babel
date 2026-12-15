#pragma once

#include "CoreMinimal.h"

/**
 * The small things that make movement feel incredible, as pure math:
 *  - a dash that bursts out fast and eases into the landing (a speed curve, not a constant shove), and carries
 *    its speed into the run when you dash where you're steering, so dash-run-dash flows instead of stop-start;
 *  - banking into turns at speed, the way a runner leans round a corner;
 *  - a skid read (and sound) when you plant hard from a sprint or pivot;
 *  - a short grace on the stick, so flick-then-dash goes where you flicked even if the stick sprang back;
 *  - camera look-ahead along your run, a touch of zoom-out at speed, and a punch on every dash.
 */
namespace BabelMoveFeel
{
	/** Grace after the stick returns to centre during which a dash still uses the last direction. */
	constexpr float StickGraceSeconds = 0.15f;
	/** Samples used to turn the dash curve into keys. */
	constexpr int32 DashCurveKeys = 9;

	/**
	 * Dash speed over its length, Alpha 0..1, as a multiple of the average speed: bursts to ~1.45x, eases to
	 * ~0.55x as it lands. Its average over 0..1 is 1, so the dash covers exactly the same distance.
	 */
	TOWEROFBABEL_API float DashProfile(float Alpha);

	/**
	 * Speed the dash hands back to the run: most of a sprint when you dash where you're steering (Dot = 1),
	 * almost nothing when you dash against your input or let go (Dot <= 0). Backsteps keep less.
	 */
	TOWEROFBABEL_API float DashExitSpeed(float SteerDot, float WalkSpeed, bool bBackstep);

	/** Degrees of bank into a turn: yaw rate (deg/s, + = turning right) at a speed fraction. Banks right into a right turn. */
	TOWEROFBABEL_API float BankDegrees(float YawRateDegPerSec, float SpeedFrac, float MaxBank);

	/** A hard plant worth a skid (and a scuff sound): stopping or pivoting from most of top speed. */
	TOWEROFBABEL_API bool IsSkid(float SpeedFracBefore, bool bStoppingOrPivoting);

	/** Camera offset along the run: grows with speed, capped, flat. */
	TOWEROFBABEL_API FVector LookAhead(const FVector& Velocity, float WalkSpeed, float MaxOffset);

	/** Camera arm length scale at a speed fraction: 1 standing, a little further out at a sprint. */
	TOWEROFBABEL_API float ArmScale(float SpeedFrac);

	/** FOV punch (degrees) when a dash starts: a chained dash punches harder. */
	TOWEROFBABEL_API float DashPunch(int32 ChainIndex);
}
