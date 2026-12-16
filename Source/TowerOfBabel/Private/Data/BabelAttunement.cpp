#include "Data/BabelAttunement.h"

#include "Data/BabelSkillCatalog.h"

#define LOCTEXT_NAMESPACE "BabelAttunement"

namespace BabelAttunement
{
	int32 TierFor(int32 OnBar)
	{
		return OnBar >= MajorAt ? 2 : (OnBar >= MinorAt ? 1 : 0);
	}

	int32 CountOnBar(const TArray<FBabelLearnedSkill>& Bar, EBabelSkillSchool School)
	{
		int32 N = 0;
		for (const FBabelLearnedSkill& L : Bar)
		{
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(L.Id);
			N += (Def && Def->School == School) ? 1 : 0;
		}
		return N;
	}

	static bool Hits(const FBabelWeaponArt& M)
	{
		return M.Hit.BaseDamage > 0 || M.Hit.DiceCount > 0;
	}

	void Apply(EBabelSkillSchool School, int32 OnBar, FBabelWeaponArt& M)
	{
		const int32 Tier = TierFor(OnBar);
		if (Tier <= 0)
		{
			return;
		}
		const bool bMajor = Tier >= 2;
		auto ScaleArea = [&M](float S)
		{
			M.Shape.Radius *= S;
			M.Shape.InnerRadius *= S;
			M.Shape.Length *= S;
			M.Shape.Width *= S;
		};
		switch (School)
		{
		case EBabelSkillSchool::Might:
			ScaleArea(1.15f);
			if (bMajor)
			{
				M.bHyperArmor = true;
			}
			break;
		case EBabelSkillSchool::Arcane:
			M.Cooldown *= 0.85f;
			if (bMajor && Hits(M))
			{
				M.bEcho = true;
			}
			break;
		case EBabelSkillSchool::Shadow:
			M.StaminaCost *= 0.75f;
			if (bMajor)
			{
				M.Charges = FMath::Min(4, FMath::Max(1, M.Charges) + 1);
			}
			break;
		case EBabelSkillSchool::Fortune:
			if (Hits(M))
			{
				M.Hit.DiceSides = FMath::Min(20, M.Hit.DiceSides + 2);
				if (bMajor)
				{
					M.Hit.DiceCount += 1;
				}
			}
			break;
		case EBabelSkillSchool::Draconic:
			M.bHyperArmor = true;
			if (bMajor)
			{
				ScaleArea(1.3f);
				M.Hit.BaseDamage = FMath::RoundToInt(M.Hit.BaseDamage * 1.25f);
			}
			break;
		case EBabelSkillSchool::Faith:
			M.HealPerHit += Hits(M) ? 2.f : 0.f;
			M.Buff.HealOnCast *= 1.5f;
			M.Buff.Shield *= 1.25f;
			if (bMajor)
			{
				if (Hits(M))
				{
					M.Hit.StunSeconds = FMath::Max(M.Hit.StunSeconds, 0.3f);
				}
				if (M.Buff.Duration > 0.f)
				{
					M.Buff.Duration += 2.f;
				}
			}
			break;
		case EBabelSkillSchool::Infernal:
			if (Hits(M))
			{
				M.Hit.MissingHealthPct += 5.f;
			}
			if (bMajor)
			{
				M.HealPerHit += Hits(M) ? 3.f : 0.f;
				M.Cooldown *= 0.8f;
			}
			break;
		default:
			break;
		}
	}

