// Tower of Babel combat demo.

#include "Data/BabelAugmentTree.h"

#include "Data/BabelAugmentTypes.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelCatalog.h"

namespace
{
	TMap<FName, TArray<FName>> BuildAugmentLinks()
	{
		TMap<FName, TArray<FName>> L;
		auto Link = [&L](const TCHAR* Id, std::initializer_list<const TCHAR*> AnyOf)
		{
			TArray<FName>& Into = L.FindOrAdd(FName(Id));
			for (const TCHAR* P : AnyOf)
			{
				Into.Add(FName(P));
			}
		};

		// Dice: the gambler's spine. Load the die, then learn to save bad rolls, then make good ones explode.
		Link(TEXT("SecondChance"), { TEXT("LoadedDie"), TEXT("WeightedDice") });
		Link(TEXT("SixesExplode"), { TEXT("LoadedDie"), TEXT("SecondChance") });
		Link(TEXT("GamblersEdge"), { TEXT("SnakeEyes"), TEXT("LoadedDie") });
		Link(TEXT("BrutalRolls"), { TEXT("HeavyHand") });
		Link(TEXT("ArcaneDice"), { TEXT("RuneResonance"), TEXT("LoadedDie") });

		// Reading the fight: dodge well first, then get paid for it.
		Link(TEXT("PerfectRead"), { TEXT("Slipstream") });
		Link(TEXT("Afterimage"), { TEXT("Slipstream") });
		Link(TEXT("Undertow"), { TEXT("Unnerve"), TEXT("Slipstream") });

		// Guarding: you have to like parrying before the game hands you a retort.
		Link(TEXT("Retort"), { TEXT("Riposteur") });
		Link(TEXT("MirrorWard"), { TEXT("RuneWard") });

		// Statuses: one status opens the augments that cash statuses in.
		Link(TEXT("Shatter"), { TEXT("Frostbite") });
		Link(TEXT("Opportunist"), { TEXT("Kindling"), TEXT("Frostbite"), TEXT("Hemorrhage") });

		// Killing blows.
		Link(TEXT("Executioner"), { TEXT("Bloodthirst"), TEXT("Grudge") });
		Link(TEXT("Overkill"), { TEXT("Executioner"), TEXT("Bloodthirst") });

		// Casting.
		Link(TEXT("EchoChamber"), { TEXT("RuneResonance"), TEXT("QuickStudy") });
		Link(TEXT("KeenMind"), { TEXT("RuneResonance"), TEXT("ArtMastery") });

		// Omens: the deep end of the weight and tempo builds.
		Link(TEXT("Arcwire"), { TEXT("Momentum"), TEXT("QuickHands") });
		Link(TEXT("Afterquake"), { TEXT("HeavyHand"), TEXT("Unshakable") });
		Link(TEXT("Reckoning"), { TEXT("HeavyHand"), TEXT("Afterquake") });
		Link(TEXT("LaidBare"), { TEXT("Grudge"), TEXT("Punisher") });
		Link(TEXT("Overwhelm"), { TEXT("Afterquake"), TEXT("LaidBare") });
		Link(TEXT("JuggernautsFortune"), { TEXT("Vigor"), TEXT("Unshakable") });
		return L;
	}

	FString JoinAugmentNames(const TArray<FName>& Ids, const TCHAR* Sep)
	{
		TArray<FString> Names;
		for (const FName& Id : Ids)
		{
			const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
			Names.Add(Def ? Def->Name.ToString() : Id.ToString());
		}
		return FString::Join(Names, Sep);
	}
}

const TMap<FName, TArray<FName>>& BabelAugmentTree::AllLinks()
{
	static const TMap<FName, TArray<FName>> Links = BuildAugmentLinks();
	return Links;
}

const TArray<FName>& BabelAugmentTree::Prerequisites(FName AugmentId)
{
	static const TArray<FName> None;
	const TArray<FName>* Found = AllLinks().Find(AugmentId);
	return Found ? *Found : None;
}

bool BabelAugmentTree::PrerequisitesMet(FName AugmentId, const TArray<FName>& Owned)
{
	const TArray<FName>& Needs = Prerequisites(AugmentId);
	if (Needs.Num() == 0)
	{
		return true;
	}
	for (const FName& Need : Needs)
	{
		if (Owned.Contains(Need))
		{
			return true;
		}
	}
	return false;
}

FString BabelAugmentTree::DescribePrerequisites(FName AugmentId)
{
	const TArray<FName>& Needs = Prerequisites(AugmentId);
	return Needs.Num() == 0 ? FString() : TEXT("after ") + JoinAugmentNames(Needs, TEXT(" or "));
}

TArray<FName> BabelAugmentTree::Opens(FName AugmentId)
{
	TArray<FName> Out;
	for (const TPair<FName, TArray<FName>>& Pair : AllLinks())
	{
		if (Pair.Value.Contains(AugmentId))
		{
			Out.Add(Pair.Key);
		}
	}
	Out.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	return Out;
}

FString BabelAugmentTree::DescribeOpens(FName AugmentId)
{
	const TArray<FName> Opened = Opens(AugmentId);
	return Opened.Num() == 0 ? FString() : TEXT("opens ") + JoinAugmentNames(Opened, TEXT(", "));
}

EBabelRarity BabelAugmentTree::Tier(const FBabelAugmentDef& Def)
{
	if (Def.Rarity != EBabelRarity::Common)
	{
		return Def.Rarity;
	}
	// The end of a chain is a reward for following it.
	const TArray<FName>& Needs = Prerequisites(Def.Id);
	for (const FName& Need : Needs)
	{
		if (Prerequisites(Need).Num() > 0)
		{
			return EBabelRarity::Epic;
		}
	}
	if (Needs.Num() > 0)
	{
		return EBabelRarity::Rare;
	}
	if (BabelAugments::IsFiller(Def.Effect))
	{
		return EBabelRarity::Common;
	}
	const FBabelStatRequirement& R = Def.Requirement;
	const int32 Highest = FMath::Max(FMath::Max(R.Strength, R.Dexterity), FMath::Max(R.Intelligence, R.Luck));
	return Highest >= 14 ? EBabelRarity::Rare : EBabelRarity::Common;
}

int32 BabelAugmentTree::FirstFloor(EBabelRarity InTier)
{
	switch (InTier)
	{
	case EBabelRarity::Epic: return 1;
	case EBabelRarity::Legendary: return 3;
	default: return 0;
	}
}

float BabelAugmentTree::TierWeight(EBabelRarity InTier, int32 FloorIndex, int32 Luck)
{
	const int32 F = FMath::Max(0, FloorIndex);
	if (F < FirstFloor(InTier))
	{
		return 0.f;
	}
	// LUCK leans every offer up the ladder: +5% per point over 10 on anything above Common, never below half.
	const float LuckLean = FMath::Max(0.5f, 1.f + 0.05f * (Luck - 10));
	switch (InTier)
	{
	case EBabelRarity::Common: return FMath::Max(0.4f, 1.f - 0.08f * F);
	case EBabelRarity::Rare: return (0.8f + 0.1f * F) * LuckLean;
	case EBabelRarity::Epic: return (0.4f + 0.12f * F) * LuckLean;
	case EBabelRarity::Legendary: return (0.2f + 0.08f * F) * LuckLean;
	default: return 1.f;
	}
}
