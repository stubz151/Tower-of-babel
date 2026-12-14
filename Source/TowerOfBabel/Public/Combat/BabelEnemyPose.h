#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCastStyle.h"
#include "Data/BabelEnemyTypes.h"

/** Where an enemy is in an attack, for its body. */
enum class EBabelEnemyPosePhase : uint8
{
	Windup,  // anticipation: coil away from where the blow goes, readable before the ground fills
	Release, // the blow: snap through, overshoot, held for a beat so the eye catches it
	Recover  // follow-through and a heavy, open settle: the punish window has a look
};

/**
 * Attack body language for every enemy move, the way a good animator would key it: anticipation opposite
 * to the action, a fast snap, a held follow-through, then a slow exhausted settle. The procedural rig turns
 * these channels into lean, twist, crouch and stretch (the AnimBP can use all seven when real rigs exist).
 * Pure, so the curves are tested.
 */
namespace BabelEnemyPose
{
	/** The key pose of a move at a phase. */
	TOWEROFBABEL_API FBabelCastPose Key(EBabelEnemyMove Move, EBabelEnemyPosePhase Phase);

	/**
	 * The pose at Alpha (0..1) through a phase. Windup eases from neutral into the coil (slow in, fast out
	 * at the end), Release eases from the snap toward the follow-through, Recover settles back to neutral.
	 */
	TOWEROFBABEL_API FBabelCastPose Evaluate(EBabelEnemyMove Move, EBabelEnemyPosePhase Phase, float Alpha);

	/** Seconds the release is held before the recovery settle starts (big moves hold longer). */
	TOWEROFBABEL_API float ReleaseHold(EBabelEnemyMove Move);

	/** 0..1 trembling in the last stretch of a wind-up ("it's about to go"), 0 before 75%. */
	TOWEROFBABEL_API float Tremble(float WindupAlpha);
}
