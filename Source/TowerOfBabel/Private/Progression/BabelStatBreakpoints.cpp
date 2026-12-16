#include "Progression/BabelStatBreakpoints.h"

#define LOCTEXT_NAMESPACE "BabelStatBreakpoints"

namespace
{
	using E = EBabelAugmentEffect;
	using AR = FBabelAugmentRider;

	FBabelStatBreakpoint Make(FName Id, const FText& Name, const FText& Desc, const FBabelStatRequirement& Req, std::initializer_list<FBabelAugmentRider> Effects)
	{
		FBabelStatBreakpoint B;
		B.Id = Id;
		B.Name = Name;
		B.Description = Desc;
		B.Requirement = Req;
		B.Effects = TArray<FBabelAugmentRider>(Effects);
		return B;
	}

	FBabelStatRequirement Single(EBabelStat Stat, int32 Value)
	{
		switch (Stat)
		{
		case EBabelStat::Strength: return FBabelStatRequirement::Make(Value);
		case EBabelStat::Dexterity: return FBabelStatRequirement::Make(0, Value);
		case EBabelStat::Intelligence: return FBabelStatRequirement::Make(0, 0, Value);
		default: return FBabelStatRequirement::Make(0, 0, 0, Value);
		}
	}

	FBabelStats PlusOne(FBabelStats S, EBabelStat Stat)
	{
		switch (Stat)
		{
		case EBabelStat::Strength: ++S.Strength; break;
		case EBabelStat::Dexterity: ++S.Dexterity; break;
		case EBabelStat::Intelligence: ++S.Intelligence; break;
		default: ++S.Luck; break;
		}
		return S;
	}

	TArray<FBabelStatBreakpoint> BuildBreakpoints()
	{
		using S = EBabelStat;
		const int32 T1 = BabelStatBreakpoints::TierOne;
		const int32 T2 = BabelStatBreakpoints::TierTwo;
		const int32 T3 = BabelStatBreakpoints::TierThree;
		const int32 H = BabelStatBreakpoints::HybridNeed;
		TArray<FBabelStatBreakpoint> L;

		// ---- STR: you don't get moved, and what you hit does ----
		L.Add(Make("IronFrame", LOCTEXT("IronFrame", "Iron Frame"), LOCTEXT("IronFrameD", "+20 max poise. It takes more to stagger you."),
			Single(S::Strength, T1), { AR::Make(E::Unshakable, 20.f) }));
		L.Add(Make("HeavyHanded", LOCTEXT("HeavyHanded", "Heavy Handed"), LOCTEXT("HeavyHandedD", "Heavy attack dice can't roll below 3."),
			Single(S::Strength, T2), { AR::Make(E::HeavyHand) }));
		L.Add(Make("Earthshaker", LOCTEXT("Earthshaker", "Earthshaker"), LOCTEXT("EarthshakerD", "10% of your hits stagger outright (not through hyper armor)."),
			Single(S::Strength, T3), { AR::Make(E::Bash, 10.f) }));

		// ---- DEX: the chain flows and the feet are never caught ----
		L.Add(Make("LightStep", LOCTEXT("LightStep", "Light Step"), LOCTEXT("LightStepD", "Perfect dodge window +0.05s."),
			Single(S::Dexterity, T1), { AR::Make(E::Slipstream, 0.05f) }));
		L.Add(Make("FlowingChain", LOCTEXT("FlowingChain", "Flowing Chain"), LOCTEXT("FlowingChainD", "Each hit of a light chain adds 1 more than the last (up to +3)."),
			Single(S::Dexterity, T2), { AR::Make(E::Momentum) }));
		L.Add(Make("Quicksilver", LOCTEXT("Quicksilver", "Quicksilver"), LOCTEXT("QuicksilverD", "+10% move speed and +15% stamina regen."),
			Single(S::Dexterity, T3), { AR::Make(E::Swiftness, 10.f), AR::Make(E::SecondWind, 15.f) }));

		// ---- INT: wards, runes, and the weapon learns the words ----
		L.Add(Make("WardedMind", LOCTEXT("WardedMind", "Warded Mind"), LOCTEXT("WardedMindD", "+20 Ward."),
			Single(S::Intelligence, T1), { AR::Make(E::RuneWard, 20.f) }));
		L.Add(Make("RunicEcho", LOCTEXT("RunicEcho", "Runic Echo"), LOCTEXT("RunicEchoD", "Runed skills deal +2."),
			Single(S::Intelligence, T2), { AR::Make(E::RuneResonance, 2.f) }));
		L.Add(Make("SpokenEdge", LOCTEXT("SpokenEdge", "Spoken Edge"), LOCTEXT("SpokenEdgeD", "Weapon hits add 1d6 mystical."),
			Single(S::Intelligence, T3), { AR::Make(E::Spellblade) }));

		// ---- LUCK: the dice lean your way ----
		L.Add(Make("Loaded", LOCTEXT("Loaded", "Loaded"), LOCTEXT("LoadedD", "Every 6 you roll on a weapon die adds +1."),
			Single(S::Luck, T1), { AR::Make(E::LoadedDie) }));
		L.Add(Make("SecondGlance", LOCTEXT("SecondGlance", "Second Glance"), LOCTEXT("SecondGlanceD", "Reroll any 5 once."),
			Single(S::Luck, T2), { AR::Make(E::SecondChance) }));
		L.Add(Make("FatesFavourite", LOCTEXT("FatesFavourite", "Fate's Favourite"), LOCTEXT("FatesFavouriteD", "Crit range widens by 1 and +15% gold."),
			Single(S::Luck, T3), { AR::Make(E::KeenEdge, 1.f), AR::Make(E::GoldFind, 15.f) }));

		// ---- Hybrids: two stats at 15 ----
		L.Add(Make("Duelist", LOCTEXT("Duelist", "Duelist"), LOCTEXT("DuelistD", "STR + DEX: hits on an enemy in its recovery add 1d6. Wait, then punish."),
			FBabelStatRequirement::Make(H, H), { AR::Make(E::Punisher) }));
		L.Add(Make("Battlemage", LOCTEXT("Battlemage", "Battlemage"), LOCTEXT("BattlemageD", "STR + INT: heavy hits on a chilled target add 1d8 crushing and break the chill."),
			FBabelStatRequirement::Make(H, 0, H), { AR::Make(E::Shatter) }));
		L.Add(Make("IronLuck", LOCTEXT("IronLuck", "Iron Luck"), LOCTEXT("IronLuckD", "STR + LUCK: a killing blow on you rolls a d20; 15+ leaves you at 1 HP."),
			FBabelStatRequirement::Make(H, 0, 0, H), { AR::Make(E::JuggernautsFortune) }));
		L.Add(Make("ShadowScholar", LOCTEXT("ShadowScholar", "Shadow Scholar"), LOCTEXT("ShadowScholarD", "DEX + INT: a perfect dodge leaves an afterimage that bursts for 2d6 mystical."),
			FBabelStatRequirement::Make(0, H, H), { AR::Make(E::Afterimage) }));
		L.Add(Make("Cutpurse", LOCTEXT("Cutpurse", "Cutpurse"), LOCTEXT("CutpurseD", "DEX + LUCK: crits refund your dodge, and kill streaks pay +2 gold a kill."),
			FBabelStatRequirement::Make(0, H, 0, H), { AR::Make(E::GamblersEdge), AR::Make(E::Bounty, 2.f) }));
		L.Add(Make("Augur", LOCTEXT("Augur", "Augur"), LOCTEXT("AugurD", "INT + LUCK: telegraphs last 15% longer and skill hits crit 1 lower."),
			FBabelStatRequirement::Make(0, 0, H, H), { AR::Make(E::Foresight, 15.f), AR::Make(E::KeenMind, 1.f) }));
		return L;
	}
}

