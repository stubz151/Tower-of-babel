#include "Magic/BabelImbues.h"

#define LOCTEXT_NAMESPACE "BabelImbues"

namespace
{
	using EL = EBabelSpellElement;
	using I = EBabelImbue;
	using SL = EBabelImbueSlot;

	TArray<FBabelImbueDef> BuildImbues()
	{
		TArray<FBabelImbueDef> L;
		auto Add = [&L](I Id, FName Name, const FText& Text, const FText& Desc, SL Slot, EL Element, float R1, float R2, float R3)
		{
			FBabelImbueDef& D = L.AddDefaulted_GetRef();
			D.Imbue = Id;
			D.Id = Name;
			D.Name = Text;
			D.Description = Desc;
			D.Slot = Slot;
			D.Element = Element;
			D.Values[0] = R1;
			D.Values[1] = R2;
			D.Values[2] = R3;
		};
		Add(I::EmberEdge, "EmberEdge", LOCTEXT("EmberEdge", "Ember Edge"),
			LOCTEXT("EmberEdgeD", "Every 3rd light hit flares for +{0} fire and leaves the body Kindled."), SL::Light, EL::Ash, 4.f, 7.f, 10.f);
		Add(I::RimeEdge, "RimeEdge", LOCTEXT("RimeEdge", "Rime Edge"),
			LOCTEXT("RimeEdgeD", "Light hits chill. Every 3rd deals +{0} and leaves the body Frosted."), SL::Light, EL::Hush, 3.f, 5.f, 7.f);
		Add(I::Galecut, "Galecut", LOCTEXT("Galecut", "Galecut"),
			LOCTEXT("GalecutD", "Every 3rd light hit throws a wind slash down a lane ahead for {0}, leaving everything in it Stirred."), SL::Light, EL::Gale, 5.f, 8.f, 11.f);
		Add(I::Stormthread, "Stormthread", LOCTEXT("Stormthread", "Stormthread"),
			LOCTEXT("StormthreadD", "Every 4th light hit arcs to {0} enemies nearby for a share of the hit."), SL::Light, EL::None, 2.f, 3.f, 4.f);
		Add(I::KilnHammer, "KilnHammer", LOCTEXT("KilnHammer", "Kiln Hammer"),
			LOCTEXT("KilnHammerD", "Heavy hits erupt in a ring of fire around the body for {0}, burning and Kindling all of it."), SL::Heavy, EL::Ash, 6.f, 10.f, 14.f);
		Add(I::GlacierFall, "GlacierFall", LOCTEXT("GlacierFall", "Glacier Fall"),
			LOCTEXT("GlacierFallD", "Heavy hits on a chilled body deal +{0}% and freeze it for a moment."), SL::Heavy, EL::Hush, 30.f, 45.f, 60.f);
		Add(I::Thunderhead, "Thunderhead", LOCTEXT("Thunderhead", "Thunderhead"),
			LOCTEXT("ThunderheadD", "Heavy hits call lightning onto the target a beat later: a circle for {0} crushing that leaves it Stirred."), SL::Heavy, EL::Gale, 8.f, 12.f, 16.f);
		Add(I::Sunderweight, "Sunderweight", LOCTEXT("Sunderweight", "Sunderweight"),
			LOCTEXT("SunderweightD", "Heavy hits sunder {0} stacks: everything hits it harder after."), SL::Heavy, EL::None, 2.f, 3.f, 4.f);
		Add(I::CinderTrail, "CinderTrail", LOCTEXT("CinderTrail", "Cinder Trail"),
			LOCTEXT("CinderTrailD", "Dash strikes leave the ground under the target burning for {0}s. Kindled."), SL::Dash, EL::Ash, 2.f, 3.f, 4.f);
		Add(I::MistCut, "MistCut", LOCTEXT("MistCut", "Mist Cut"),
			LOCTEXT("MistCutD", "Dash strikes chill {0} stacks, leave the body Frosted and give a dash back (every 3s)."), SL::Dash, EL::Hush, 1.f, 2.f, 3.f);
		Add(I::Tailcut, "Tailcut", LOCTEXT("Tailcut", "Tailcut"),
			LOCTEXT("TailcutD", "Dash strikes deal +{0}%, throw the body back and leave it Stirred."), SL::Dash, EL::Gale, 20.f, 35.f, 50.f);
		Add(I::Wordsworn, "Wordsworn", LOCTEXT("Wordsworn", "Wordsworn Steel"),
			LOCTEXT("WordswornD", "Speaking a word charges your next {0} weapon hits with it: +6 of its element and its residue, so the blade sets up the next word."), SL::Rite, EL::None, 2.f, 3.f, 4.f);
		Add(I::SteelCadence, "SteelCadence", LOCTEXT("SteelCadence", "Steel Cadence"),
			LOCTEXT("SteelCadenceD", "Every weapon hit takes {0}s off every word's cooldown."), SL::Rite, EL::None, 0.25f, 0.4f, 0.55f);
		Add(I::ResonantSteel, "ResonantSteel", LOCTEXT("ResonantSteel", "Resonant Steel"),
			LOCTEXT("ResonantSteelD", "A weapon hit on a body carrying residue sets off its reaction at {0}% strength."), SL::Rite, EL::None, 50.f, 75.f, 100.f);
		return L;
	}

