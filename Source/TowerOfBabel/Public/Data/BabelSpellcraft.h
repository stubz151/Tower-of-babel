#pragma once

#include "CoreMinimal.h"
#include "Data/BabelSkillTypes.h"

/**
 * Spellcraft: the layer that makes a spell list a build.
 *
 *  - FORMULAS (Arcane). Arcane is the deep school: its fourteen spells split into three paths (Kiln, Rime and
 *    Glass), and certain spells cast in a set order, each within 3s of the last, complete a Formula. Gravity Well
 *    then Meteor Call is Falling Sky: the star drops at once and lands wider. Memorise them and the bar becomes a
 *    keyboard you play. The grimoire lists every Formula.
 *  - LINKS. Bind a link to one skill on your bar and it changes that skill: echo it, scatter it, focus it, widen
 *    it, give it a charge, make a perfect dodge or a heavy hit reset it. One link per skill; a new one replaces it.
 *  - KEYSTONES. One per school (Arcane has three, one per path, and you walk only one): big, build-defining
 *    changes to every skill of that school, most with a price. Offered once you carry 2 of the school.
 *
 * All pure and unit tested; the character asks this file what to do.
 */

/** One of Arcane's three paths. */
enum class EBabelArcanePath : uint8
{
	None,
	Kiln,  // fire and falling stars: lances, meteors, stars, burning glyphs
	Rime,  // frost and gravity: novas, orbs, wells, binding glyphs, wards
	Glass  // light and mirrors: blinks, mirrors, prisms, lattices, arcs
};

/** What completing a Formula does to the spell that completes it. */
struct FBabelFormulaEffect
{
	float DamageScale = 1.f;
	float AreaScale = 1.f;
	/** Multiplies a placed spell's arm time (0 = lands at once). */
	float ArmScale = 1.f;
	bool bEcho = false;
	/** The spell stuns for at least this long. */
	float StunAtLeast = 0.f;
	int32 CountBonus = 0;
	/** Seconds off every skill cooldown once it completes. */
	float CooldownCut = 0.f;
};

struct TOWEROFBABEL_API FBabelFormulaDef
{
	FName Id;
	FText Name;
	FText Description;
	EBabelArcanePath Path = EBabelArcanePath::None;
	/** Skill ids in casting order; the last one is the spell that's empowered. */
	TArray<FName> Sequence;
	FBabelFormulaEffect Effect;
};

/** Remembers the last few skill casts and spots a completed Formula. Plain struct, unit tested. */
struct TOWEROFBABEL_API FBabelFormulaTracker
{
	static constexpr int32 Memory = 3;
	static constexpr float Window = 3.f;

	TArray<TPair<FName, float>, TInlineAllocator<Memory>> Recent;

	/** Record a cast. Returns the longest Formula this cast completes, or null. A completed Formula clears memory. */
	const FBabelFormulaDef* Cast(FName SkillId, float Now);
	void Reset() { Recent.Reset(); }
};

/** When a trigger link fires its skill. */
enum class EBabelLinkTrigger : uint8
{
	None,
	PerfectDodge, // a perfect dodge finishes the linked skill's cooldown
	HeavyHit      // taking a hit of 10%+ of your health finishes it (once per 8s)
};

struct TOWEROFBABEL_API FBabelLinkDef
{
	FName Id;
	FText Name;
	FText Description;
	EBabelLinkTrigger Trigger = EBabelLinkTrigger::None;
	/** Can this link go on this move? */
	bool (*Fits)(const FBabelWeaponArt&) = nullptr;
	void (*Apply)(FBabelWeaponArt&) = nullptr;
};

struct TOWEROFBABEL_API FBabelKeystoneDef
{
	FName Id;
	FText Name;
	FText Description;
	EBabelSkillSchool School = EBabelSkillSchool::Might;
	/** Arcane keystones are paths; you walk one. */
	EBabelArcanePath Path = EBabelArcanePath::None;
	void (*Apply)(FBabelWeaponArt&) = nullptr;
};

namespace BabelSpellcraft
{
	constexpr float HeavyHitShare = 0.1f;
	constexpr float HeavyHitCooldown = 8.f;
	/** Carry this many of a school before its keystone is offered. */
	constexpr int32 KeystoneAt = 2;

	// ---- Arcane paths and Formulas ----
	TOWEROFBABEL_API EBabelArcanePath PathOf(FName SkillId);
	TOWEROFBABEL_API FText PathName(EBabelArcanePath Path);
	TOWEROFBABEL_API const TArray<FBabelFormulaDef>& Formulas();
	TOWEROFBABEL_API const FBabelFormulaDef* FindFormula(FName Id);
	/** Empower the completing spell. Walking the Formula's own path makes it stronger. */
	TOWEROFBABEL_API void ApplyFormula(const FBabelFormulaDef& Formula, EBabelArcanePath Walked, FBabelWeaponArt& InOut);
	TOWEROFBABEL_API float FormulaCooldownCut(const FBabelFormulaDef& Formula, EBabelArcanePath Walked);
	/** "Gravity Well > Meteor Call" */
	TOWEROFBABEL_API FString Spell(const FBabelFormulaDef& Formula);

	// ---- Links ----
	TOWEROFBABEL_API const TArray<FBabelLinkDef>& Links();
	TOWEROFBABEL_API const FBabelLinkDef* FindLink(FName Id);
	/** Reward option ids: "Link.<Link>.<Skill>" and "Keystone.<Keystone>". */
	TOWEROFBABEL_API FName LinkOption(FName LinkId, FName SkillId);
	TOWEROFBABEL_API FName KeystoneOption(FName KeystoneId);
	TOWEROFBABEL_API bool ParseOption(FName Option, FName& OutLink, FName& OutSkill, FName& OutKeystone);

	// ---- Keystones ----
	TOWEROFBABEL_API const TArray<FBabelKeystoneDef>& Keystones();
	TOWEROFBABEL_API const FBabelKeystoneDef* FindKeystone(FName Id);
	/** The Arcane path these keystones walk (None if none). */
	TOWEROFBABEL_API EBabelArcanePath WalkedPath(const TArray<FName>& Taken);
	/** May this keystone be taken? Not owned, and not a second Arcane path. */
	TOWEROFBABEL_API bool CanTakeKeystone(FName Id, const TArray<FName>& Taken);

	/**
	 * Everything spellcraft does to one skill's move: its link, then every keystone of its school. Path keystones
	 * only touch spells on their path.
	 */
	TOWEROFBABEL_API void ApplyAll(FName SkillId, EBabelSkillSchool School, FName LinkId, const TArray<FName>& Keystones, FBabelWeaponArt& InOut);

	/**
	 * Up to Count reward options for this bar: links on skills that fit them (unlinked skills first) and, where
	 * the bar carries KeystoneAt of a school, that school's keystone(s).
	 */
	TOWEROFBABEL_API TArray<FName> RollOptions(const TArray<FBabelLearnedSkill>& Bar, const TMap<FName, FName>& Linked,
		const TArray<FName>& Keystones, int32 Count, FRandomStream& Rng);
}
