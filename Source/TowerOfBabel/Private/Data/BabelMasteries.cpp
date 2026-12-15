#include "Data/BabelMasteries.h"

#include "Data/BabelSkillCatalog.h"

#define LOCTEXT_NAMESPACE "BabelMasteries"

namespace
{
	using K = EBabelArtKind;

	bool Hits(const FBabelWeaponArt& M)
	{
		return M.Hit.BaseDamage > 0 || M.Hit.DiceCount > 0;
	}

	bool IsAny(const FBabelWeaponArt& M, std::initializer_list<EBabelArtKind> Kinds)
	{
		for (const EBabelArtKind Kind : Kinds)
		{
			if (M.Kind == Kind)
			{
				return true;
			}
		}
		return false;
	}

	FBabelSkillRune Make(FName Id, const FText& Name, const FText& Desc)
	{
		FBabelSkillRune R;
		R.Id = Id;
		R.Name = Name;
		R.Description = Desc;
		return R;
	}

	TArray<FBabelSkillRune> BuildAll()
	{
		TArray<FBabelSkillRune> L;

		{
			// The signature hero-spell upgrade: it happens twice. Paid for with a longer wait.
			FBabelSkillRune R = Make("TwinCast", LOCTEXT("TwinCast", "Twin Cast"),
				LOCTEXT("TwinCastD", "The skill strikes again a beat later where it landed. +2s cooldown."));
			R.bEcho = true;
			R.CooldownDelta = 2.f;
			L.Add(R);
		}
		{
			// Spam it: smaller hits, much more often, and every hit buys time back.
			FBabelSkillRune R = Make("Quickened", LOCTEXT("Quickened", "Quickened"),
				LOCTEXT("QuickenedD", "-3s cooldown and each hit refunds 0.3s more, but -2 damage. A skill you lean on, not save."));
			R.CooldownDelta = -3.f;
			R.CooldownRefundPerHit = 0.3f;
			R.BonusDamage = -2;
			L.Add(R);
		}
		{
			// Turns a damage skill into a control skill: everyone comes to you, and the ground holds them.
			FBabelSkillRune R = Make("GravityWell", LOCTEXT("GravityWell", "Gravity Well"),
				LOCTEXT("GravityWellD", "Pulls everything it hits toward you and leaves a 2s well that keeps hitting. +15% area."));
			R.KnockbackOverride = -350.f;
			R.LingerSeconds = 2.f;
			R.AreaScale = 1.15f;
			L.Add(R);
		}
		{
			FBabelSkillRune R = Make("Bloodbound", LOCTEXT("Bloodbound", "Bloodbound"),
				LOCTEXT("BloodboundD", "Each hit heals you 3 and has a 50% chance to bleed. The skill becomes your sustain."));
			R.HealPerHit = 3.f;
			R.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.5f, 1);
			L.Add(R);
		}
		{
			// The commit-and-trade answer: you can't be knocked out of it, and it breaks guards.
			FBabelSkillRune R = Make("Unstoppable", LOCTEXT("Unstoppable", "Unstoppable"),
				LOCTEXT("UnstoppableD", "Hyper armor for the whole move, +30 poise damage, -5 stamina cost. Go through them."));
			R.bHyperArmor = true;
			R.PoiseDamageBonus = 30.f;
			R.StaminaDelta = -5.f;
			L.Add(R);
		}
		{
			// The mobility chain: a movement skill that pays for itself if it touches someone.
			FBabelSkillRune R = Make("Windborne", LOCTEXT("Windborne", "Windborne"),
				LOCTEXT("WindborneD", "+150 travel. Each hit gives back 6 stamina and 0.5s of cooldown. Land it and go again."));
			R.TravelBonus = 150.f;
			R.StaminaPerHit = 6.f;
			R.CooldownRefundPerHit = 0.5f;
			L.Add(R);
		}
		{
			// A war cry becomes a shield wall you can plan a fight around.
			FBabelSkillRune R = Make("ShieldHymn", LOCTEXT("ShieldHymn", "Shield Hymn"),
				LOCTEXT("ShieldHymnD", "The buff lasts 3s longer, adds +20 Armor, Poise and Ward, hyper armor, and heals 10 on cast."));
			R.BuffDurationBonus = 3.f;
			R.BuffDefense = 20.f;
			R.bBuffHyperArmor = true;
			R.HealOnCast = 10.f;
			L.Add(R);
		}
		{
			// Fewer, bigger: the one cast that decides a room.
			FBabelSkillRune R = Make("Cataclysm", LOCTEXT("Cataclysm", "Cataclysm"),
				LOCTEXT("CataclysmD", "+40% area, +4 damage, +20 poise damage, +3s cooldown. One cast, one room."));
			R.AreaScale = 1.4f;
			R.BonusDamage = 4;
			R.PoiseDamageBonus = 20.f;
			R.CooldownDelta = 3.f;
			L.Add(R);
		}
		{
			// Better aim, not more bullets: one extra projectile at most, and they seek.
			FBabelSkillRune R = Make("Seekers", LOCTEXT("Seekers", "Seekers"),
				LOCTEXT("SeekersD", "One more projectile and they all curve toward the target. Every one counts."));
			R.CountBonus = 1;
			R.HomingRate = 4.f;
			L.Add(R);
		}
		return L;
	}
}

