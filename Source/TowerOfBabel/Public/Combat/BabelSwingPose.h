#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCastStyle.h"
#include "Data/BabelItemTypes.h"

/** Where a swing is, for the body. */
enum class EBabelSwingPhase : uint8
{
	Windup,  // coil away from the blow
	Release, // snap through, held for a beat on contact
	Recover  // follow-through, then back to guard
};

/** The shape of a swing, shared across weapons. */
enum class EBabelSwingArc : uint8
{
	SlashRight, // forehand: wound over the right shoulder, cut across to the left
	SlashLeft,  // backhand: the return cut
	Overhead,   // both hands up, chop down
	Thrust,     // drawn back, driven straight in
	Spin,       // wound fully round, unwinds through a circle
	Draw,       // bow: draw to the cheek, loose
	Throw,      // arm cocked back, whipped through
	Cast,       // focus raised in both hands, pushed out
	Strum,      // instrument swung and strummed across the body
	Flick,      // a card flicked off the wrist
	FlickLeft,
	Claw,       // low, coiled, raked across
	ClawLeft
};

/**
 * The player's attack rig without animation assets, keyed per weapon: every light-chain step and the heavy has
 * its own arc, so a chain reads as forehand, backhand, finisher instead of one nod repeated. Heavies coil
 * deeper and land harder. The same channels go to the AnimBP, so real clips can layer on them later.
 * Pure, so the shapes are tested.
 */
namespace BabelSwingPose
{
	/** The arc a weapon family uses at a chain step (0-based), or for its heavy (Step < 0). */
	TOWEROFBABEL_API EBabelSwingArc ArcFor(EBabelWeaponFamily Family, int32 Step);

	TOWEROFBABEL_API FBabelCastPose Key(EBabelSwingArc Arc, EBabelSwingPhase Phase);

	/** The pose at Alpha through a phase. Heavy swings exaggerate the keys. */
	TOWEROFBABEL_API FBabelCastPose Evaluate(EBabelSwingArc Arc, EBabelSwingPhase Phase, float Alpha, bool bHeavy);

	/** Seconds the release pose is held on contact. */
	TOWEROFBABEL_API float ReleaseHold(bool bHeavy);
}
