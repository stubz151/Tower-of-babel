#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelStatusEffects.h"
#include "BabelCombatTypes.generated.h"

class UAnimMontage;

/** The three damage types from the design doc. */
UENUM(BlueprintType)
enum class EBabelDamageType : uint8
{
	Physical,
	Crushing,
	Mystical
};

/** The four core stats. */
UENUM(BlueprintType)
enum class EBabelStat : uint8
{
	Strength,
	Dexterity,
	Intelligence,
	Luck
};

/** STR / DEX / INT / LUCK. 10 is average, each 2 points above 10 is +1 damage on weapons that scale with it. */
USTRUCT(BlueprintType)
struct FBabelStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "1", ClampMax = "30"))
	int32 Strength = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "1", ClampMax = "30"))
	int32 Dexterity = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "1", ClampMax = "30"))
	int32 Intelligence = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats", meta = (ClampMin = "1", ClampMax = "30"))
	int32 Luck = 10;

	int32 Get(EBabelStat Stat) const;

	/** D&D style modifier: (stat - 10) / 2, rounded down. */
	static int32 Modifier(int32 Value);
};

/**
 * One attack: tight dice damage (fixed base + small die) plus the timing that makes it committed.
 * Windup is the readable telegraph, Active is when the hit lands, Recovery is the punish window.
 */
USTRUCT(BlueprintType)
struct FBabelAttack
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0"))
	int32 BaseDamage = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0", ClampMax = "4"))
	int32 DiceCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "2", ClampMax = "20"))
	int32 DiceSides = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EBabelDamageType DamageType = EBabelDamageType::Physical;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	EBabelStat ScalingStat = EBabelStat::Strength;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cost", meta = (ClampMin = "0"))
	float StaminaCost = 20.f;

	/** Seconds before the hit. Telegraph lives here. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0"))
	float Windup = 0.35f;

	/** Seconds after the hit before you can act again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0"))
	float Recovery = 0.45f;

	/** Last part of Recovery where a buffered input can chain into the next action. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0"))
	float ChainWindow = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0"))
	float Range = 180.f;

	/** Half-angle of the hit cone in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0", ClampMax = "180"))
	float ArcDegrees = 60.f;

	/** Small forward lunge during the swing, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	float LungeDistance = 60.f;

	/** Poise removed from the target. When their poise hits 0 they stagger. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0"))
	float PoiseDamage = 15.f;

	/** Push on the target, cm/s. Blocked hits push half as far. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0"))
	float Knockback = 150.f;

	/** Multiplier on the stamina a blocker loses: cost * this. Heavy weapons break guards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0"))
	float GuardDamage = 1.f;

	/** Set by the weapon builder. Heavy Hand and Infernal Contract care. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bIsHeavy = false;

	/** Twin daggers strike twice per swing. Each strike rolls separately. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "1", ClampMax = "3"))
	int32 HitsPerSwing = 1;

	/** A learned skill's hit (not a weapon swing). Keen Mind and Follow Through care. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bIsSkill = false;

	/** Can't be blocked (orange telegraph). Dodge it, or take Stonewall. Parries still work unless bUnparryable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bUnblockable = false;

	/** Can't be parried: area slams, novas, ground hazards. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bUnparryable = false;

	/** Status this hit may inflict when it connects (not on a block or parry). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	FBabelStatusApplication OnHitStatus;

	/** Damage over time and chip hazards: no hit-stop freeze, no flinch. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bNoHitStop = false;

	/** A spoken word's element (EBabelSpellElement as a byte; 0 = not a spell). The target takes residue and may react. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	uint8 SpellElement = 0;

	/** Came out of a dash (Flow): intrinsics key off it. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bDashStrike = false;

	/** Came out of a sprint (Flow): a running strike or a running heavy. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bRunning = false;

	/** The combo link this hit counts as (EBabelComboLink as a byte; 0 = decide from the hit: word, skill or swing). */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	uint8 ComboLink = 0;

	/** The last blow of a light chain, rewritten by a Discipline Form (Combat/BabelDiscipline). */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bFormFinisher = false;

	/** Dealt by an Omen (Combat/BabelOmens): arcs, seal bursts, aftershocks. Never sets off another omen. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	bool bOmen = false;

	/** Stuns the target for this long on a clean hit (not through hyper armor). Bosses take a third. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit", meta = (ClampMin = "0"))
	float StunSeconds = 0.f;

	/** Execute-style bonus: adds this % of the target's missing health to the hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0"))
	float MissingHealthPct = 0.f;

	/** During the wind-up this attack cannot be staggered (it still takes damage). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bHyperArmor = false;

	/** Optional. With no montage the attack still works on timers (greybox). Use root motion montages. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	TObjectPtr<UAnimMontage> Montage = nullptr;

	/**
	 * When true and a montage is set, the hit lands on the montage's Babel "Event.Attack.Hit" notify and the chain
	 * window opens on "Event.Attack.ChainOpen", instead of on the Windup/Recovery timers.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	bool bMontageDrivesTiming = true;

	/** Montage section to start from, so one montage can hold a whole combo. None = start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	FName MontageSection = NAME_None;
};

/** What happened when an attack reached a target. */
UENUM(BlueprintType)
enum class EBabelHitOutcome : uint8
{
	Hit,
	Staggered,   // poise broken
	Blocked,     // chip damage, stamina drained
	GuardBroken, // blocked but out of stamina: staggered
	Parried,     // no damage, attacker staggered
	Riposte,     // hit on a staggered target: bonus damage
	Killed
};

/** Breakdown of one damage roll, so the HUD can show the dice. */
USTRUCT(BlueprintType)
struct FBabelDamageResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 Base = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	TArray<int32> Rolls;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 StatBonus = 0;

	/** Before resistance. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 Raw = 0;

	/** After resistance, at least 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	int32 Final = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	EBabelDamageType Type = EBabelDamageType::Physical;

	/** Riposte and similar bonuses, applied before resistance. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	float Multiplier = 1.f;

	FString Describe(int32 DiceCount, int32 DiceSides) const;

	/** Compact form for floating numbers, e.g. "(6 + [3] + 2)". */
	FString Breakdown() const;
};

namespace BabelDamage
{
	/** Pure damage roll. Resistance is a 0..0.75 fraction. Testable without a world. */
	TOWEROFBABEL_API FBabelDamageResult Roll(const FBabelAttack& Attack, const FBabelStats& AttackerStats, float TargetResistance, FRandomStream& Rng, float Multiplier = 1.f);

	TOWEROFBABEL_API int32 MinDamage(const FBabelAttack& Attack, const FBabelStats& AttackerStats);
	TOWEROFBABEL_API int32 MaxDamage(const FBabelAttack& Attack, const FBabelStats& AttackerStats);

	TOWEROFBABEL_API FString TypeName(EBabelDamageType Type);
}