namespace BabelStatBreakpoints
{
	const TArray<FBabelStatBreakpoint>& All()
	{
		static const TArray<FBabelStatBreakpoint> List = BuildBreakpoints();
		return List;
	}

	const FBabelStatBreakpoint* Find(FName Id)
	{
		return All().FindByPredicate([Id](const FBabelStatBreakpoint& B) { return B.Id == Id; });
	}

	TArray<int32> ActiveFor(const FBabelStats& Stats)
	{
		TArray<int32> Out;
		const TArray<FBabelStatBreakpoint>& L = All();
		for (int32 i = 0; i < L.Num(); ++i)
		{
			if (L[i].Requirement.IsMetBy(Stats))
			{
				Out.Add(i);
			}
		}
		return Out;
	}

	TArray<const FBabelStatBreakpoint*> UnlockedByPoint(const FBabelStats& Stats, EBabelStat Stat)
	{
		const FBabelStats After = PlusOne(Stats, Stat);
		TArray<const FBabelStatBreakpoint*> Out;
		for (const FBabelStatBreakpoint& B : All())
		{
			if (!B.Requirement.IsMetBy(Stats) && B.Requirement.IsMetBy(After))
			{
				Out.Add(&B);
			}
		}
		return Out;
	}

	int32 Needs(const FBabelStatBreakpoint& B, EBabelStat Stat)
	{
		switch (Stat)
		{
		case EBabelStat::Strength: return B.Requirement.Strength;
		case EBabelStat::Dexterity: return B.Requirement.Dexterity;
		case EBabelStat::Intelligence: return B.Requirement.Intelligence;
		default: return B.Requirement.Luck;
		}
	}

	const FBabelStatBreakpoint* NextTier(const FBabelStats& Stats, EBabelStat Stat)
	{
		const FBabelStatBreakpoint* Best = nullptr;
		const int32 Have = Stats.Get(Stat);
		for (const FBabelStatBreakpoint& B : All())
		{
			const int32 Need = Needs(B, Stat);
			if (B.IsHybrid() || Need <= Have)
			{
				continue;
			}
			if (!Best || Need < Needs(*Best, Stat))
			{
				Best = &B;
			}
		}
		return Best;
	}
}

#undef LOCTEXT_NAMESPACE
