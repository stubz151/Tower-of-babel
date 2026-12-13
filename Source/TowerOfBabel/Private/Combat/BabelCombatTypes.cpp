#include "Combat/BabelCombatTypes.h"

int32 FBabelStats::Get(EBabelStat Stat) const
{
	switch (Stat)
	{
	case EBabelStat::Strength:     return Strength;
	case EBabelStat::Dexterity:    return Dexterity;
	case EBabelStat::Intelligence: return Intelligence;
	case EBabelStat::Luck:         return Luck;
	}
	return 10;
}

int32 FBabelStats::Modifier(int32 Value)
{
	return FMath::FloorToInt((Value - 10) / 2.f);
}

FString FBabelDamageResult::Describe(int32 DiceCount, int32 DiceSides) const
{
	FString RollText;
	for (int32 i = 0; i < Rolls.Num(); ++i)
	{
		RollText += (i > 0 ? TEXT("+") : TEXT("")) + FString::FromInt(Rolls[i]);
	}
	const FString Bonus = StatBonus == 0 ? FString() : FString::Printf(TEXT(" %+d stat"), StatBonus);
	return FString::Printf(TEXT("%d %s  (%d + %dd%d[%s]%s = %d)"),
		Final, *BabelDamage::TypeName(Type), Base, DiceCount, DiceSides, *RollText, *Bonus, Raw);
}

FString FBabelDamageResult::Breakdown() const
{
	FString Text = FString::Printf(TEXT("(%d"), Base);
	for (const int32 Die : Rolls)
	{
		Text += FString::Printf(TEXT(" + [%d]"), Die);
	}
	if (StatBonus != 0)
	{
		Text += FString::Printf(TEXT(" %s %d"), StatBonus > 0 ? TEXT("+") : TEXT("-"), FMath::Abs(StatBonus));
	}
	Text += TEXT(")");
	if (!FMath::IsNearlyEqual(Multiplier, 1.f))
	{
		Text += FString::Printf(TEXT(" x%.1f"), Multiplier);
	}
	const int32 Expected = FMath::RoundToInt(Raw * Multiplier);
	if (Final < Expected)
	{
		Text += FString::Printf(TEXT(" -%d"), Expected - Final);
	}
	return Text;
}

namespace BabelDamage
{
	FBabelDamageResult Roll(const FBabelAttack& Attack, const FBabelStats& AttackerStats, float TargetResistance, FRandomStream& Rng, float Multiplier)
	{
		FBabelDamageResult R;
		R.Base = Attack.BaseDamage;
		R.Type = Attack.DamageType;
		R.StatBonus = FBabelStats::Modifier(AttackerStats.Get(Attack.ScalingStat));

		int32 Sum = 0;
		for (int32 i = 0; i < Attack.DiceCount; ++i)
		{
			const int32 Die = Rng.RandRange(1, FMath::Max(2, Attack.DiceSides));
			R.Rolls.Add(Die);
			Sum += Die;
		}

		R.Raw = FMath::Max(0, R.Base + Sum + R.StatBonus);
		const float Resist = FMath::Clamp(TargetResistance, 0.f, 0.75f);
		R.Multiplier = FMath::Max(0.f, Multiplier);
		R.Final = FMath::Max(1, FMath::RoundToInt(R.Raw * R.Multiplier * (1.f - Resist)));
		return R;
	}

	int32 MinDamage(const FBabelAttack& Attack, const FBabelStats& AttackerStats)
	{
		return FMath::Max(0, Attack.BaseDamage + Attack.DiceCount + FBabelStats::Modifier(AttackerStats.Get(Attack.ScalingStat)));
	}

	int32 MaxDamage(const FBabelAttack& Attack, const FBabelStats& AttackerStats)
	{
		return FMath::Max(0, Attack.BaseDamage + Attack.DiceCount * Attack.DiceSides + FBabelStats::Modifier(AttackerStats.Get(Attack.ScalingStat)));
	}

	FString TypeName(EBabelDamageType Type)
	{
		switch (Type)
		{
		case EBabelDamageType::Physical: return TEXT("physical");
		case EBabelDamageType::Crushing: return TEXT("crushing");
		case EBabelDamageType::Mystical: return TEXT("mystical");
		}
		return TEXT("?");
	}
}