	FText Describe(EBabelSkillSchool School, int32 Tier)
	{
		const bool bMajor = Tier >= 2;
		switch (School)
		{
		case EBabelSkillSchool::Might:    return bMajor ? LOCTEXT("MightMajor", "Might skills can't be staggered.") : LOCTEXT("MightMinor", "Might skills are 15% bigger.");
		case EBabelSkillSchool::Arcane:   return bMajor ? LOCTEXT("ArcaneMajor", "Arcane spells echo at half strength.") : LOCTEXT("ArcaneMinor", "Arcane spells come back 15% sooner.");
		case EBabelSkillSchool::Shadow:   return bMajor ? LOCTEXT("ShadowMajor", "Shadow skills hold one more charge.") : LOCTEXT("ShadowMinor", "Shadow skills cost 25% less stamina.");
		case EBabelSkillSchool::Fortune:  return bMajor ? LOCTEXT("FortuneMajor", "Fortune skills roll one more die.") : LOCTEXT("FortuneMinor", "Fortune dice are two sides bigger.");
		case EBabelSkillSchool::Draconic: return bMajor ? LOCTEXT("DraconicMajor", "Draconic spells are 30% bigger and hit 25% harder.") : LOCTEXT("DraconicMinor", "Nothing staggers you while you cast Draconic spells.");
		case EBabelSkillSchool::Faith:    return bMajor ? LOCTEXT("FaithMajor", "Faith spells stun everything they hit for at least 0.3s; blessings last 2s longer.") : LOCTEXT("FaithMinor", "Faith heals and wards are stronger; striking spells heal 2 per enemy.");
		case EBabelSkillSchool::Infernal: return bMajor ? LOCTEXT("InfernalMajor", "Infernal spells heal 3 per enemy and come back 20% sooner.") : LOCTEXT("InfernalMinor", "Infernal spells add 5% of the target's missing health.");
		default: return FText::GetEmpty();
		}
	}

	FLinearColor Color(EBabelSkillSchool School)
	{
		switch (School)
		{
		case EBabelSkillSchool::Might:    return FLinearColor(0.85f, 0.5f, 0.3f);
		case EBabelSkillSchool::Arcane:   return FLinearColor(0.45f, 0.55f, 1.f);
		case EBabelSkillSchool::Shadow:   return FLinearColor(0.6f, 0.45f, 0.75f);
		case EBabelSkillSchool::Fortune:  return FLinearColor(0.95f, 0.8f, 0.3f);
		case EBabelSkillSchool::Draconic: return FLinearColor(0.95f, 0.35f, 0.12f);
		case EBabelSkillSchool::Faith:    return FLinearColor(1.f, 0.95f, 0.7f);
		case EBabelSkillSchool::Infernal: return FLinearColor(0.8f, 0.1f, 0.2f);
		default:                          return FLinearColor::White;
		}
	}

	FText Creed(EBabelSkillSchool School)
	{
		switch (School)
		{
		case EBabelSkillSchool::Might:    return LOCTEXT("MightCreed", "STR. Slams, leaps, war cries and hooks.");
		case EBabelSkillSchool::Arcane:   return LOCTEXT("ArcaneCreed", "INT. Precise, far and clever: bolts, gravity, lances and blinks.");
		case EBabelSkillSchool::Shadow:   return LOCTEXT("ShadowCreed", "DEX. Knives, smoke, marks and quick exits.");
		case EBabelSkillSchool::Fortune:  return LOCTEXT("FortuneCreed", "LUCK. Dice, wheels, coins and wild cards.");
		case EBabelSkillSchool::Draconic: return LOCTEXT("DraconicCreed", "STR, answers the spirits. Become the dragon: breath, claws, scales and wings. Big, close and hard to stop.");
		case EBabelSkillSchool::Faith:    return LOCTEXT("FaithCreed", "LUCK, answers the angels. Protect and punish: light, judgement, wards and mending.");
		case EBabelSkillSchool::Infernal: return LOCTEXT("InfernalCreed", "DEX, answers the devils. Wound, then collect: hellfire, curses, chains and pacts.");
		default: return FText::GetEmpty();
		}
	}

	FString Circle(const FBabelSkillDef& Def)
	{
		const FBabelStatRequirement& R = Def.Requirement;
		const int32 Top = FMath::Max(FMath::Max(R.Strength, R.Dexterity), FMath::Max(R.Intelligence, R.Luck));
		return Top >= 15 ? TEXT("III") : (Top >= 13 ? TEXT("II") : TEXT("I"));
	}
}

#undef LOCTEXT_NAMESPACE
