#include "Combat/BabelOmens.h"

#define LOCTEXT_NAMESPACE "BabelOmens"

void FBabelSeal::Plant(float Now)
{
	if (IsSet())
	{
		Feed();
		return;
	}
	Stacks = 1;
	BurstAt = Now + BabelOmens::SealFuse;
}

void FBabelSeal::Feed()
{
	if (IsSet())
	{
		Stacks = FMath::Min(BabelOmens::SealMaxStacks, Stacks + 1);
	}
}

bool FBabelOverwhelm::Note()
{
	++Count;
	if (Count >= BabelOmens::OverwhelmEvery)
	{
		Count = 0;
		return true;
	}
	return false;
}

int32 FBabelOverwhelm::Left() const
{
	return BabelOmens::OverwhelmEvery - Count;
}

void FBabelGrudge::Take(float Damage, float Percent, float Now)
{
	if (Damage <= 0.f || Percent <= 0.f)
	{
		return;
	}
	if (Now > Until)
	{
		Bank = 0.f; // a cold grudge is forgotten
	}
	Bank = FMath::Min(BabelOmens::GrudgeCap, Bank + Damage * Percent / 100.f);
	Until = Now + BabelOmens::GrudgeSeconds;
}

int32 FBabelGrudge::Spend(float Now)
{
	const int32 Out = Now <= Until ? FMath::FloorToInt(Bank) : 0;
	Bank = 0.f;
	Until = -1.f;
	return Out;
}

namespace BabelOmens
{
	TArray<int32> PickArcTargets(const TArray<float>& Distances, float Range, int32 MaxJumps)
	{
		TArray<int32> In;
		for (int32 i = 0; i < Distances.Num(); ++i)
		{
			if (Distances[i] <= Range)
			{
				In.Add(i);
			}
		}
		In.Sort([&Distances](int32 A, int32 B) { return Distances[A] < Distances[B]; });
		if (In.Num() > MaxJumps)
		{
			In.SetNum(FMath::Max(0, MaxJumps));
		}
		return In;
	}

	float IncomingScale(bool bVictimExposed, float ExposedPct, bool bAttackerUnnerved, float UnnervePct)
	{
		float Scale = 1.f;
		if (bVictimExposed)
		{
			Scale *= 1.f + FMath::Max(0.f, ExposedPct) / 100.f;
		}
		if (bAttackerUnnerved)
		{
			Scale *= 1.f - FMath::Clamp(UnnervePct, 0.f, 90.f) / 100.f;
		}
		return Scale;
	}

	int32 OverwhelmDamage(float AttackerMaxHealth, float Flat)
	{
		return FMath::Max(1, FMath::RoundToInt(AttackerMaxHealth * OverwhelmHealthShare + Flat));
	}

	int32 OverkillExcess(float HealthBefore, int32 Dealt)
	{
		return FMath::Max(0, Dealt - FMath::CeilToInt(FMath::Max(0.f, HealthBefore)));
	}

	namespace
	{
		FBabelAttack OmenBase(const FText& Name, int32 Base, int32 Dice, int32 Sides, EBabelDamageType Type)
		{
			FBabelAttack A;
			A.DisplayName = Name;
			A.BaseDamage = FMath::Max(0, Base);
			A.DiceCount = Dice;
			A.DiceSides = FMath::Max(2, Sides);
			A.DamageType = Type;
			A.StaminaCost = 0.f;
			A.PoiseDamage = 8.f;
			A.Knockback = 0.f;
			A.bUnparryable = true;
			A.bNoHitStop = true;
			A.bOmen = true;
			A.Montage = nullptr;
			return A;
		}
	}

	FBabelAttack MakeArc(int32 Flat)
	{
		FBabelAttack A = OmenBase(LOCTEXT("Arc", "Arcwire"), Flat, 1, 4, EBabelDamageType::Mystical);
		A.ScalingStat = EBabelStat::Intelligence;
		A.PoiseDamage = 6.f;
		return A;
	}

	FBabelAttack MakeSealBurst(int32 Damage)
	{
		FBabelAttack A = OmenBase(LOCTEXT("Seal", "Reckoning"), Damage, 0, 2, EBabelDamageType::Mystical);
		A.PoiseDamage = 25.f;
		A.Knockback = 120.f;
		A.bUnblockable = true;
		A.bNoHitStop = false;
		return A;
	}

	FBabelAttack MakeAfterquake(const FBabelAttack& Heavy)
	{
		FBabelAttack A = OmenBase(LOCTEXT("Quake", "Afterquake"), FMath::Max(2, Heavy.BaseDamage / 2), 2, 6, EBabelDamageType::Crushing);
		A.ScalingStat = EBabelStat::Strength;
		A.PoiseDamage = 30.f;
		A.Knockback = 180.f;
		A.bNoHitStop = false;
		return A;
	}

	FBabelAttack MakeRetort(const FBabelAttack& Base)
	{
		FBabelAttack A = OmenBase(LOCTEXT("Retort", "Retort"), FMath::Max(3, Base.BaseDamage), 2, 8, EBabelDamageType::Crushing);
		A.ScalingStat = EBabelStat::Dexterity;
		A.PoiseDamage = 55.f;
		A.Knockback = 420.f;
		A.bUnblockable = true;
		A.bNoHitStop = false;
		return A;
	}

	FBabelAttack MakeOverwhelm(int32 Damage)
	{
		FBabelAttack A = OmenBase(LOCTEXT("Overwhelm", "OVERWHELM"), Damage, 1, 8, EBabelDamageType::Crushing);
		A.PoiseDamage = 70.f;
		A.Knockback = 380.f;
		A.bUnblockable = true;
		A.bNoHitStop = false;
		return A;
	}

	FBabelAttack MakeCarry(int32 Damage, const FText& Name, EBabelDamageType Type)
	{
		FBabelAttack A = OmenBase(Name, Damage, 0, 2, Type);
		A.PoiseDamage = 15.f;
		A.Knockback = 150.f;
		return A;
	}

	FString Describe(bool bExposed, bool bUnnerved, const FBabelSeal& Seal, float Now)
	{
		TArray<FString> Parts;
		if (bExposed)
		{
			Parts.Add(TEXT("EXPOSED"));
		}
		if (Seal.IsSet())
		{
			Parts.Add(FString::Printf(TEXT("SEAL x%d %.1fs"), Seal.Stacks, Seal.TimeLeft(Now)));
		}
		if (bUnnerved)
		{
			Parts.Add(TEXT("UNNERVED"));
		}
		return FString::Join(Parts, TEXT("  "));
	}
}

#undef LOCTEXT_NAMESPACE