	FBabelAttack ProcHit(const FText& Name, int32 Damage, EBabelDamageType Type, float Poise, float Knockback, EL Element)
	{
		FBabelAttack Hit;
		Hit.DisplayName = Name;
		Hit.BaseDamage = Damage;
		Hit.DiceCount = 0;
		Hit.DiceSides = 4;
		Hit.DamageType = Type;
		Hit.ScalingStat = EBabelStat::Intelligence;
		Hit.PoiseDamage = Poise;
		Hit.Knockback = Knockback;
		Hit.bIsSkill = true;      // procs never proc again
		Hit.bUnparryable = true;
		Hit.SpellElement = static_cast<uint8>(Element);
		return Hit;
	}
}

int32 FBabelImbueLoadout::RankOf(EBabelImbue Imbue) const
{
	for (int32 i = 0; i < static_cast<int32>(EBabelImbueSlot::Count); ++i)
	{
		if (Slots[i] == Imbue)
		{
			return Ranks[i];
		}
	}
	return 0;
}

namespace BabelImbues
{
	const TArray<FBabelImbueDef>& Imbues()
	{
		static const TArray<FBabelImbueDef> L = BuildImbues();
		return L;
	}

	const FBabelImbueDef* Find(EBabelImbue Imbue)
	{
		return Imbues().FindByPredicate([Imbue](const FBabelImbueDef& D) { return D.Imbue == Imbue; });
	}

	const FBabelImbueDef* FindById(FName Id)
	{
		return Imbues().FindByPredicate([Id](const FBabelImbueDef& D) { return D.Id == Id; });
	}

	float Value(EBabelImbue Imbue, int32 Rank)
	{
		const FBabelImbueDef* D = Find(Imbue);
		return D && Rank >= 1 ? D->Values[FMath::Clamp(Rank, 1, MaxRank) - 1] : 0.f;
	}

	FString Describe(EBabelImbue Imbue, int32 Rank)
	{
		const FBabelImbueDef* D = Find(Imbue);
		if (!D)
		{
			return FString();
		}
		const float V = Value(Imbue, FMath::Max(1, Rank));
		const FString Num = FMath::IsNearlyEqual(V, FMath::RoundToFloat(V)) ? FString::Printf(TEXT("%d"), FMath::RoundToInt(V)) : FString::Printf(TEXT("%.2g"), V);
		return FText::Format(D->Description, FText::FromString(Num)).ToString();
	}

