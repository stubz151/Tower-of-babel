#include "Combat/BabelCombo.h"

#define LOCTEXT_NAMESPACE "BabelCombo"

namespace
{
	uint32 Bit(EBabelComboLink Link) { return 1u << static_cast<uint32>(Link); }
	uint32 Bit(EBabelComboRecipe Recipe) { return 1u << static_cast<uint32>(Recipe); }
}

FBabelComboStep FBabelComboChain::Add(EBabelComboLink Link, float Now)
{
	FBabelComboStep Step;
	if (Link == EBabelComboLink::None)
	{
		return Step;
	}
	if (!IsAlive(Now))
	{
		Break();
		Step.bStarted = true;
	}
	const int32 TierBefore = Tier();
	++Hits;
	BestHits = FMath::Max(BestHits, Hits);
	KindsUsed |= Bit(Link);
	LastLinkAt = Now;

	// Recipes read the last three different links: a flurry of lights counts as one.
	if (Recent[2] != Link)
	{
		Recent[0] = Recent[1];
		Recent[1] = Recent[2];
		Recent[2] = Link;
		const EBabelComboRecipe R = BabelCombo::Match(Recent);
		if (R != EBabelComboRecipe::None && (RecipesFired & Bit(R)) == 0)
		{
			RecipesFired |= Bit(R);
			Step.Recipe = R;
		}
	}
	Step.Tier = Tier();
	Step.bTierUp = Step.Tier > TierBefore;
	return Step;
}

void FBabelComboChain::Break()
{
	Hits = 0;
	KindsUsed = 0;
	RecipesFired = 0;
	for (EBabelComboLink& L : Recent)
	{
		L = EBabelComboLink::None;
	}
	LastLinkAt = -100.f;
}

bool FBabelComboChain::IsAlive(float Now) const
{
	return Hits > 0 && Now - LastLinkAt <= BabelCombo::ChainWindow;
}

int32 FBabelComboChain::Variety() const
{
	return FMath::CountBits(static_cast<uint64>(KindsUsed));
}

int32 FBabelComboChain::Tier() const
{
	return BabelCombo::TierFor(Variety());
}

float FBabelComboChain::TimeLeft(float Now) const
{
	return IsAlive(Now) ? BabelCombo::ChainWindow - (Now - LastLinkAt) : 0.f;
}

bool FBabelComboChain::Uses(EBabelComboLink Link) const
{
	return (KindsUsed & Bit(Link)) != 0;
}

namespace BabelCombo
{
	int32 TierFor(int32 Variety)
	{
		return Variety < 3 ? 0 : FMath::Min(4, Variety - 2);
	}

	float DamageScaleFor(int32 Tier)
	{
		switch (Tier)
		{
		case 1: return 1.06f;
		case 2: return 1.12f;
		case 3: return 1.18f;
		case 4: return 1.25f;
		default: return 1.f;
		}
	}

	FString TierName(int32 Tier)
	{
		switch (Tier)
		{
		case 1: return TEXT("Flowing");
		case 2: return TEXT("Fluent");
		case 3: return TEXT("Masterful");
		case 4: return TEXT("Unbroken");
		default: return FString();
		}
	}

	FString LinkName(EBabelComboLink Link)
	{
		switch (Link)
		{
		case EBabelComboLink::Light:      return TEXT("light");
		case EBabelComboLink::Finisher:   return TEXT("finisher");
		case EBabelComboLink::Heavy:      return TEXT("heavy");
		case EBabelComboLink::DashStrike: return TEXT("dash strike");
		case EBabelComboLink::Word:       return TEXT("word");
		case EBabelComboLink::Reaction:   return TEXT("reaction");
		case EBabelComboLink::Technique:  return TEXT("technique");
		case EBabelComboLink::Skill:      return TEXT("skill");
		default:                          return FString();
		}
	}

	const TArray<FBabelComboRecipeDef>& Recipes()
	{
		static const TArray<FBabelComboRecipeDef> List = []
		{
			TArray<FBabelComboRecipeDef> L;
			auto Add = [&L](EBabelComboRecipe R, FText Name, FText Payoff, EBabelComboLink A, EBabelComboLink B, EBabelComboLink C)
			{
				FBabelComboRecipeDef D;
				D.Recipe = R;
				D.Name = Name;
				D.Payoff = Payoff;
				D.Steps[0] = A;
				D.Steps[1] = B;
				D.Steps[2] = C;
				L.Add(D);
			};
			Add(EBabelComboRecipe::ThreadTheNeedle, LOCTEXT("Needle", "Thread the Needle"), LOCTEXT("NeedlePay", "a dash charge back"),
				EBabelComboLink::Finisher, EBabelComboLink::Word, EBabelComboLink::DashStrike);
			Add(EBabelComboRecipe::AnvilPsalm, LOCTEXT("Anvil", "Anvil Psalm"), LOCTEXT("AnvilPay", "every cooldown 2s shorter"),
				EBabelComboLink::Heavy, EBabelComboLink::Word, EBabelComboLink::Reaction);
			Add(EBabelComboRecipe::RiverThroughStone, LOCTEXT("River", "River Through Stone"), LOCTEXT("RiverPay", "25 breath"),
				EBabelComboLink::DashStrike, EBabelComboLink::Technique, EBabelComboLink::Light);
			Add(EBabelComboRecipe::SpellbreakersCoda, LOCTEXT("Coda", "Spellbreaker's Coda"), LOCTEXT("CodaPay", "25 stamina"),
				EBabelComboLink::Word, EBabelComboLink::Reaction, EBabelComboLink::Finisher);
			return L;
		}();
		return List;
	}

	const FBabelComboRecipeDef* Find(EBabelComboRecipe Recipe)
	{
		return Recipes().FindByPredicate([Recipe](const FBabelComboRecipeDef& D) { return D.Recipe == Recipe; });
	}

	EBabelComboRecipe Match(const EBabelComboLink (&Recent)[3])
	{
		for (const FBabelComboRecipeDef& D : Recipes())
		{
			if (D.Steps[0] == Recent[0] && D.Steps[1] == Recent[1] && D.Steps[2] == Recent[2])
			{
				return D.Recipe;
			}
		}
		return EBabelComboRecipe::None;
	}
}

#undef LOCTEXT_NAMESPACE
