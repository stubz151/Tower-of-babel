#include "Combat/BabelDiscipline.h"
#include "Combat/BabelCombo.h"

#define LOCTEXT_NAMESPACE "BabelDiscipline"

namespace
{
	int32 R3(int32 Rank) { return FMath::Clamp(Rank, 1, BabelDiscipline::MaxRank) - 1; }

	template <typename T>
	T Pick3(int32 Rank, T A, T B, T C)
	{
		const T Values[3] = { A, B, C };
		return Values[R3(Rank)];
	}

	FString Pct(float Share) { return FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Share * 100.f)); }
}

void FBabelDisciplineLoadout::LearnForm(EBabelForm InForm)
{
	if (InForm == EBabelForm::None)
	{
		return;
	}
	if (Form == InForm)
	{
		FormRank = FMath::Min(BabelDiscipline::MaxRank, FormRank + 1);
		return;
	}
	Form = InForm;
	FormRank = 1;
}

void FBabelDisciplineLoadout::LearnTechnique(EBabelTechnique InTechnique)
{
	if (InTechnique == EBabelTechnique::None)
	{
		return;
	}
	if (Technique == InTechnique)
	{
		TechniqueRank = FMath::Min(BabelDiscipline::MaxRank, TechniqueRank + 1);
		return;
	}
	Technique = InTechnique;
	TechniqueRank = 1;
}

namespace BabelDiscipline
{
	const TArray<FBabelFormDef>& Forms()
	{
		static const TArray<FBabelFormDef> List = []
		{
			TArray<FBabelFormDef> L;
			auto Add = [&L](EBabelForm F, const TCHAR* Id, FText Name, FText Desc, FLinearColor Color)
			{
				FBabelFormDef D;
				D.Form = F;
				D.Id = FName(Id);
				D.Name = Name;
				D.Description = Desc;
				D.Color = Color;
				L.Add(D);
			};
			Add(EBabelForm::Riverhand, TEXT("Riverhand"), LOCTEXT("RiverName", "Riverhand"),
				LOCTEXT("RiverDesc", "Your chain's last blow is three quick strikes, then it flows on: you glide to {0} more enemies nearby and strike each."),
				FLinearColor(0.45f, 0.75f, 1.f));
			Add(EBabelForm::Bellpalm, TEXT("Bellpalm"), LOCTEXT("BellName", "Bellpalm"),
				LOCTEXT("BellDesc", "Your chain's last blow is a crushing palm that rings: a wave rolls {0} out from the one you hit, striking everyone else."),
				FLinearColor(0.95f, 0.8f, 0.45f));
			Add(EBabelForm::KestrelKnee, TEXT("KestrelKnee"), LOCTEXT("KestrelName", "Kestrel Knee"),
				LOCTEXT("KestrelDesc", "Your chain's last blow is a flying knee that crosses {0}, staggers hard, and hands a dash back when it lands."),
				FLinearColor(0.7f, 1.f, 0.75f));
			Add(EBabelForm::Emberstep, TEXT("Emberstep"), LOCTEXT("EmberName", "Emberstep"),
				LOCTEXT("EmberDesc", "Your chain's last blow sets the target alight ({0}) and the fire jumps to every enemy standing close to it."),
				FLinearColor(1.f, 0.5f, 0.2f));
			return L;
		}();
		return List;
	}

	const TArray<FBabelTechniqueDef>& Techniques()
	{
		static const TArray<FBabelTechniqueDef> List = []
		{
			TArray<FBabelTechniqueDef> L;
			auto Add = [&L](EBabelTechnique T, const TCHAR* Id, FText Name, FText Desc, float Cost, FLinearColor Color)
			{
				FBabelTechniqueDef D;
				D.Technique = T;
				D.Id = FName(Id);
				D.Name = Name;
				D.Description = Desc;
				D.Cost = Cost;
				D.Color = Color;
				L.Add(D);
			};
			Add(EBabelTechnique::HundredStrides, TEXT("HundredStrides"), LOCTEXT("StridesName", "Hundred Strides"),
				LOCTEXT("StridesDesc", "Blink between up to {0} enemies, striking each twice. Nothing touches you while you move."),
				60.f, FLinearColor(0.55f, 0.85f, 1.f));
			Add(EBabelTechnique::TollingPalm, TEXT("TollingPalm"), LOCTEXT("TollName", "Tolling Palm"),
				LOCTEXT("TollDesc", "A palm strike that marks the body. For 4 seconds it stores {0} of the damage you deal it, then rings it all back out. If the toll kills, your breath comes back."),
				35.f, FLinearColor(0.95f, 0.75f, 0.35f));
			Add(EBabelTechnique::StillMountain, TEXT("StillMountain"), LOCTEXT("StillName", "Still Mountain"),
				LOCTEXT("StillDesc", "Stand still for {0}. The first blow that reaches you is turned aside, its owner is staggered, and you answer with a crushing counter. Nothing comes: half the breath back."),
				30.f, FLinearColor(0.75f, 0.7f, 0.6f));
			Add(EBabelTechnique::FallingLantern, TEXT("FallingLantern"), LOCTEXT("LanternName", "Falling Lantern"),
				LOCTEXT("LanternDesc", "Leap at the enemy you're aiming at and come down as a pillar of light {0} across. Untouchable in the air."),
				50.f, FLinearColor(1.f, 0.92f, 0.6f));
			return L;
		}();
		return List;
	}

