#pragma once

#include "CoreMinimal.h"
#include "Data/BabelAugmentTypes.h"

/**
 * Stat builds, Diablo style: a stat isn't just a bigger number. At 15, 18 and 21 each core stat unlocks a real
 * piece of how you fight (STR's heavy hand and bash, DEX's flowing chain and quicksilver feet, INT's runic echo
 * and spellblade, LUCK's loaded dice and second glance), and two stats at 15 together unlock a hybrid (Duelist,
 * Battlemage, Augur...). Where you put a level-up point is a build decision you can see coming: the stat card
 * says what the next point unlocks.
 *
 * Breakpoints carry augment effects (riders), so they reuse the effects the combat code already runs. They never
 * grant stats (no feedback loops), and an augment whose only job a breakpoint already does isn't offered.
 */
struct FBabelStatBreakpoint
{
	FName Id;
	FText Name;
	FText Description;
	/** All of these must be met (one stat for a tier, two for a hybrid). */
	FBabelStatRequirement Requirement;
	TArray<FBabelAugmentRider> Effects;

	bool IsHybrid() const { return Requirement.NumStatsRequired() >= 2; }
};

namespace BabelStatBreakpoints
{
	/** The single-stat tiers. */
	constexpr int32 TierOne = 15;
	constexpr int32 TierTwo = 18;
	constexpr int32 TierThree = 21;
	/** Both stats of a hybrid. */
	constexpr int32 HybridNeed = 15;

	TOWEROFBABEL_API const TArray<FBabelStatBreakpoint>& All();
	TOWEROFBABEL_API const FBabelStatBreakpoint* Find(FName Id);

	/** Indices into All() met by these stats. */
	TOWEROFBABEL_API TArray<int32> ActiveFor(const FBabelStats& Stats);

	/** Breakpoints that one more point in Stat would unlock. */
	TOWEROFBABEL_API TArray<const FBabelStatBreakpoint*> UnlockedByPoint(const FBabelStats& Stats, EBabelStat Stat);

	/** The closest single-stat tier above Stat's value, or null at the top. */
	TOWEROFBABEL_API const FBabelStatBreakpoint* NextTier(const FBabelStats& Stats, EBabelStat Stat);

	/** The value Stat needs for a breakpoint (0 if it doesn't ask for Stat). */
	TOWEROFBABEL_API int32 Needs(const FBabelStatBreakpoint& Breakpoint, EBabelStat Stat);
}