	FString SlotName(EBabelImbueSlot Slot)
	{
		switch (Slot)
		{
		case SL::Light: return TEXT("Light");
		case SL::Heavy: return TEXT("Heavy");
		case SL::Dash: return TEXT("Dash strike");
		case SL::Rite: return TEXT("Rite");
		default: return FString();
		}
	}

	EBabelImbueSlot KindOf(const FBabelAttack& Attack)
	{
		return Attack.bDashStrike ? SL::Dash : (Attack.bIsHeavy ? SL::Heavy : SL::Light);
	}

	void OnWordCast(const FBabelImbueLoadout& Loadout, FBabelImbueState& State, EBabelSpellElement Element)
	{
		const int32 Rank = Loadout.RankOf(I::Wordsworn);
		if (Rank > 0)
		{
			State.WordswornCharges = FMath::RoundToInt(Value(I::Wordsworn, Rank));
			// Firstword charges with no single element: the hits still hit harder, and leave no residue.
			State.WordswornElement = Element;
		}
	}

	FBabelImbueProc Evaluate(const FBabelImbueLoadout& Loadout, FBabelImbueState& State, const FBabelImbueHit& Hit)
	{
		FBabelImbueProc P;
		const float IntScale = 1.f + 0.05f * FMath::Max(0, Hit.IntModifier);
		auto Scaled = [IntScale](float V) { return FMath::Max(1, FMath::RoundToInt(V * IntScale)); };
		++State.WeaponHits;

		const EBabelImbue Slotted = Loadout.In(Hit.Kind);
		const int32 Rank = Loadout.RankIn(Hit.Kind);
		const float V = Value(Slotted, Rank);

		if (Hit.Kind == SL::Light)
		{
			++State.LightHits;
			const bool bThird = State.LightHits % 3 == 0;
			switch (Slotted)
			{
			case I::EmberEdge:
				if (bThird)
				{
					P.BonusDamage += Scaled(V);
					P.Residue = EL::Ash;
					P.Notes.Add(TEXT("ember edge"));
				}
				break;
			case I::RimeEdge:
				P.Status = EBabelStatus::Chill;
				P.StatusStacks = 1;
				P.Notes.Add(TEXT("rime"));
				if (bThird)
				{
					P.BonusDamage += Scaled(V);
					P.Residue = EL::Hush;
				}
				break;
			case I::Galecut:
				if (bThird)
				{
					P.Area.bSet = true;
					P.Area.bAtVictim = false;
					P.Area.Shape.Shape = EBabelTelegraphShape::Line;
					P.Area.Shape.Length = 500.f;
					P.Area.Shape.Width = 110.f;
					P.Area.Delay = 0.08f;
					P.Area.Hit = ProcHit(LOCTEXT("GalecutHit", "Galecut"), Scaled(V), EBabelDamageType::Physical, 10.f, 250.f, EL::Gale);
					P.Notes.Add(TEXT("galecut"));
				}
				break;
			case I::Stormthread:
				if (State.LightHits % 4 == 0)
				{
					P.ChainTargets = FMath::RoundToInt(V);
					P.ChainDamage = Scaled(5.f);
					P.ChainRadius = 450.f;
					P.Notes.Add(TEXT("stormthread"));
				}
				break;
			default:
				break;
			}
		}
		else if (Hit.Kind == SL::Heavy)
		{
			switch (Slotted)
			{
			case I::KilnHammer:
				P.Area.bSet = true;
				P.Area.Shape.Shape = EBabelTelegraphShape::Circle;
				P.Area.Shape.Radius = 220.f;
				P.Area.Delay = 0.15f;
				P.Area.Hit = ProcHit(LOCTEXT("KilnHammerHit", "Kiln Hammer"), Scaled(V), EBabelDamageType::Mystical, 15.f, 150.f, EL::Ash);
				P.Area.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 1);
				P.Notes.Add(TEXT("kiln hammer"));
				break;
			case I::GlacierFall:
				if (Hit.bVictimChilled || Hit.VictimResidue == EL::Hush)
				{
					P.DamageScale *= 1.f + V / 100.f;
					P.FreezeSeconds = 0.8f;
					P.Notes.Add(TEXT("glacier fall"));
				}
				break;
			case I::Thunderhead:
				P.Area.bSet = true;
				P.Area.Shape.Shape = EBabelTelegraphShape::Circle;
				P.Area.Shape.Radius = 170.f;
				P.Area.Delay = 0.5f;
				P.Area.Hit = ProcHit(LOCTEXT("ThunderheadHit", "Thunderhead"), Scaled(V), EBabelDamageType::Crushing, 30.f, 100.f, EL::Gale);
				P.Notes.Add(TEXT("thunderhead"));
				break;
			case I::Sunderweight:
				P.Status = EBabelStatus::Sunder;
				P.StatusStacks = FMath::RoundToInt(V);
				P.BonusPoise = 0.5f; // as a share of the hit's own poise damage
				P.Notes.Add(TEXT("sunderweight"));
				break;
			default:
				break;
			}
		}
		else if (Hit.Kind == SL::Dash)
		{
			switch (Slotted)
			{
			case I::CinderTrail:
				P.Area.bSet = true;
				P.Area.Shape.Shape = EBabelTelegraphShape::Circle;
				P.Area.Shape.Radius = 180.f;
				P.Area.Delay = 0.1f;
				P.Area.Linger = V;
				P.Area.Hit = ProcHit(LOCTEXT("CinderTrailHit", "Cinder Trail"), Scaled(3.f), EBabelDamageType::Mystical, 5.f, 0.f, EL::Ash);
				P.Area.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 1);
				P.Notes.Add(TEXT("cinder trail"));
				break;
			case I::MistCut:
				P.Status = EBabelStatus::Chill;
				P.StatusStacks = FMath::RoundToInt(V);
				P.Residue = EL::Hush;
				P.Notes.Add(TEXT("mist cut"));
				if (Hit.Now - State.LastMistCut >= MistCutCooldown)
				{
					State.LastMistCut = Hit.Now;
					P.bRefundDash = true;
				}
				break;
			case I::Tailcut:
				P.DamageScale *= 1.f + V / 100.f;
				P.Knockback = 600.f;
				P.Residue = EL::Gale;
				P.Notes.Add(TEXT("tailcut"));
				break;
			default:
				break;
			}
		}

		// The Rite applies to every weapon hit.
		const EBabelImbue Rite = Loadout.In(SL::Rite);
		const float RiteValue = Value(Rite, Loadout.RankIn(SL::Rite));
		switch (Rite)
		{
		case I::Wordsworn:
			if (State.WordswornCharges > 0)
			{
				--State.WordswornCharges;
				P.BonusDamage += Scaled(6.f);
				if (State.WordswornElement != EL::Unity && State.WordswornElement != EL::None)
				{
					P.Residue = State.WordswornElement;
				}
				P.Notes.Add(TEXT("wordsworn"));
			}
			break;
		case I::SteelCadence:
			P.WordCooldownRefund = RiteValue;
			break;
		case I::ResonantSteel:
			if (Hit.VictimResidue != EL::None && Hit.VictimResidue != EL::Unity)
			{
				P.ResonanceScale = RiteValue / 100.f;
				P.Notes.Add(TEXT("resonance"));
			}
			break;
		default:
			break;
		}
		return P;
	}

	bool Equip(FBabelImbueLoadout& Loadout, EBabelImbue Imbue)
	{
		const FBabelImbueDef* D = Find(Imbue);
		if (!D)
		{
			return false;
		}
		const int32 S = static_cast<int32>(D->Slot);
		if (Loadout.Slots[S] == Imbue)
		{
			if (Loadout.Ranks[S] >= MaxRank)
			{
				return false;
			}
			++Loadout.Ranks[S];
			return true;
		}
		Loadout.Slots[S] = Imbue;
		Loadout.Ranks[S] = 1;
		return true;
	}
}

#undef LOCTEXT_NAMESPACE
