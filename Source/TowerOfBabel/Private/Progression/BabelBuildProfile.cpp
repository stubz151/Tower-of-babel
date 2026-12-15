#include "Progression/BabelBuildProfile.h"

#include "Data/BabelCatalog.h"
#include "Data/BabelMasteries.h"
#include "Data/BabelSkillCatalog.h"

int32 FBabelBuildProfile::ForceCount(EBabelForce Force) const
{
	const int32 Index = int32(Force);
	return Index >= 0 && Index < 4 ? ForceCounts[Index] : 0;
}

namespace BabelBuildProfile
{
	EBabelBuildStyle StyleOf(EBabelAugmentEffect Effect)
	{
		using E = EBabelAugmentEffect;
		using S = EBabelBuildStyle;
		switch (Effect)
		{
		case E::LoadedDie: case E::SecondChance: case E::WeightedDice: case E::SixesExplode: case E::SnakeEyes:
		case E::BrutalRolls: case E::GamblersEdge: case E::JuggernautsFortune: case E::TowersFavor: case E::KeenEdge:
			return S::Dice;
		case E::Kindling: case E::Frostbite: case E::Hemorrhage: case E::Shatter: case E::Opportunist:
		case E::LaidBare: case E::Unnerve: case E::Reckoning:
			return S::Status;
		case E::ArtMastery: case E::Bloodrush: case E::RuneResonance: case E::EchoChamber: case E::FollowThrough:
		case E::QuickStudy: case E::Wellspring: case E::KeenMind:
			return S::Skill;
		case E::Slipstream: case E::Afterimage: case E::PerfectRead: case E::Foresight: case E::HazardWalker:
		case E::Swiftness: case E::SecondWind:
		case E::Undertow:
			return S::Evasion;
		case E::Riposteur: case E::Stonewall: case E::MirrorWard: case E::IronSkin: case E::StoneStance:
		case E::RuneWard: case E::Unshakable: case E::Vigor: case E::Bloodthirst: case E::Thorns: case E::Lifesteal:
		case E::Retort: case E::Grudge:
			return S::Guard;
		case E::QuickHands: case E::Momentum: case E::HeavyHand: case E::Executioner: case E::Punisher:
		case E::Spellblade: case E::Cleave: case E::Bash:
		case E::Arcwire: case E::Afterquake: case E::Overwhelm: case E::Overkill:
			return S::Blade;
		default:
			return S::None;
		}
	}

	FString StyleName(EBabelBuildStyle Style)
	{
		switch (Style)
		{
		case EBabelBuildStyle::Dice: return TEXT("Dicebound");
		case EBabelBuildStyle::Status: return TEXT("Plaguehand");
		case EBabelBuildStyle::Skill: return TEXT("Runewright");
		case EBabelBuildStyle::Evasion: return TEXT("Windstep");
		case EBabelBuildStyle::Guard: return TEXT("Bulwark");
		case EBabelBuildStyle::Blade: return TEXT("Bladesworn");
		default: return TEXT("Unformed");
		}
	}

