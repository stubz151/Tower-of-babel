#pragma once

#include "CoreMinimal.h"

/**
 * The stairs between floors. After the Broker you pick which stair you climb, and each stair changes the next
 * floor or gives you something now. Floors become a string of choices instead of a fixed ladder: the design
 * doc's "floors made of chosen events", in their first, smallest form.
 */
enum class EBabelPath : uint8
{
	Gauntlet,     // next floor: +1 wave, +50% gold, and a second augment after the rival
	Quiet,        // next floor: one wave fewer
	TrainingYard, // now: your weapon trains one step
	DiceAltar,    // now: roll a d20 and take what it gives
	Library,      // now: learn or deepen a skill
	Pact,         // now: an extra augment; next floor's rival is a level higher
	CountingHouse // now: gold
};

/** What a d20 at the dice altar gives. */
enum class EBabelAltarOutcome : uint8
{
	Cursed,   // 1-5: start the next floor hurt
	Coin,     // 6-14: gold
	Blessing, // 15-19: a free augment
	Jackpot   // 20: a free augment and gold
};

struct FBabelPathDef
{
	FName Id;
	EBabelPath Path = EBabelPath::Quiet;
	FText Name;
	FText Description;
	/** Changes the next floor's waves, so useless before the Summit (which has none). */
	bool bNeedsWaves = false;
	/** Earliest next floor (0-based) this stair can lead to. */
	int32 MinFloor = 1;
	int32 Weight = 10;
};

/** How the stair you took changes the floor it leads to. */
struct FBabelFloorMods
{
	int32 ExtraWaves = 0;
	float GoldScale = 1.f;
	int32 RivalLevels = 0;
	bool bBonusAugment = false;
	/** Start the floor at this fraction of max health (cursed altar). */
	float StartHealth = 1.f;
};

namespace BabelPaths
{
	TOWEROFBABEL_API const TArray<FBabelPathDef>& All();
	TOWEROFBABEL_API const FBabelPathDef* Find(FName Id);

	/** Roll the stairs on offer for the floor at NextFloor (0-based). Distinct, weighted, up to Count. */
	TOWEROFBABEL_API void Roll(int32 NextFloor, bool bNextIsSummit, int32 Count, FRandomStream& Rng, TArray<FName>& Out);

	/** The d20 at the dice altar. Luck nudges the roll up a little (+1 per 2 luck modifier), capped at 20. */
	TOWEROFBABEL_API EBabelAltarOutcome AltarOutcome(int32 Roll);
	TOWEROFBABEL_API int32 AltarRoll(int32 RawD20, int32 LuckModifier);

	/** Gold from the counting house and the altar's coin. */
	TOWEROFBABEL_API int32 CountingHouseGold(int32 NextFloor);
	TOWEROFBABEL_API int32 AltarGold(int32 NextFloor);

	/** The floor modifiers a stair applies to the floor it leads to. Immediate stairs return defaults. */
	TOWEROFBABEL_API FBabelFloorMods ModsFor(EBabelPath Path);
}
