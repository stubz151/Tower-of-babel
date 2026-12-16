#pragma once

#include "CoreMinimal.h"
#include "Data/BabelLootTypes.h"

/**
 * The Broker's vault: luxury relics for a player who saved. One sits on the shelf each visit, priced 220 to 400
 * and climbing with the floor, so buying one is a run-defining decision made with money instead of a shrine.
 * Two of them bend the economy itself (interest room, a discount), the rest are build engines.
 */
namespace BabelVault
{
	TOWEROFBABEL_API const TArray<FBabelRelicDef>& Relics();
	TOWEROFBABEL_API const FBabelRelicDef* Find(FName Id);

	/** Shelf price on this floor: the relic's price + 15 per floor. */
	TOWEROFBABEL_API int32 Price(const FBabelRelicDef& Def, int32 FloorIndex);

	/** A relic not yet owned, preferring ones the champion qualifies for. None when the vault is empty. */
	TOWEROFBABEL_API FName Roll(const TArray<FName>& Owned, const FBabelStats& Stats, FRandomStream& Rng);
}