	FBabelBuildProfile Make(const TArray<FName>& Augments, const TArray<FBabelLearnedSkill>& Skills)
	{
		FBabelBuildProfile P;
		auto Score = [&P](EBabelAugmentEffect Effect, int32 Points)
		{
			const EBabelBuildStyle Style = StyleOf(Effect);
			if (Style != EBabelBuildStyle::None)
			{
				P.StyleScores[int32(Style)] += Points;
			}
		};

		for (const FName& Id : Augments)
		{
			const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
			if (!Def)
			{
				continue;
			}
			const EBabelAugmentSlot Slot = BabelAugments::SlotOf(*Def);
			if (Slot != EBabelAugmentSlot::None)
			{
				P.Slots.Add(TPair<EBabelAugmentSlot, FName>(Slot, Id));
			}
			if (BabelAugments::IsConcord(*Def) || Def->IsTrophy())
			{
				if (BabelAugments::IsConcord(*Def))
				{
					P.Concords.Add(Id);
				}
				else
				{
					P.Trophies.Add(Id);
				}
				// A Concord or a trophy is a statement: its main effect counts double.
				Score(Def->Effect, 2);
				for (const FBabelAugmentRider& R : Def->Riders)
				{
					Score(R.Effect, 1);
				}
				continue;
			}
			const int32 ForceIndex = int32(Def->Force);
			if (ForceIndex >= 0 && ForceIndex < 4)
			{
				++P.ForceCounts[ForceIndex];
			}
			// Plain stat boosts don't say anything about how you fight.
			if (Def->Effect != EBabelAugmentEffect::StatBoost)
			{
				Score(Def->Effect, BabelAugments::IsDuo(*Def) ? 2 : 1);
			}
		}

		// Concords you could be offered, and the nearest one you can't yet.
		int32 BestNeed = MAX_int32;
		for (const FBabelAugmentDef& Def : BabelCatalog::Augments())
		{
			if (!BabelAugments::IsConcord(Def) || P.Concords.Contains(Def.Id))
			{
				continue;
			}
			if (BabelAugments::IsConcordUnlocked(Def, Augments))
			{
				P.ConcordsReady.Add(Def.Id);
				continue;
			}
			const int32 Need = FMath::Max(0, BabelAugments::ConcordForceNeed - P.ForceCount(Def.Force))
				+ FMath::Max(0, BabelAugments::ConcordForceNeed - P.ForceCount(Def.SecondForce));
			if (Need > 0 && Need < BestNeed)
			{
				BestNeed = Need;
				P.NearestConcord = Def.Id;
				P.NearestConcordNeed = Need;
			}
		}

		for (const FBabelLearnedSkill& L : Skills)
		{
			FBabelWeaponArt Move;
			if (!BabelSkills::BuildMove(L, Move))
			{
				continue;
			}
			const EBabelSkillRole Role = BabelSkills::RoleOf(Move);
			P.RoleMask |= uint8(1 << uint8(Role));
			if (Role == EBabelSkillRole::Movement)
			{
				P.StyleScores[int32(EBabelBuildStyle::Evasion)] += 1;
			}
			else if (Role == EBabelSkillRole::Guard)
			{
				P.StyleScores[int32(EBabelBuildStyle::Guard)] += 1;
			}
			// A runed skill leans you toward the bar; a mastered one leans hard.
			P.StyleScores[int32(EBabelBuildStyle::Skill)] += (L.Rune != INDEX_NONE ? 1 : 0) + (L.Mastery.IsNone() ? 0 : 1);
			if (const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(L.Id))
			{
				const FString Mastery = BabelMasteries::NameOf(L);
				if (!Mastery.IsEmpty())
				{
					P.Masteries.Add(FString::Printf(TEXT("%s: %s"), *Def->GetName().ToString(), *Mastery));
				}
			}
		}

		// Primary and secondary: highest scores at or above the threshold. Ties go to the earlier style.
		int32 Best = 0;
		int32 Second = 0;
		for (int32 s = 1; s < int32(EBabelBuildStyle::Count); ++s)
		{
			const int32 V = P.StyleScores[s];
			if (V > Best)
			{
				Second = Best;
				P.Secondary = P.Primary;
				Best = V;
				P.Primary = EBabelBuildStyle(s);
			}
			else if (V > Second)
			{
				Second = V;
				P.Secondary = EBabelBuildStyle(s);
			}
		}
		if (Best < StyleThreshold)
		{
			P.Primary = EBabelBuildStyle::None;
		}
		if (Second < StyleThreshold || P.Primary == EBabelBuildStyle::None)
		{
			P.Secondary = EBabelBuildStyle::None;
		}
		return P;
	}

	FString Title(const FBabelBuildProfile& Profile)
	{
		if (Profile.Primary == EBabelBuildStyle::None)
		{
			return StyleName(EBabelBuildStyle::None);
		}
		if (Profile.Secondary == EBabelBuildStyle::None)
		{
			return StyleName(Profile.Primary);
		}
		return FString::Printf(TEXT("%s / %s"), *StyleName(Profile.Primary), *StyleName(Profile.Secondary));
	}

	FString MissingRoles(const FBabelBuildProfile& Profile)
	{
		if (Profile.RoleMask == 0)
		{
			return FString();
		}
		TArray<FString> Missing;
		for (const EBabelSkillRole Role : { EBabelSkillRole::Damage, EBabelSkillRole::Movement, EBabelSkillRole::Control, EBabelSkillRole::Guard })
		{
			if (!Profile.HasRole(Role))
			{
				Missing.Add(BabelSkills::RoleName(Role));
			}
		}
		return Missing.Num() ? FString::Printf(TEXT("no %s skill"), *FString::Join(Missing, TEXT(" or "))) : FString();
	}
}
