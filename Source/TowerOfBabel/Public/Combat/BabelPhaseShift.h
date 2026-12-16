// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCastStyle.h"

/**
 * A boss changing phase, as choreography. Five beats, each one a thing the player can read:
 *
 *   Reel    the blow that crossed the threshold lands: it staggers back, the world slows
 *   Rise    it lifts off the floor, turning, and the floor is wiped clean (every combo field goes out)
 *   Gather  it hangs, arms wide, while rings ripple out from under it: stand in a gap or dodge through
 *   Dive    it drives itself into the centre: the slam, the camera kick
 *   Roar    head back, chest out: the new phase begins, and its new moves open first
 *
 * The final phase is a quarter longer and throws one more ring. The boss is untouchable throughout (but the rings
 * and the dive are fair: telegraphed, with gaps). Pure data so it's unit tested; ABabelEnemyCharacter plays it.
 */
enum class EBabelPhaseBeat : uint8
{
	Reel,
	Rise,
	Gather,
	Dive,
	Roar,
	Done
};

struct TOWEROFBABEL_API FBabelPhaseShiftFrame
{
	EBabelPhaseBeat Beat = EBabelPhaseBeat::Done;
	/** 0..1 through the current beat. */
	float BeatAlpha = 1.f;
	/** cm off the floor. */
	float Lift = 0.f;
	/** Degrees per second the body turns. */
	float SpinRate = 0.f;
	/** 0..1 how hard the body glows its phase colour. */
	float Glow = 0.f;
	FBabelCastPose Pose;
};

namespace BabelPhaseShift
{
	TOWEROFBABEL_API float BeatLength(EBabelPhaseBeat Beat, bool bFinal);
	TOWEROFBABEL_API float BeatStart(EBabelPhaseBeat Beat, bool bFinal);
	TOWEROFBABEL_API float TotalTime(bool bFinal);

	/** The body at Time seconds into the shift. */
	TOWEROFBABEL_API FBabelPhaseShiftFrame Sample(float Time, bool bFinal);

	/** Rings rippling out during Gather: 3, or 4 for the final phase. */
	TOWEROFBABEL_API int32 RingCount(bool bFinal);

	/** Ring Index: its band (inner to outer radius, cm) and when it lands (seconds into the shift). There's always a
	 *  gap between two rings wide enough to stand in, and the centre is safe from the rings (not from the dive). */
	TOWEROFBABEL_API void Ring(int32 Index, bool bFinal, float& OutInner, float& OutOuter, float& OutLandAt);

	/** The dive's circle (cm): the rings' gaps are outside it. */
	TOWEROFBABEL_API float DiveRadius(bool bFinal);

	/** The colour a boss glows as it enters phase N (0-based; 1 is the second phase). */
	TOWEROFBABEL_API FLinearColor PhaseGlow(int32 NewPhase, int32 PhaseCount);
}
