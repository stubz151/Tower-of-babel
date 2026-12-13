#pragma once

#include "CoreMinimal.h"
#include "Data/BabelEnemyTypes.h"
#include "BabelEncounter.generated.h"

/**
 * What an enemy does in a fight. Hades and Diablo IV encounters read well because every group mixes a few
 * clear jobs: something in your face, something at range forcing you to move, something that controls space,
 * and at most one thing that's a problem on its own. The director builds groups out of these.
 */
UENUM(BlueprintType)
enum class EBabelEnemyRole : uint8
{
	Brute,      // slow, tough melee: holds the frontline, big telegraphed swings
	Skirmisher, // fast melee: charges, leaps, flanks
	Ranged,     // keeps distance, projectiles and barrages: forces you to move
	Controller, // novas, crosses, vortexes: shapes the floor you stand on
	Summoner,   // calls more: kill it first
	Elite       // a fight on its own
};

/**
 * The encounter director. A wave is a threat budget, but it doesn't all arrive at once: an opening group
 * spawns, then the rest trickle in as reinforcements while the field has room (the field threat cap).
 * Fewer bodies on screen, each one readable.
 */
namespace BabelEncounter
{
	TOWEROFBABEL_API EBabelEnemyRole RoleOf(const FBabelEnemyDef& Def);
	TOWEROFBABEL_API FString RoleName(EBabelEnemyRole Role);

	/** Threat allowed on the field at once. 3 on floor 1, rising by one every two floors, never above 7. */
	TOWEROFBABEL_API int32 FieldThreatCap(int32 FloorIndex);

	/** Bodies in the opening group. Small, so the first seconds of a wave are a duel, not a swarm. */
	TOWEROFBABEL_API int32 OpeningGroupSize(int32 FloorIndex);

	/** Seconds between reinforcements once there's room: 3.2 s on floor 1, down to 2 s. */
	TOWEROFBABEL_API float ReinforceInterval(int32 FloorIndex);

	/**
	 * Composition rules for adding an enemy to what's already on the field:
	 * ranged never outnumber melee (one ranged is always allowed), one summoner, one controller per 3 threat of cap,
	 * one elite.
	 */
	TOWEROFBABEL_API bool CanJoinField(const TArray<EBabelEnemyRole>& OnField, EBabelEnemyRole Candidate, int32 FieldCap);

	/**
	 * Builds a wave from the budget and orders it so it plays well: frontline first, support behind it,
	 * the elite last as the wave's crescendo. Every wave of two or more bodies has at least one melee enemy.
	 */
	TOWEROFBABEL_API TArray<FName> PlanWave(EBabelForce Force, int32 ThreatBudget, FRandomStream& Rng);

	/** Spawn distance band from the player by role: brutes close (they walk in), ranged far. */
	TOWEROFBABEL_API FVector2D SpawnDistanceBand(EBabelEnemyRole Role);

	/** Index in Reserve of the next enemy that may join, or INDEX_NONE. Prefers the planned order. */
	TOWEROFBABEL_API int32 PickNextReinforcement(const TArray<FName>& Reserve, const TArray<EBabelEnemyRole>& OnField, int32 FieldThreat, int32 FieldCap);
}
