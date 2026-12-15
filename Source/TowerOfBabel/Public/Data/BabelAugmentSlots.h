#pragma once

#include "CoreMinimal.h"
#include "Data/BabelAugmentTypes.h"

/**
 * Augments that change one of your actions take that action's slot, Hades style: one per slot, and a new one
 * for a slot replaces the old (you see what you'd give up before you choose). Augments that need two stats are
 * duos, the rare build-defining picks. Plain stat bumps are filler: an offer never shows more than one, so
 * every choice is about how you fight, not +2 armor.
 */
enum class EBabelAugmentSlot : uint8
{
	None,   // passive: no slot, stacks with everything
	Attack, // your light chain
	Heavy,  // your heavy attack
	Skill,  // your skills and weapon art
	Dash,   // your dodge
	Parry   // your guard, parry and riposte
};

namespace BabelAugments
{
	TOWEROFBABEL_API EBabelAugmentSlot SlotFor(EBabelAugmentEffect Effect);
	TOWEROFBABEL_API EBabelAugmentSlot SlotOf(const FBabelAugmentDef& Def);
	TOWEROFBABEL_API FString SlotName(EBabelAugmentSlot Slot);

	/** Plain numbers (stats, armor, max HP): at most one per offer. */
	TOWEROFBABEL_API bool IsFiller(EBabelAugmentEffect Effect);

	/** Needs two different stats: the rare build-defining picks. */
	TOWEROFBABEL_API bool IsDuo(const FBabelAugmentDef& Def);

	/** A Concord: an augment of two forces at once (see FBabelAugmentDef::SecondForce). Concords take no slot. */
	TOWEROFBABEL_API bool IsConcord(const FBabelAugmentDef& Def);

	/** How many owned augments (Concords not counted) belong to Force. */
	TOWEROFBABEL_API int32 CountForce(const TArray<FName>& Owned, EBabelForce Force);

	/** Augments of each force a Concord needs before it's offered. */
	constexpr int32 ConcordForceNeed = 2;

	/** Owned holds ConcordForceNeed augments of both the Concord's forces. */
	TOWEROFBABEL_API bool IsConcordUnlocked(const FBabelAugmentDef& Concord, const TArray<FName>& Owned);

	/** The augment you own that taking NewId would replace (same slot), or None. */
	TOWEROFBABEL_API FName FindSlotConflict(const TArray<FName>& Owned, FName NewId);
}
