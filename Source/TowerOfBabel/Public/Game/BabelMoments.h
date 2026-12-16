// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"

class AActor;

/**
 * Moments: the handful of beats a player remembers. Each one is a short, authored piece of camera, time and screen
 * work laid over the live game, never a cutscene that takes control away for long:
 *
 *   FloorIntro     letterbox, the camera settles in from high above, the floor's name and rule as a title card
 *   WaveClear      the last body of a wave drops in slow motion, the camera leans in, a stamp: WAVE CLEARED
 *   RivalEntrance  letterbox, the camera frames the rival, its name and title card on the left (it holds still)
 *   FinishingBlow  the killing blow on the rival: deep slow motion, a punch-in on the body, then time comes back
 *   Fallen         the player dies: the colour drains, time drags, the camera sinks toward the body
 *   Victory        the run is won: a warm gold flush and the camera breathes out
 *
 * Everything here is pure (seconds since the moment began -> camera, time, screen values), so the curves are unit
 * tested; the game mode plays them, the player camera and the HUD read them. All times are real seconds, so slow
 * motion never stretches its own moment.
 */
enum class EBabelMoment : uint8
{
	None,
	FloorIntro,
	WaveClear,
	RivalEntrance,
	FinishingBlow,
	Fallen,
	Victory
};

/** One moment in play. */
struct TOWEROFBABEL_API FBabelMomentState
{
	EBabelMoment Kind = EBabelMoment::None;
	float StartReal = 0.f;
	FString Title;
	FString Subtitle;
	/** What the camera should look toward (the rival, the last body). */
	TWeakObjectPtr<AActor> Focus;

	bool IsActive(float RealNow) const;
	float Elapsed(float RealNow) const { return RealNow - StartReal; }
};

namespace BabelMoments
{
	/** Real seconds the moment lasts. */
	TOWEROFBABEL_API float Duration(EBabelMoment Kind);

	/** Letterbox bars, 0 (none) to 1 (full: about an eighth of the screen each). */
	TOWEROFBABEL_API float Letterbox(EBabelMoment Kind, float T);

	/** Title card opacity. */
	TOWEROFBABEL_API float TitleAlpha(EBabelMoment Kind, float T);

	/** Camera arm length multiplier (1 = the normal view; under 1 leans in, over 1 pulls out). */
	TOWEROFBABEL_API float ArmScale(EBabelMoment Kind, float T);

	/** How far the camera framing slides toward the focus, 0-1. */
	TOWEROFBABEL_API float FocusPull(EBabelMoment Kind, float T);

	/** Global time dilation the moment wants (1 = normal speed). */
	TOWEROFBABEL_API float Dilation(EBabelMoment Kind, float T);

	/** Colour saturation, 1 = normal. */
	TOWEROFBABEL_API float Saturation(EBabelMoment Kind, float T);

	/** Warm gold gain blend for victory, 0-1. */
	TOWEROFBABEL_API float GoldFlush(EBabelMoment Kind, float T);

	/** Is the player's input held for this part of the moment? Only the opening beats of intros hold it. */
	TOWEROFBABEL_API bool LocksInput(EBabelMoment Kind, float T);

	/** Stamp scale for WAVE CLEARED: pops in big and settles. */
	TOWEROFBABEL_API float StampScale(float T);

	/** Smoothstep-style ease, exposed for the HUD. */
	TOWEROFBABEL_API float EaseInOut(float X);
	TOWEROFBABEL_API float EaseOutCubic(float X);
}