	const TArray<FBabelVowDef>& Vows()
	{
		static const TArray<FBabelVowDef> List = []
		{
			TArray<FBabelVowDef> L;
			auto Add = [&L](EBabelVow V, const TCHAR* Id, FText Name, FText Desc, FLinearColor Color)
			{
				FBabelVowDef D;
				D.Vow = V;
				D.Id = FName(Id);
				D.Name = Name;
				D.Description = Desc;
				D.Color = Color;
				L.Add(D);
			};
			Add(EBabelVow::LongRoad, TEXT("LongRoad"), LOCTEXT("RoadName", "Vow of the Long Road"),
				LOCTEXT("RoadDesc", "10% faster on your feet. 20% with half your breath or more."), FLinearColor(0.6f, 0.95f, 0.8f));
			Add(EBabelVow::Unmoved, TEXT("Unmoved"), LOCTEXT("UnmovedName", "Vow of the Unmoved"),
				LOCTEXT("UnmovedDesc", "Take 12% less damage. 25% less at full breath."), FLinearColor(0.75f, 0.72f, 0.65f));
			Add(EBabelVow::Coal, TEXT("Coal"), LOCTEXT("CoalName", "Vow of the Coal"),
				LOCTEXT("CoalDesc", "With half your breath or more, every light blow burns."), FLinearColor(1.f, 0.45f, 0.2f));
			Add(EBabelVow::OpenEye, TEXT("OpenEye"), LOCTEXT("EyeName", "Vow of the Open Eye"),
				LOCTEXT("EyeDesc", "Breath comes 50% quicker and techniques cost 10 less."), FLinearColor(0.85f, 0.85f, 1.f));
			return L;
		}();
		return List;
	}

	const FBabelFormDef* Find(EBabelForm Form)
	{
		return Forms().FindByPredicate([Form](const FBabelFormDef& D) { return D.Form == Form; });
	}

	const FBabelTechniqueDef* Find(EBabelTechnique Technique)
	{
		return Techniques().FindByPredicate([Technique](const FBabelTechniqueDef& D) { return D.Technique == Technique; });
	}

	const FBabelVowDef* Find(EBabelVow Vow)
	{
		return Vows().FindByPredicate([Vow](const FBabelVowDef& D) { return D.Vow == Vow; });
	}

	// ---- Breath ----

	float BreathFor(const FBabelBreathGain& Gain)
	{
		if (Gain.TargetsHit <= 0)
		{
			return 0.f;
		}
		float Breath = 6.f + 2.f * (FMath::Min(Gain.TargetsHit, 4) - 1);
		if (Gain.bFinisher)
		{
			Breath *= 2.f;
		}
		if (Gain.bHeavy)
		{
			Breath += 2.f;
		}
		if (Gain.bKilled)
		{
			Breath += 5.f;
		}
		return Breath;
	}

	float BreathScale(EBabelVow Vow)
	{
		return Vow == EBabelVow::OpenEye ? 1.5f : 1.f;
	}

	float TechniqueCost(EBabelTechnique Technique, EBabelVow Vow)
	{
		const FBabelTechniqueDef* Def = Find(Technique);
		const float Base = Def ? Def->Cost : 0.f;
		return FMath::Max(0.f, Base - (Vow == EBabelVow::OpenEye ? 10.f : 0.f));
	}

