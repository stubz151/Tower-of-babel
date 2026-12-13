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
	TOWEROFBABEL_API const FBabelEnemyDef* FindEnemy(FName Id);

	/** Enemies a floor of this force spawns. Neutral floors (the Crown) draw from every force. */
	TOWEROFBABEL_API TArray<FName> PoolForForce(EBabelForce Force);

	/**
	 * Builds a wave from a threat budget: picks enemies from the pool until the budget is spent.
	 * At most one elite per wave, and only when the budget is at least 4.
	 */
	TOWEROFBABEL_API TArray<FName> RollWave(EBabelForce Force, int32 ThreatBudget, FRandomStream& Rng);
}
