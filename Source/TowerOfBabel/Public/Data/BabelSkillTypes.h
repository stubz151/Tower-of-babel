#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelWeaponArt.h"
#include "Data/BabelItemTypes.h"
#include "BabelSkillTypes.generated.h"

/**
 * The schools of learned skills. A skill's school decides which stat its damage scales with and which stat it
 * asks for most. The first four are the martial-and-trick schools; the last three are spell traditions, each
 * answering to one of the Tower's forces. Higher-circle spells ask for a second stat too.
 */
UENUM(BlueprintType)
enum class EBabelSkillSchool : uint8
{
	Might,    // STR: slams, leaps, war cries, hooks
	Arcane,   // INT: bolts, novas, glyphs, blinks, gravity
	Shadow,   // DEX: knives, smoke, caltrops, marks
	Fortune,  // LUCK: dice, wheels, wild cards
	Draconic, // STR (spirit): breath, claws, scales, wings. Big, close, armored casts
	Faith,    // LUCK (angelic): light, judgement, wards and mending. Protect and punish
	Infernal, // DEX (demonic): hellfire, curses, chains and pacts. Wound, then collect
	Count UMETA(Hidden)
};

/**
 * A rune changes how a skill plays, Diablo style: at rank 3 you pick one of the skill's two runes and keep it.
 * Every field is a delta on the skill, so a rune is readable as a list of changes.
 */
USTRUCT(BlueprintType)
struct FBabelSkillRune
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rune") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rune") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Rune") FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") int32 BonusDamage = 0;
	/** 0 keeps the skill's die. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") int32 DiceSides = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") bool bOverrideDamageType = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") EBabelDamageType DamageType = EBabelDamageType::Physical;
	/** Replaces the skill's on-hit status when set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") FBabelStatusApplication Status;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") float PoiseDamageBonus = 0.f;
	/** Negative pulls targets toward you. 0 keeps the skill's push. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage") float KnockbackOverride = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape") float AreaScale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape") float TravelBonus = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape") int32 CountBonus = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape") float SpreadBonus = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape") float HomingRate = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Shape") float LingerSeconds = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing") float CooldownDelta = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing") float StaminaDelta = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing") bool bHyperArmor = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Special") bool bEcho = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Special") float HealPerHit = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Special") float StaminaPerHit = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Special") float CooldownRefundPerHit = 0.f;

	/** Buff deltas (for war cries and the like). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float BuffDurationBonus = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") int32 BuffFlatDamage = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float BuffDefense = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") int32 BuffCritDrop = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") bool bBuffHyperArmor = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float BuffMoveSpeed = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float HealOnCast = 0.f;
};

/** A learnable skill: the rank-1 move, how ranks grow it, what it asks for, and its two runes. */
USTRUCT(BlueprintType)
struct FBabelSkillDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill") EBabelSkillSchool School = EBabelSkillSchool::Might;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill") FBabelStatRequirement Requirement;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill") EBabelForce Force = EBabelForce::Neutral;

	/** Rank 1. Name and Description live here too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill") FBabelWeaponArt Move;

	/** Per rank above 1. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranks") int32 DamagePerRank = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranks") float CooldownPerRank = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranks") float AreaPerRank = 0.06f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ranks") float BuffDurationPerRank = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Runes") TArray<FBabelSkillRune> Runes;

	const FText& GetName() const { return Move.Name; }
};

/** A skill on a champion's bar: which one, how far it's grown, which rune was picked (-1 = none yet). */
USTRUCT(BlueprintType)
struct FBabelLearnedSkill
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill") FName Id;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill") int32 Rank = 1;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill") int32 Rune = INDEX_NONE;
	/** Chosen at rank 5 (see BabelMasteries). None until then. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Skill") FName Mastery;
};

/**
 * What a skill does for your build, Hades/Dota style: the job it fills on your bar. Derived from the move, so a
 * rune that changes the move can change its role. Offers favour roles your bar doesn't have yet.
 */
enum class EBabelSkillRole : uint8
{
	Damage,   // hits hard: bursts, waves, thrusts, volleys
	Movement, // gets you somewhere: dashes, leaps, blinks
	Control,  // shapes the fight: pulls, slows, zones, rings
	Guard     // keeps you alive: war cries, heals, armour
};

namespace BabelSkills
{
	TOWEROFBABEL_API EBabelSkillRole RoleOf(const FBabelWeaponArt& Move);
	TOWEROFBABEL_API FString RoleName(EBabelSkillRole Role);

	/** Skill bar size: keys 1-4, gamepad d-pad. */
	constexpr int32 MaxSlots = 4;
	constexpr int32 MaxRank = 5;
	/** The rank that asks you to pick a rune. */
	constexpr int32 RuneRank = 3;

	TOWEROFBABEL_API EBabelStat SchoolStat(EBabelSkillSchool School);
	TOWEROFBABEL_API FString SchoolName(EBabelSkillSchool School);

	/** Grow the rank-1 move to Rank. Pure. */
	TOWEROFBABEL_API void ApplyRank(const FBabelSkillDef& Def, int32 Rank, FBabelWeaponArt& InOut);

	/** Bend the move by a rune. Pure. */
	TOWEROFBABEL_API void ApplyRune(const FBabelSkillRune& Rune, FBabelWeaponArt& InOut);

	/** The finished move for a learned skill: rank, then rune, then Mastery. False if the skill doesn't exist. */
	TOWEROFBABEL_API bool BuildMove(const FBabelLearnedSkill& Learned, FBabelWeaponArt& OutMove);

	/** True once the skill reached the rune rank and still has no rune. */
	TOWEROFBABEL_API bool NeedsRune(const FBabelLearnedSkill& Learned);

	/** One line for reward cards and the sheet, e.g. "14 + 1d6 mystical, 9s, burn". */
	TOWEROFBABEL_API FString Summarize(const FBabelWeaponArt& Move);
}
