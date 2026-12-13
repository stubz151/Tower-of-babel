#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelDice.generated.h"

/**
 * Everything that bends one roll: augments, proficiency, crit range, defense. Built by the attacker's
 * build component plus the target's defense, then handed to BabelDice::RollAttack. Plain data so the
 * whole damage pipeline is unit-testable without a world.
 */
USTRUCT(BlueprintType)
struct FBabelRollContext
{
	GENERATED_BODY()

	// ---- Attacker ----
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bHeavyAttack = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bSwingyWeapon = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bLoadedDie = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bSecondChance = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bWeightedDice = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bSixesExplode = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bHeavyHand = false;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bBrutalRolls = false;

	/** Perfect Read or Tower's Favor: every die rolls its max. */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") bool bForceMax = false;

	/** Extra dice added to this hit (Quick Hands 1d4, Spellblade 1d6, ancestor echo 1d10, infernal 1d6). */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") TArray<int32> ExtraDiceSides;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") TArray<FString> ExtraDiceLabels;

	/** Weapon training: -2 untrained, 0, +1 expert, +2 master. */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") int32 ProficiencyBonus = 0;

	/** Flat bonus damage from gear (e.g. Seraph's Edge +2 mystical). */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") int32 FlatBonus = 0;

	/** A natural roll at or above this on the hidden d20 crits. 20 by default; LUCK and augments lower it. */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") int32 CritThreshold = 20;
	UPROPERTY(BlueprintReadWrite, Category = "Roll") float CritMultiplier = 1.5f;

	/** Riposte and similar, applied before defense. */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") float Multiplier = 1.f;

	// ---- Target ----
	/** Armor (physical), Poise (crushing) or Ward (mystical) rating of the target for this damage type. */
	UPROPERTY(BlueprintReadWrite, Category = "Roll") float DefenseRating = 0.f;
};

/** Breakdown of a roll with augment effects, for the popup, the combat log and the character sheet. */
USTRUCT(BlueprintType)
struct FBabelRollResult
{
	GENERATED_BODY()

	/** The basic numbers, same shape as the simple roll. */
	UPROPERTY(BlueprintReadOnly, Category = "Roll") FBabelDamageResult Damage;

	UPROPERTY(BlueprintReadOnly, Category = "Roll") int32 D20 = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Roll") bool bCrit = false;

	/** Any weapon die came up 1 (Snake Eyes). */
	UPROPERTY(BlueprintReadOnly, Category = "Roll") bool bRolledOne = false;

	/** Damage removed by defense. */
	UPROPERTY(BlueprintReadOnly, Category = "Roll") int32 Mitigated = 0;

	/** Short notes: "6! +1", "5 -> 3", "explode +4", "brutal", "CRIT 20". */
	UPROPERTY(BlueprintReadOnly, Category = "Roll") TArray<FString> Notes;

	/** "(9 + [5] + 3 + 1) CRIT" style line for popups. */
	FString Breakdown() const;
};

namespace BabelDice
{
	/** Fraction of damage a defense rating removes: R / (R + 100). 50 -> 33%, 100 -> 50%. */
	TOWEROFBABEL_API float DefenseReduction(float Rating);

	/** Effective HP against a damage type, given max HP and that type's defense rating. */
	TOWEROFBABEL_API float EffectiveHealth(float MaxHealth, float Rating);

	/** The full roll: dice with augments, stat modifier, proficiency, flat bonus, extra dice, crit, multiplier, defense. */
	TOWEROFBABEL_API FBabelRollResult RollAttack(const FBabelAttack& Attack, const FBabelStats& AttackerStats, const FBabelRollContext& Context, FRandomStream& Rng);

	/** Expected damage per hit before defense, from the dice math alone (no crits, no augments). */
	TOWEROFBABEL_API float AverageHit(const FBabelAttack& Attack, const FBabelStats& AttackerStats, int32 ProficiencyBonus, int32 FlatBonus, float CritChance);

	TOWEROFBABEL_API float CritChance(int32 CritThreshold);
}
