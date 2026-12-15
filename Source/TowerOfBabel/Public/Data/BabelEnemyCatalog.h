#pragma once

#include "CoreMinimal.h"
#include "Data/BabelEnemyTypes.h"

/**
 * The Tower's denizens. Each floor force has its own enemies with signature telegraphed attacks:
 * kiln thralls and brutes, angelic lancers and wardens, demonic imps and hulks, spirit shades and totems.
 */
namespace BabelEnemyCatalog
{
	TOWEROFBABEL_API const TArray<FBabelEnemyDef>& Enemies();
	/** Finds wave enemies and bosses alike. */
	TOWEROFBABEL_API const FBabelEnemyDef* FindEnemy(FName Id);

	/** Bosses live apart from the wave roster: never rolled into a wave. */
	TOWEROFBABEL_API const TArray<FBabelEnemyDef>& Bosses();

	/** Floor guardians: boss bar, one phase turn, a signature trait, trophies. Never rolled into a wave. */
	TOWEROFBABEL_API const TArray<FBabelEnemyDef>& MiniBosses();

	/** The guardian waiting at the end of this floor's waves, or None (floors 2, 4 and 6). */
	TOWEROFBABEL_API FName MiniBossForFloor(int32 FloorIndex, int32 NumFloors, EBabelForce Force);

	/** The boss phase for a health fraction: how many thresholds it has fallen below. */
	TOWEROFBABEL_API int32 BossPhaseFor(float HealthFraction, const TArray<float>& Thresholds);

	/** Enemies a floor of this force spawns. Neutral floors (the Crown) draw from every force. */
	TOWEROFBABEL_API TArray<FName> PoolForForce(EBabelForce Force);

	/**
	 * Builds a wave from a threat budget: picks enemies from the pool until the budget is spent.
	 * At most one elite per wave, and only when the budget is at least 4.
	 */
	TOWEROFBABEL_API TArray<FName> RollWave(EBabelForce Force, int32 ThreatBudget, FRandomStream& Rng);

	// ---- Elite affixes ----
	TOWEROFBABEL_API FString AffixName(EBabelEliteAffix Affix);
	TOWEROFBABEL_API FLinearColor AffixColor(EBabelEliteAffix Affix);

	/**
	 * Affixes for one spawn. Elites get one from floor 2 and two from floor 5. From floor 4 a regular enemy
	 * has a small chance to be a "champion" with one. Never the same affix twice, never Splitter on a summon.
	 */
	TOWEROFBABEL_API TArray<EBabelEliteAffix> RollAffixes(bool bElite, int32 FloorIndex, FRandomStream& Rng, bool bAllowSplitter = true);

	/** The attack an affix adds to the kit (Mortar, Teleporter), or false. */
	TOWEROFBABEL_API bool AffixAttack(EBabelEliteAffix Affix, FBabelEnemyAttackDef& OutAttack);
}
