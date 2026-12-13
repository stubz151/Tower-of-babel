#pragma once

#include "CoreMinimal.h"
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit")
	bool bStaggers = false;

	/** Optional. With no montage the attack still works on timers (greybox). Use root motion montages. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation")
	TObjectPtr<UAnimMontage> Montage = nullptr;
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

	FString Describe(int32 DiceCount, int32 DiceSides) const;

	/** Compact form for floating numbers, e.g. "(6 + [3] + 2)". */
	FString Breakdown() const;
};

namespace BabelDamage
{
	/** Pure damage roll. Resistance is a 0..0.75 fraction. Testable without a world. */
	TOWEROFBABEL_API FBabelDamageResult Roll(const FBabelAttack& Attack, const FBabelStats& AttackerStats, float TargetResistance, FRandomStream& Rng);

	TOWEROFBABEL_API int32 MinDamage(const FBabelAttack& Attack, const FBabelStats& AttackerStats);
	TOWEROFBABEL_API int32 MaxDamage(const FBabelAttack& Attack, const FBabelStats& AttackerStats);

	TOWEROFBABEL_API FString TypeName(EBabelDamageType Type);
}
