#pragma once

#include "CoreMinimal.h"
#include "Data/BabelSkillTypes.h"

/**
 * Masteries: the last word on a skill. At rank 5 a skill offers up to three Masteries and you keep one, the way an
 * artifact upgrade in a hero brawler turns a good spell into the reason you picked the hero. A Mastery doesn't
 * add numbers so much as change what the skill is FOR: a burst that pulls enemies in, a thrust you can't be
 * knocked out of, a dash that refunds itself on every hit, a war cry that becomes a shield wall.
 *
 * A Mastery is written as a rune (every field a delta on the move), so the same ApplyRune code bends the move and
 * the card can preview it. Which Masteries a skill offers depends on the finished move (its kind, whether it hits,
 * whether it already echoes), so the rune you chose at rank 3 changes what rank 5 can become.
 *
 * Not a bullet hell: no Mastery adds more than one projectile, and none applies to a volley that already has four.
 */
namespace BabelMasteries
{
	/** The rank that offers a Mastery. */
	constexpr int32 MasteryRank = BabelSkills::MaxRank;
	/** Cards on the Mastery screen. */
	constexpr int32 OfferCount = 3;
	/** A volley never grows past this many projectiles. */
	constexpr int32 MaxVolleyCount = 4;

	TOWEROFBABEL_API const TArray<FBabelSkillRune>& All();
	TOWEROFBABEL_API const FBabelSkillRune* Find(FName Id);

	/** Whether this Mastery can bend this finished move. Pure. */
	TOWEROFBABEL_API bool Fits(const FBabelSkillRune& Mastery, const FBabelWeaponArt& Move);

	/** The Masteries offered for a learned skill (built without its Mastery), at most OfferCount, stable per skill. */
	TOWEROFBABEL_API TArray<FName> OptionsFor(const FBabelLearnedSkill& Learned);

	/** True at rank 5 with no Mastery yet, when at least one fits. */
	TOWEROFBABEL_API bool NeedsMastery(const FBabelLearnedSkill& Learned);

	/** Short tag for the sheet and bar, e.g. "Twin Cast". Empty without one. */
	TOWEROFBABEL_API FString NameOf(const FBabelLearnedSkill& Learned);
}