	float WalkScale(EBabelVow Vow, float Breath)
	{
		if (Vow != EBabelVow::LongRoad)
		{
			return 1.f;
		}
		return Breath >= VowThreshold ? 1.2f : 1.1f;
	}

	float IncomingScale(EBabelVow Vow, float Breath)
	{
		if (Vow != EBabelVow::Unmoved)
		{
			return 1.f;
		}
		return Breath >= MaxBreath ? 0.75f : 0.88f;
	}

	int32 CoalStacks(EBabelVow Vow, float Breath, bool bLightSwing)
	{
		return Vow == EBabelVow::Coal && bLightSwing && Breath >= VowThreshold ? 1 : 0;
	}

	// ---- Rank numbers ----

	int32 RiverhandJumps(int32 Rank) { return Pick3(Rank, 1, 2, 3); }
	float BellpalmRadius(int32 Rank) { return Pick3(Rank, 260.f, 300.f, 340.f); }
	float BellpalmShare(int32 Rank) { return Pick3(Rank, 0.5f, 0.65f, 0.8f); }
	float KestrelReach(int32 Rank) { return Pick3(Rank, 320.f, 380.f, 440.f); }
	int32 KestrelDashRefund(int32 Rank) { return Pick3(Rank, 1, 1, 2); }
	int32 EmberstepStacks(int32 Rank) { return Pick3(Rank, 2, 3, 4); }
	float EmberstepSpread(int32 Rank) { return Pick3(Rank, 220.f, 260.f, 300.f); }

	int32 StridesTargets(int32 Rank) { return Pick3(Rank, 4, 5, 6); }
	float StridesShare(int32 Rank) { return Pick3(Rank, 0.6f, 0.7f, 0.8f); }
	float TollShare(int32 Rank) { return Pick3(Rank, 0.3f, 0.4f, 0.5f); }
	float StillSeconds(int32 Rank) { return Pick3(Rank, 0.9f, 1.f, 1.1f); }
	bool StillTurnsSlams(int32 Rank) { return Rank >= MaxRank; }
	float LanternRadius(int32 Rank) { return Pick3(Rank, 260.f, 300.f, 340.f); }

	FString FormValue(EBabelForm Form, int32 Rank)
	{
		switch (Form)
		{
		case EBabelForm::Riverhand:   return FString::FromInt(RiverhandJumps(Rank));
		case EBabelForm::Bellpalm:    return FString::Printf(TEXT("%d cm (%s)"), FMath::RoundToInt(BellpalmRadius(Rank)), *Pct(BellpalmShare(Rank)));
		case EBabelForm::KestrelKnee: return FString::Printf(TEXT("%d cm"), FMath::RoundToInt(KestrelReach(Rank)));
		case EBabelForm::Emberstep:   return FString::Printf(TEXT("%d burn"), EmberstepStacks(Rank));
		default:                      return FString();
		}
	}

	FString TechniqueValue(EBabelTechnique Technique, int32 Rank)
	{
		switch (Technique)
		{
		case EBabelTechnique::HundredStrides: return FString::FromInt(StridesTargets(Rank));
		case EBabelTechnique::TollingPalm:    return Pct(TollShare(Rank));
		case EBabelTechnique::StillMountain:  return FString::Printf(TEXT("%.1fs%s"), StillSeconds(Rank), StillTurnsSlams(Rank) ? TEXT(" (even slams)") : TEXT(""));
		case EBabelTechnique::FallingLantern: return FString::Printf(TEXT("%d cm"), FMath::RoundToInt(LanternRadius(Rank) * 2.f));
		default:                              return FString();
		}
	}

	FString DescribeForm(EBabelForm Form, int32 Rank)
	{
		const FBabelFormDef* Def = Find(Form);
		return Def ? FText::Format(Def->Description, FText::FromString(FormValue(Form, Rank))).ToString() : FString();
	}

	FString DescribeTechnique(EBabelTechnique Technique, int32 Rank)
	{
		const FBabelTechniqueDef* Def = Find(Technique);
		return Def ? FText::Format(Def->Description, FText::FromString(TechniqueValue(Technique, Rank))).ToString() : FString();
	}

	// ---- Attacks ----

