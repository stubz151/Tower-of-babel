#pragma once

#include "CoreMinimal.h"

/**
 * The combo chain: mix your tools and the fight pays you for it.
 *
 * Every action that lands adds a link: a light blow, a chain finisher, a heavy, a dash strike, a spoken word, a
 * reaction, a technique, a skill. Links must come within ChainWindow of each other or the chain drops; taking a
 * real hit (not a block) drops it too. The chain counts hits, but what it rewards is VARIETY: the number of
 * different kinds of link in it.
 *
 *   3 kinds  Flowing      +6% damage
 *   4 kinds  Fluent       +12%
 *   5 kinds  Masterful    +18%
 *   6+ kinds Unbroken     +25%
 *
 * Mashing one button builds hits and nothing else. Weaving a dash strike into a finisher into a word into a
 * reaction is what climbs.
 *
 * Recipes. Three particular links in order (each different from the last) are a named combo, once per chain,
 * with a small, useful payoff:
 *   Thread the Needle   finisher > word > dash strike        a dash charge back
 *   Anvil Psalm         heavy > word > reaction              every cooldown 2 s shorter
 *   River Through Stone dash strike > technique > light      25 breath
 *   Spellbreaker's Coda word > reaction > finisher           25 stamina
 */
enum class EBabelComboLink : uint8
{
	None,
	Light,
	Finisher,
	Heavy,
	DashStrike,
	Word,
	Reaction,
	Technique,
	Skill,
	Count
};

enum class EBabelComboRecipe : uint8
{
	None,
	ThreadTheNeedle,
	AnvilPsalm,
	RiverThroughStone,
	SpellbreakersCoda,
	Count
};

struct FBabelComboRecipeDef
{
	EBabelComboRecipe Recipe = EBabelComboRecipe::None;
	FText Name;
	FText Payoff;
	EBabelComboLink Steps[3] = { EBabelComboLink::None, EBabelComboLink::None, EBabelComboLink::None };
};

/** What one new link did to the chain. */
struct FBabelComboStep
{
	/** The chain had dropped and this link started a new one. */
	bool bStarted = false;
	/** The variety tier went up with this link. */
	bool bTierUp = false;
	int32 Tier = 0;
	EBabelComboRecipe Recipe = EBabelComboRecipe::None;
};

struct TOWEROFBABEL_API FBabelComboChain
{
	int32 Hits = 0;
	/** Bit per EBabelComboLink used in this chain. */
	uint32 KindsUsed = 0;
	/** The last three links, oldest first, consecutive repeats collapsed (for recipes). */
	EBabelComboLink Recent[3] = { EBabelComboLink::None, EBabelComboLink::None, EBabelComboLink::None };
	uint32 RecipesFired = 0;
	float LastLinkAt = -100.f;
	int32 BestHits = 0;

	FBabelComboStep Add(EBabelComboLink Link, float Now);
	void Break();
	bool IsAlive(float Now) const;
	int32 Variety() const;
	int32 Tier() const;
	/** Seconds before the chain drops (0 when it has). */
	float TimeLeft(float Now) const;
	bool Uses(EBabelComboLink Link) const;
};

namespace BabelCombo
{
	constexpr float ChainWindow = 2.5f;
	/** Breath and stamina a recipe hands back. */
	constexpr float RecipeRefund = 25.f;
	/** Seconds off every cooldown for Anvil Psalm. */
	constexpr float AnvilCooldownCut = 2.f;

	/** Variety tier: 0 below 3 kinds, then 1..4. */
	TOWEROFBABEL_API int32 TierFor(int32 Variety);
	TOWEROFBABEL_API float DamageScaleFor(int32 Tier);
	TOWEROFBABEL_API FString TierName(int32 Tier);
	TOWEROFBABEL_API FString LinkName(EBabelComboLink Link);

	TOWEROFBABEL_API const TArray<FBabelComboRecipeDef>& Recipes();
	TOWEROFBABEL_API const FBabelComboRecipeDef* Find(EBabelComboRecipe Recipe);
	/** The recipe the last three links spell, or None. */
	TOWEROFBABEL_API EBabelComboRecipe Match(const EBabelComboLink (&Recent)[3]);
}
