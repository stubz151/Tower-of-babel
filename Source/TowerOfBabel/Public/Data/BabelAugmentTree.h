// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "Data/BabelItemTypes.h"

struct FBabelAugmentDef;

/**
 * The augment tree: rarity tiers and prerequisites.
 *
 * Tiers make the offer feel like it climbs. Early floors are mostly commons that point a build somewhere; rares are
 * the augments that need a seed planted first; epics (two-stat gates) open on the second floor; legendaries (Concords
 * and the deepest roots of a tree) open on the fourth. LUCK tilts every offer toward the rarer tiers.
 *
 * Prerequisites are "any of" lists: Sixes Explode needs Loaded Die or Second Chance. That gives every build a spine
 * you can see coming (the card shows what it opens) without locking a run onto one path. Stat gates stay as they
 * were, so an augment can need both your stats and another augment.
 */
namespace BabelAugmentTree
{
	/** Augments that open this one. Empty means it's a root: no prerequisite. */
	TOWEROFBABEL_API const TArray<FName>& Prerequisites(FName AugmentId);

	/** True if this is a root, or you hold any one of its prerequisites. */
	TOWEROFBABEL_API bool PrerequisitesMet(FName AugmentId, const TArray<FName>& Owned);

	/** "after Loaded Die or Weighted Dice", or empty for a root. */
	TOWEROFBABEL_API FString DescribePrerequisites(FName AugmentId);

	/** Augments this one opens (the inverse of Prerequisites), so a card can say what taking it leads to. */
	TOWEROFBABEL_API TArray<FName> Opens(FName AugmentId);

	/** "opens Sixes Explode, Second Chance", or empty. */
	TOWEROFBABEL_API FString DescribeOpens(FName AugmentId);

	/** The tier an augment is offered at. Uses the authored rarity where it's set above Common; otherwise anything
	 *  with a prerequisite or a high stat gate is Rare, and plain number bumps stay Common. */
	TOWEROFBABEL_API EBabelRarity Tier(const FBabelAugmentDef& Def);

	/** The first floor (0-based) a tier can show up on. */
	TOWEROFBABEL_API int32 FirstFloor(EBabelRarity Tier);

	/** Offer weight multiplier for a tier on this floor with this much LUCK. 0 if the tier isn't open yet. */
	TOWEROFBABEL_API float TierWeight(EBabelRarity Tier, int32 FloorIndex, int32 Luck);

	/** Every authored link, for tests: (augment, its prerequisites). */
	TOWEROFBABEL_API const TMap<FName, TArray<FName>>& AllLinks();
}