namespace BabelMasteries
{
	const TArray<FBabelSkillRune>& All()
	{
		static const TArray<FBabelSkillRune> List = BuildAll();
		return List;
	}

	const FBabelSkillRune* Find(FName Id)
	{
		return Id.IsNone() ? nullptr : All().FindByPredicate([Id](const FBabelSkillRune& R) { return R.Id == Id; });
	}

	bool Fits(const FBabelSkillRune& Mastery, const FBabelWeaponArt& M)
	{
		const FName Id = Mastery.Id;
		if (Id == TEXT("TwinCast"))
		{
			return Hits(M) && !M.bEcho && IsAny(M, { K::Burst, K::Wave, K::Thrust, K::Volley, K::Nova, K::Leap });
		}
		if (Id == TEXT("Quickened"))
		{
			return M.Cooldown >= 5.f; // a 3s skill has nothing to give
		}
		if (Id == TEXT("GravityWell"))
		{
			return Hits(M) && IsAny(M, { K::Burst, K::Nova, K::Leap, K::Zone, K::Blink });
		}
		if (Id == TEXT("Bloodbound"))
		{
			return Hits(M) && M.HealPerHit <= 0.f;
		}
		if (Id == TEXT("Unstoppable"))
		{
			return !M.bHyperArmor && IsAny(M, { K::Thrust, K::Dash, K::Leap, K::Wave });
		}
		if (Id == TEXT("Windborne"))
		{
			return IsAny(M, { K::Dash, K::Leap, K::Blink });
		}
		if (Id == TEXT("ShieldHymn"))
		{
			return M.Kind == K::Warcry || M.Buff.HasDuration();
		}
		if (Id == TEXT("Cataclysm"))
		{
			return Hits(M) && IsAny(M, { K::Burst, K::Wave, K::Nova, K::Leap, K::Zone });
		}
		if (Id == TEXT("Seekers"))
		{
			return M.Kind == K::Volley && M.Count + Mastery.CountBonus <= MaxVolleyCount;
		}
		return false;
	}

	TArray<FName> OptionsFor(const FBabelLearnedSkill& Learned)
	{
		FBabelLearnedSkill Bare = Learned;
		Bare.Mastery = NAME_None;
		FBabelWeaponArt Move;
		TArray<FName> Fit;
		if (!BabelSkills::BuildMove(Bare, Move))
		{
			return Fit;
		}
		for (const FBabelSkillRune& M : All())
		{
			if (Fits(M, Move))
			{
				Fit.Add(M.Id);
			}
		}
		if (Fit.Num() <= OfferCount)
		{
			return Fit;
		}
		// Stable per skill and rune: the same skill always offers the same three, so it can be planned for.
		const uint32 Seed = HashCombine(GetTypeHash(Learned.Id), GetTypeHash(Learned.Rune));
		const int32 Start = int32(Seed % uint32(Fit.Num()));
		TArray<FName> Picks;
		for (int32 i = 0; i < OfferCount; ++i)
		{
			Picks.Add(Fit[(Start + i) % Fit.Num()]);
		}
		return Picks;
	}

	bool NeedsMastery(const FBabelLearnedSkill& Learned)
	{
		return Learned.Rank >= MasteryRank && Learned.Mastery.IsNone() && OptionsFor(Learned).Num() > 0;
	}

	FString NameOf(const FBabelLearnedSkill& Learned)
	{
		const FBabelSkillRune* M = Find(Learned.Mastery);
		return M ? M->Name.ToString() : FString();
	}
}

#undef LOCTEXT_NAMESPACE
