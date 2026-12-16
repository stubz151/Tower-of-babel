#pragma once

#include "CoreMinimal.h"
#include "Data/BabelLootTypes.h"

/**
 * Forging and pricing gear (Diablo-style rarities and affixes). Pure functions over the catalog, so a test can
 * forge a thousand items without a world.
 *
 * Rarity    Affixes  Power  Shelf price (floor 1)
 * Common    0        -      ~35
 * Rare      1        -      ~80
 * Epic      2        -      ~160
 * Legendary 2        1      ~300
 */
namespace BabelLoot
{
	/** Bit for a slot in an affix or power mask. */
	constexpr uint16 SlotBit(EBabelGearSlot Slot) { return uint16(1u << uint8(Slot)); }

	TOWEROFBABEL_API const TArray<FBabelAffixDef>& Affixes();
	TOWEROFBABEL_API const FBabelAffixDef* FindAffix(FName Id);
	TOWEROFBABEL_API const TArray<FBabelLegendaryPower>& Powers();
	TOWEROFBABEL_API const FBabelLegendaryPower* FindPower(FName Id);

	/** True if the mask allows this slot (both trinket slots count as one kind). */
	TOWEROFBABEL_API bool SlotAllows(uint16 Mask, EBabelGearSlot Slot);

	TOWEROFBABEL_API int32 AffixCount(EBabelRarity Rarity);

	/**
	 * Rarity for a drop on this floor. Bias shifts it up (elites, rivals and the blind lot roll with bias).
	 * LUCK above 10 helps a little: every point is +2% to the rarer rolls.
	 */
	TOWEROFBABEL_API EBabelRarity RollRarity(int32 FloorIndex, int32 Luck, float Bias, FRandomStream& Rng);

	/**
	 * Forge a base item at a rarity. A base's own rarity is the floor (a Rare base never forges Common).
	 * Affixes never repeat an effect; Uid is left for the build to assign.
	 */
	TOWEROFBABEL_API FBabelForgedItem Forge(FName BaseId, EBabelRarity Rarity, int32 ItemLevel, FRandomStream& Rng);

	/** Base requirement, then +1 to each affix's stat (or 11 + level/3 if the base didn't ask for it), then the power's. Capped at 20. */
	TOWEROFBABEL_API FBabelStatRequirement RequirementFor(const FBabelItemDef& Base, const FBabelForgedItem& Item);

	/** "Searing Kiln maul of the Hare", or the power's name for a legendary. "???" while unidentified. */
	TOWEROFBABEL_API FString DisplayName(const FBabelItemDef& Base, const FBabelForgedItem& Item);
	/** "12% burn, +6% speed" plus the power's text. */
	TOWEROFBABEL_API FString DescribeRolls(const FBabelForgedItem& Item);

	/** Everything the item grants beyond its base: affixes then the power. */
	TOWEROFBABEL_API void Passives(const FBabelForgedItem& Item, TArray<FBabelPassive>& Out);

	/** Shelf price. */
	TOWEROFBABEL_API int32 BuyPrice(const FBabelItemDef& Base, const FBabelForgedItem& Item);
	/** What the Broker pays you: a third of the shelf price (catalog items sell for a third of a Common's). */
	TOWEROFBABEL_API int32 SellPrice(const FBabelItemDef& Base, const FBabelForgedItem* Item);
	/** The blind lot: a random slot, rolled with a big rarity bias, identified when bought. */
	TOWEROFBABEL_API int32 BlindLotPrice(int32 FloorIndex);

	/** Backpack room: 4, +1 per STR modifier point (STR 12: 5, STR 16: 7, STR 20: 9), never under 3. */
	TOWEROFBABEL_API int32 BackpackCapacity(int32 Strength);

	TOWEROFBABEL_API FLinearColor RarityColor(EBabelRarity Rarity);
	TOWEROFBABEL_API FString RarityName(EBabelRarity Rarity);

	/**
	 * A base worth forging for this champion: favours its slot gaps and stats it already has, so most drops
	 * are usable and a few pull toward a hybrid. Never claws or starting gear duplicates.
	 */
	TOWEROFBABEL_API FName PickBase(const FBabelStats& Stats, const TArray<EBabelGearSlot>& EmptySlots, FRandomStream& Rng, int32 SetChancePct = 15);
}
