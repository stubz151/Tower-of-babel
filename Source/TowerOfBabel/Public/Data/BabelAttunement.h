#pragma once

#include "CoreMinimal.h"
#include "Data/BabelSkillTypes.h"

/**
 * Attunement: commit to a school and it answers. With 2 of a school's skills on your 4-slot bar its skills gain
 * a minor attunement; with all 4 they gain the major one too. It makes the bar a build decision (two traditions,
 * or one all the way?) instead of four unrelated buttons, the way set bonuses make gear a decision.
 *
 * Applies only to skills of that school, after rank, rune and Mastery. Pure and unit tested.
 */
namespace BabelAttunement
{
	constexpr int32 MinorAt = 2;
	constexpr int32 MajorAt = 4;

	/** 0 none, 1 minor, 2 major. */
	TOWEROFBABEL_API int32 TierFor(int32 OnBar);

	TOWEROFBABEL_API int32 CountOnBar(const TArray<FBabelLearnedSkill>& Bar, EBabelSkillSchool School);

	/** Bend a move of School by the attunement OnBar skills of that school earn. */
	TOWEROFBABEL_API void Apply(EBabelSkillSchool School, int32 OnBar, FBabelWeaponArt& InOut);

	/** "Spells cost 25% less stamina." Tier 1 or 2. */
	TOWEROFBABEL_API FText Describe(EBabelSkillSchool School, int32 Tier);

	/** The school's colour for cards, the bar and the grimoire. */
	TOWEROFBABEL_API FLinearColor Color(EBabelSkillSchool School);

	/** One line on what the school is for. */
	TOWEROFBABEL_API FText Creed(EBabelSkillSchool School);

	/** "I", "II" or "III" from how much a skill asks for (12, 13-14, 15+). */
	TOWEROFBABEL_API FString Circle(const FBabelSkillDef& Def);
}