	void ShapeFinisher(FBabelAttack& Attack, EBabelForm Form, int32 Rank)
	{
		const FBabelFormDef* Def = Find(Form);
		if (!Def)
		{
			return;
		}
		Attack.bFormFinisher = true;
		Attack.DisplayName = Def->Name;
		switch (Form)
		{
		case EBabelForm::Riverhand:
			Attack.HitsPerSwing = 3;
			Attack.BaseDamage = FMath::Max(1, FMath::RoundToInt(Attack.BaseDamage * 0.55f));
			Attack.PoiseDamage *= 0.6f;
			Attack.ArcDegrees = FMath::Max(Attack.ArcDegrees, 70.f);
			break;
		case EBabelForm::Bellpalm:
			Attack.DamageType = EBabelDamageType::Crushing;
			Attack.BaseDamage = FMath::RoundToInt(Attack.BaseDamage * 1.2f);
			Attack.PoiseDamage *= 1.6f;
			Attack.Knockback = FMath::Max(Attack.Knockback, 320.f);
			Attack.Windup *= 1.1f;
			break;
		case EBabelForm::KestrelKnee:
			Attack.LungeDistance = KestrelReach(Rank);
			Attack.Range += 40.f;
			Attack.PoiseDamage *= 2.f;
			Attack.Knockback = FMath::Max(Attack.Knockback, 260.f);
			Attack.bDashStrike = true;
			break;
		case EBabelForm::Emberstep:
			Attack.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, EmberstepStacks(Rank));
			Attack.BaseDamage = FMath::RoundToInt(Attack.BaseDamage * 1.1f);
			break;
		default:
			break;
		}
	}

	FBabelAttack MakeStrideStrike(const FBabelAttack& Base, int32 Rank)
	{
		FBabelAttack A = Base;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Technique);
		A.DisplayName = LOCTEXT("StrideHit", "Hundred Strides");
		A.BaseDamage = FMath::Max(1, FMath::RoundToInt(Base.BaseDamage * StridesShare(Rank)));
		A.bIsSkill = true;
		A.bUnblockable = false;
		A.PoiseDamage = Base.PoiseDamage * 0.8f;
		A.Knockback = 60.f;
		A.Montage = nullptr;
		return A;
	}

	FBabelAttack MakePalm(const FBabelAttack& Base)
	{
		FBabelAttack A = Base;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Technique);
		A.DisplayName = LOCTEXT("PalmHit", "Tolling Palm");
		A.DamageType = EBabelDamageType::Crushing;
		A.bIsSkill = true;
		A.PoiseDamage = Base.PoiseDamage * 1.4f;
		A.Knockback = 120.f;
		A.Montage = nullptr;
		return A;
	}

	FBabelAttack MakeToll(int32 Stored)
	{
		FBabelAttack A;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Technique);
		A.DisplayName = LOCTEXT("TollRing", "The Toll");
		A.BaseDamage = FMath::Max(0, Stored);
		A.DiceCount = 1;
		A.DiceSides = 4;
		A.DamageType = EBabelDamageType::Crushing;
		A.ScalingStat = EBabelStat::Strength;
		A.StaminaCost = 0.f;
		A.PoiseDamage = 45.f;
		A.Knockback = 220.f;
		A.bIsSkill = true;
		A.bUnblockable = true;
		A.bUnparryable = true;
		return A;
	}

	FBabelAttack MakeCounter(const FBabelAttack& Base)
	{
		FBabelAttack A = Base;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Technique);
		A.DisplayName = LOCTEXT("Counter", "Still Mountain");
		A.BaseDamage = FMath::RoundToInt(Base.BaseDamage * 2.f);
		A.DamageType = EBabelDamageType::Crushing;
		A.PoiseDamage = FMath::Max(80.f, Base.PoiseDamage * 2.5f);
		A.Knockback = 300.f;
		A.bIsSkill = true;
		A.bUnblockable = true;
		A.bUnparryable = true;
		A.Montage = nullptr;
		return A;
	}

	FBabelAttack MakeLantern(const FBabelAttack& Base, int32 Rank)
	{
		FBabelAttack A;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Technique);
		A.DisplayName = LOCTEXT("Lantern", "Falling Lantern");
		A.BaseDamage = FMath::RoundToInt(Base.BaseDamage * 1.6f);
		A.DiceCount = 2;
		A.DiceSides = 6;
		A.DamageType = EBabelDamageType::Mystical;
		A.ScalingStat = EBabelStat::Intelligence;
		A.StaminaCost = 0.f;
		A.PoiseDamage = 55.f + 10.f * (FMath::Clamp(Rank, 1, MaxRank) - 1);
		A.Knockback = 340.f;
		A.bIsSkill = true;
		A.bUnparryable = true;
		return A;
	}

	FBabelAttack MakeBellWave(const FBabelAttack& Finisher, int32 Rank)
	{
		FBabelAttack A = Finisher;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Finisher);
		A.DisplayName = LOCTEXT("BellWave", "Bellpalm wave");
		A.BaseDamage = FMath::Max(1, FMath::RoundToInt(Finisher.BaseDamage * BellpalmShare(Rank)));
		A.DamageType = EBabelDamageType::Crushing;
		A.bFormFinisher = false;
		A.bIsSkill = true;
		A.bUnparryable = true;
		A.HitsPerSwing = 1;
		A.Knockback = 380.f;
		A.Montage = nullptr;
		return A;
	}

	FBabelAttack MakeRiverStrike(const FBabelAttack& Base)
	{
		FBabelAttack A = Base;
		A.ComboLink = static_cast<uint8>(EBabelComboLink::Finisher);
		A.DisplayName = LOCTEXT("RiverStrike", "Riverhand");
		A.bFormFinisher = false;
		A.bIsSkill = true;
		A.HitsPerSwing = 1;
		A.Knockback = 90.f;
		A.Montage = nullptr;
		return A;
	}

	FBabelCastPose TechniquePose(EBabelTechnique Technique, float Alpha)
	{
		FBabelCastPose P;
		const float A = FMath::Clamp(Alpha, 0.f, 1.f);
		switch (Technique)
		{
		case EBabelTechnique::StillMountain:
			// Sunk hips, the lead palm open toward the threat, the rear hand guarding the chest.
			P.Lean = -0.1f;
			P.Crouch = 0.7f;
			P.ArmRaise = 0.35f;
			P.Reach = 0.6f;
			P.BothHands = 1.f;
			P.Stretch = -0.15f;
			break;
		case EBabelTechnique::FallingLantern:
			// Knees tucked on the way up, then the whole body drives down onto the landing.
			P.Lean = FMath::Lerp(0.1f, 0.9f, A);
			P.Crouch = FMath::Lerp(0.8f, 0.95f, A);
			P.ArmRaise = FMath::Lerp(1.f, 0.2f, A);
			P.BothHands = 1.f;
			P.Stretch = FMath::Lerp(0.3f, -0.5f, A);
			break;
		case EBabelTechnique::HundredStrides:
			// Long and low, the striking hand always out in front.
			P.Lean = 0.6f;
			P.Twist = FMath::Sin(A * PI * 6.f) * 0.6f;
			P.Crouch = 0.4f;
			P.Reach = 1.f;
			P.Stretch = 0.3f;
			break;
		case EBabelTechnique::TollingPalm:
			P.Lean = 0.4f;
			P.Reach = 1.f;
			P.Crouch = 0.3f;
			break;
		default:
			break;
		}
		return P;
	}

	// ---- Options ----

	FName FormOption(EBabelForm Form)
	{
		const FBabelFormDef* D = Find(Form);
		return D ? FName(*FString::Printf(TEXT("Form.%s"), *D->Id.ToString())) : NAME_None;
	}

	FName TechniqueOption(EBabelTechnique Technique)
	{
		const FBabelTechniqueDef* D = Find(Technique);
		return D ? FName(*FString::Printf(TEXT("Tech.%s"), *D->Id.ToString())) : NAME_None;
	}

	FName VowOption(EBabelVow Vow)
	{
		const FBabelVowDef* D = Find(Vow);
		return D ? FName(*FString::Printf(TEXT("Vow.%s"), *D->Id.ToString())) : NAME_None;
	}

	bool ParseOption(FName Option, EBabelForm& OutForm, EBabelTechnique& OutTechnique, EBabelVow& OutVow)
	{
		OutForm = EBabelForm::None;
		OutTechnique = EBabelTechnique::None;
		OutVow = EBabelVow::None;
		const FString S = Option.ToString();
		FString Rest;
		if (S.StartsWith(TEXT("Form.")))
		{
			Rest = S.RightChop(5);
			for (const FBabelFormDef& D : Forms())
			{
				if (D.Id.ToString() == Rest)
				{
					OutForm = D.Form;
					return true;
				}
			}
		}
		else if (S.StartsWith(TEXT("Tech.")))
		{
			Rest = S.RightChop(5);
			for (const FBabelTechniqueDef& D : Techniques())
			{
				if (D.Id.ToString() == Rest)
				{
					OutTechnique = D.Technique;
					return true;
				}
			}
		}
		else if (S.StartsWith(TEXT("Vow.")))
		{
			Rest = S.RightChop(4);
			for (const FBabelVowDef& D : Vows())
			{
				if (D.Id.ToString() == Rest)
				{
					OutVow = D.Vow;
					return true;
				}
			}
		}
		return false;
	}

	bool ApplyOption(FBabelDisciplineLoadout& Loadout, FName Option)
	{
		EBabelForm Form;
		EBabelTechnique Technique;
		EBabelVow Vow;
		if (!ParseOption(Option, Form, Technique, Vow))
		{
			return false;
		}
		if (Form != EBabelForm::None)
		{
			Loadout.LearnForm(Form);
		}
		else if (Technique != EBabelTechnique::None)
		{
			Loadout.LearnTechnique(Technique);
		}
		else
		{
			Loadout.TakeVow(Vow);
		}
		return true;
	}

	TArray<FName> RollOptions(const FBabelDisciplineLoadout& Loadout, int32 Count, FRandomStream& Rng)
	{
		TArray<FName> Out;
		auto Shuffle = [&Rng](auto& Array)
		{
			for (int32 i = Array.Num() - 1; i > 0; --i)
			{
				Array.Swap(i, Rng.RandRange(0, i));
			}
		};
		auto AddUnique = [&Out, Count](FName Id)
		{
			if (!Id.IsNone() && Out.Num() < Count && !Out.Contains(Id))
			{
				Out.Add(Id);
			}
		};

		TArray<EBabelForm> OtherForms;
		for (const FBabelFormDef& D : Forms())
		{
			if (D.Form != Loadout.Form)
			{
				OtherForms.Add(D.Form);
			}
		}
		TArray<EBabelTechnique> OtherTechs;
		for (const FBabelTechniqueDef& D : Techniques())
		{
			if (D.Technique != Loadout.Technique)
			{
				OtherTechs.Add(D.Technique);
			}
		}
		TArray<EBabelVow> OtherVows;
		for (const FBabelVowDef& D : Vows())
		{
			if (D.Vow != Loadout.Vow)
			{
				OtherVows.Add(D.Vow);
			}
		}
		Shuffle(OtherForms);
		Shuffle(OtherTechs);
		Shuffle(OtherVows);

		if (!Loadout.HasAny())
		{
			// The first lesson: two ways to end a chain, two ways to spend a breath.
			for (int32 i = 0; i < 2 && i < OtherForms.Num(); ++i)
			{
				AddUnique(FormOption(OtherForms[i]));
			}
			for (int32 i = 0; i < 2 && i < OtherTechs.Num(); ++i)
			{
				AddUnique(TechniqueOption(OtherTechs[i]));
			}
			return Out;
		}

		// Deepen what you have first: a build wants ranks.
		if (Loadout.Form != EBabelForm::None && Loadout.FormRank < MaxRank)
		{
			AddUnique(FormOption(Loadout.Form));
		}
		if (Loadout.Technique != EBabelTechnique::None && Loadout.TechniqueRank < MaxRank)
		{
			AddUnique(TechniqueOption(Loadout.Technique));
		}
		// Missing a piece? Offer it.
		if (Loadout.Technique == EBabelTechnique::None && OtherTechs.Num() > 0)
		{
			AddUnique(TechniqueOption(OtherTechs[0]));
		}
		if (Loadout.Form == EBabelForm::None && OtherForms.Num() > 0)
		{
			AddUnique(FormOption(OtherForms[0]));
		}
		if (OtherVows.Num() > 0)
		{
			AddUnique(VowOption(OtherVows[0]));
		}
		// Then roads not taken: a different form, technique or vow to swap to.
		TArray<FName> Swaps;
		for (EBabelForm F : OtherForms) { Swaps.Add(FormOption(F)); }
		for (EBabelTechnique T : OtherTechs) { Swaps.Add(TechniqueOption(T)); }
		for (int32 i = 1; i < OtherVows.Num(); ++i) { Swaps.Add(VowOption(OtherVows[i])); }
		Shuffle(Swaps);
		for (const FName& Id : Swaps)
		{
			AddUnique(Id);
		}
		return Out;
	}
}

#undef LOCTEXT_NAMESPACE
