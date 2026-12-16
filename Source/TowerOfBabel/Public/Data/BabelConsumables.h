#pragma once

#include "CoreMinimal.h"
#include "Data/BabelLootTypes.h"

/**
 * Single-use items on the belt: healing draughts (H / gamepad A), elixirs and bombs (T, or block + A), and the
 * Phoenix Plume that saves you once. Draughts are deliberately expensive and get dearer each time you buy one, so
 * a run is a choice between healing and power. Elites sometimes drop a consumable.
 */
namespace BabelConsumables
{
	/** Seconds between two draughts: no chugging through a telegraph. */
	constexpr float DraughtCooldown = 6.f;

	TOWEROFBABEL_API const TArray<FBabelConsumableDef>& All();
	TOWEROFBABEL_API const FBabelConsumableDef* Find(FName Id);

	/** Belt slots: 3, a 4th at DEX 15. Each slot holds a stack of one consumable. */
	TOWEROFBABEL_API int32 BeltSlots(int32 Dexterity);

	/** Shelf price on this floor. Healing gets dearer by 8 for each draught you bought this run. */
	TOWEROFBABEL_API int32 Price(const FBabelConsumableDef& Def, int32 FloorIndex, int32 DraughtsBought);

	/** Shelf stock: always one healing draught, then Count - 1 others by rarity and floor. */
	TOWEROFBABEL_API TArray<FName> RollStock(int32 Count, int32 FloorIndex, FRandomStream& Rng);

	/** An elite's drop: 20% for a consumable, common ones mostly. None if nothing dropped. */
	TOWEROFBABEL_API FName RollEliteDrop(int32 FloorIndex, FRandomStream& Rng);
}
