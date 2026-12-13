#pragma once

#include "CoreMinimal.h"
#include "Game/BabelEncounter.h"

/**
 * How enemies hold space around you. Hades and Diablo IV enemies rarely all rush at once: they spread
 * around you (so you can see each one), wait just outside reach until it's their turn, then commit.
 * Pure functions, tested without a world.
 */
namespace BabelTactics
{
	/**
	 * The angle (degrees, around the target) of an enemy's slot. Slots are spread evenly, but never in a
	 * full circle when few enemies are on the field: two enemies take a 100 degree arc so they come from
	 * the same general side (readable), four or more surround you.
	 */
	TOWEROFBABEL_API float SlotAngle(int32 SlotIndex, int32 NumSlots);

	/**
	 * How far from the target to stand. Holding an attack token: close in to attack range. Waiting:
	 * hover at the edge of reach, a step outside where it can hit you, so the threat stays visible.
	 */
	TOWEROFBABEL_API float EngageDistance(EBabelEnemyRole Role, float PreferredRange, bool bHasTurn);

	/** How quickly a body's movement direction can change (1/s). Brutes lumber, skirmishers dart. */
	TOWEROFBABEL_API float SteeringResponsiveness(EBabelEnemyRole Role);

	/**
	 * A kit attack's pick weight. The last attack used is less likely (variety); an attack whose range band
	 * the target sits in the middle of is more likely (it's the right tool).
	 */
	TOWEROFBABEL_API float AttackWeight(float BaseWeight, bool bSameAsLast, float Distance, float MinRange, float MaxRange);

	/** After recovering, skirmishers hop back out of reach: hit and run. */
	TOWEROFBABEL_API bool DisengagesAfterAttack(EBabelEnemyRole Role);

	/** Chance (0..1) that a melee enemy presses straight into its next attack when the target is close. */
	TOWEROFBABEL_API float PressChance(EBabelEnemyRole Role, bool bElite);
}
