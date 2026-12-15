#pragma once

#include "CoreMinimal.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelSkillTypes.h"

/**
 * What your run has become, in one screen: which action slots are spoken for, how far you've leaned into each force,
 * which Concords you hold and which one is closest, the Masteries on your bar, the roles your bar covers, and a
 * name for the build ("Dicebound", "Plaguehand / Windstep"). Hades tells you what you are by the boons on your
 * screen; this does the same for a run that has dice, runes and four schools.
 *
 * Pure: made from augment ids and learned skills, so the sheet, the run summary and tests all read the same thing.
 */
enum class EBabelBuildStyle : uint8
{
	None,
	Dice,    // loaded dice, explosions, rerolls
	Status,  // burns, chills, bleeds and the payoffs for them
	Skill,   // runes, echoes, cooldowns: the bar is the weapon
	Evasion, // perfect dodges, telegraph reading, speed
	Guard,   // parries, ripostes, armor, sustain
	Blade,   // the light chain and the heavy: weapon first
	Count
};

struct TOWEROFBABEL_API FBabelBuildProfile
{
	/** Owned augments that hold an action slot. */
	TArray<TPair<EBabelAugmentSlot, FName>> Slots;
	/** Owned augments per force (Neutral, Angelic, Demonic, Spirit), Concords not counted. */
	int32 ForceCounts[4] = { 0, 0, 0, 0 };
	TArray<FName> Concords;
	/** Guardian trophies held. */
	TArray<FName> Trophies;
	/** Unlocked Concords you don't hold yet: they can turn up in the next offer. */
	TArray<FName> ConcordsReady;
	/** The locked Concord closest to unlocking, and how many augments it still needs. */
	FName NearestConcord;
	int32 NearestConcordNeed = 0;
	/** "Skill: Mastery" for every mastered skill. */
	TArray<FString> Masteries;
	/** Bit per EBabelSkillRole the bar covers. */
	uint8 RoleMask = 0;
	int32 StyleScores[int32(EBabelBuildStyle::Count)] = {};
	EBabelBuildStyle Primary = EBabelBuildStyle::None;
	EBabelBuildStyle Secondary = EBabelBuildStyle::None;

	bool HasRole(EBabelSkillRole Role) const { return (RoleMask & (1 << uint8(Role))) != 0; }
	int32 ForceCount(EBabelForce Force) const;
};

namespace BabelBuildProfile
{
	/** Score needed before a style names the build. */
	constexpr int32 StyleThreshold = 2;

	TOWEROFBABEL_API EBabelBuildStyle StyleOf(EBabelAugmentEffect Effect);
	TOWEROFBABEL_API FString StyleName(EBabelBuildStyle Style);

	TOWEROFBABEL_API FBabelBuildProfile Make(const TArray<FName>& Augments, const TArray<FBabelLearnedSkill>& Skills);

	/** "Dicebound", "Plaguehand / Windstep", or "Unformed" early on. */
	TOWEROFBABEL_API FString Title(const FBabelBuildProfile& Profile);

	/** Roles the bar is missing, e.g. "no Movement skill". Empty when the bar has all four or is empty. */
	TOWEROFBABEL_API FString MissingRoles(const FBabelBuildProfile& Profile);
}
