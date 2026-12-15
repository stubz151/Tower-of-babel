#include "Magic/BabelSpellFeel.h"

#define LOCTEXT_NAMESPACE "BabelSpellFeel"

void FBabelWeaveClock::Note(EBabelWeave Weave, float Now)
{
	const int32 I = static_cast<int32>(Weave);
	if (I > 0 && I < static_cast<int32>(EBabelWeave::Count))
	{
		At[I] = Now;
	}
}

void FBabelWeaveClock::Spend(EBabelWeave Weave)
{
	Note(Weave, -100.f);
}

float FBabelWeaveClock::LastAt(EBabelWeave Weave) const
{
	const int32 I = static_cast<int32>(Weave);
	return I > 0 && I < static_cast<int32>(EBabelWeave::Count) ? At[I] : -100.f;
}

namespace BabelSpellFeel
{
	const TArray<FBabelWeaveDef>& Weaves()
	{
		static const TArray<FBabelWeaveDef> List = []
		{
			TArray<FBabelWeaveDef> L;
			auto Add = [&L](EBabelWeave W, FText Name, FText Desc, float Window, float Windup, float Damage, float Size, float Cooldown, bool bArmor, FLinearColor Color)
			{
				FBabelWeaveDef D;
				D.Weave = W;
				D.Name = Name;
				D.Description = Desc;
				D.Window = Window;
				D.WindupScale = Windup;
				D.DamageScale = Damage;
				D.SizeScale = Size;
				D.CooldownScale = Cooldown;
				D.bHyperArmor = bArmor;
				D.Color = Color;
				L.Add(D);
			};
			// Priority is list order.
			Add(EBabelWeave::Answer, LOCTEXT("Answer", "Answer"),
				LOCTEXT("AnswerDesc", "Spoken right after a parry: half the cooldown, 25% harder."),
				1.2f, 1.f, 1.25f, 1.f, 0.5f, false, FLinearColor(1.f, 0.85f, 0.45f));
			Add(EBabelWeave::Slipcast, LOCTEXT("Slipcast", "Slipcast"),
				LOCTEXT("SlipDesc", "Spoken right after a perfect dodge: out almost at once, 20% harder, unstoppable."),
				1.f, 0.35f, 1.2f, 1.f, 1.f, true, FLinearColor(0.7f, 0.92f, 1.f));
			Add(EBabelWeave::Followthrough, LOCTEXT("Follow", "Follow-through"),
				LOCTEXT("FollowDesc", "Spoken right after a full charged heavy lands: 30% bigger, 15% harder."),
				0.9f, 1.f, 1.15f, 1.3f, 1.f, false, FLinearColor(1.f, 0.65f, 0.35f));
			Add(EBabelWeave::Bladecast, LOCTEXT("Blade", "Bladecast"),
				LOCTEXT("BladeDesc", "Spoken right after your chain's last blow lands: a quicker cast, 15% off the cooldown."),
				0.7f, 0.6f, 1.f, 1.f, 0.85f, false, FLinearColor(0.85f, 0.8f, 1.f));
			return L;
		}();
		return List;
	}

	const FBabelWeaveDef* Find(EBabelWeave Weave)
	{
		return Weaves().FindByPredicate([Weave](const FBabelWeaveDef& D) { return D.Weave == Weave; });
	}

	float TimeLeft(const FBabelWeaveClock& Clock, EBabelWeave Weave, float Now)
	{
		const FBabelWeaveDef* D = Find(Weave);
		if (!D)
		{
			return 0.f;
		}
		const float Since = Now - Clock.LastAt(Weave);
		return Since >= 0.f && Since <= D->Window ? D->Window - Since : 0.f;
	}

	EBabelWeave Evaluate(const FBabelWeaveClock& Clock, float Now)
	{
		for (const FBabelWeaveDef& D : Weaves())
		{
			if (TimeLeft(Clock, D.Weave, Now) > 0.f)
			{
				return D.Weave;
			}
		}
		return EBabelWeave::None;
	}

	void ApplyWeave(FBabelWeaponArt& Move, EBabelWeave Weave)
	{
		const FBabelWeaveDef* D = Find(Weave);
		if (!D)
		{
			return;
		}
		Move.Windup *= D->WindupScale;
		Move.Cooldown *= D->CooldownScale;
		if (!FMath::IsNearlyEqual(D->DamageScale, 1.f))
		{
			Move.Hit.BaseDamage = FMath::RoundToInt(Move.Hit.BaseDamage * D->DamageScale);
		}
		if (!FMath::IsNearlyEqual(D->SizeScale, 1.f))
		{
			Move.Shape.Radius *= D->SizeScale;
			Move.Shape.InnerRadius *= D->SizeScale;
			Move.Shape.Length *= D->SizeScale;
			Move.Shape.Width *= D->SizeScale;
		}
		Move.bHyperArmor = Move.bHyperArmor || D->bHyperArmor;
		Move.Name = FText::FromString(FString::Printf(TEXT("%s %s"), *D->Name.ToString(), *Move.Name.ToString()));
	}

	TArray<FBabelFollowUp> FollowUps(EBabelSpellElement Residue)
	{
		TArray<FBabelFollowUp> Out;
		if (Residue == EBabelSpellElement::None)
		{
			return Out;
		}
		const EBabelSpellElement Incoming[4] = { EBabelSpellElement::Ash, EBabelSpellElement::Hush, EBabelSpellElement::Gale, EBabelSpellElement::Unity };
		for (EBabelSpellElement E : Incoming)
		{
			const EBabelReaction R = BabelSpells::React(Residue, E);
			if (R != EBabelReaction::None)
			{
				FBabelFollowUp F;
				F.Element = E;
				F.Reaction = R;
				Out.Add(F);
			}
		}
		return Out;
	}

	EBabelDraw DrawAt(float Extra, bool bForced)
	{
		if (Extra < DrawMark)
		{
			return EBabelDraw::None;
		}
		return !bForced && IsDrawGleam(Extra) ? EBabelDraw::Perfect : EBabelDraw::Drawn;
	}

	bool IsDrawGleam(float Extra)
	{
		return Extra >= DrawMark && Extra < DrawMark + DrawGleam;
	}

	float DrawMeter(float Extra)
	{
		return FMath::Clamp(Extra / DrawMark, 0.f, 1.f);
	}

	void ApplyDraw(FBabelWeaponArt& Move, EBabelDraw Draw)
	{
		if (Draw == EBabelDraw::None)
		{
			return;
		}
		const bool bPerfect = Draw == EBabelDraw::Perfect;
		const float Damage = bPerfect ? 1.5f : 1.3f;
		const float Size = bPerfect ? 1.3f : 1.2f;
		Move.Hit.BaseDamage = FMath::RoundToInt(Move.Hit.BaseDamage * Damage);
		Move.Hit.PoiseDamage *= Size;
		Move.Shape.Radius *= Size;
		Move.Shape.InnerRadius *= Size;
		Move.Shape.Length *= Size;
		Move.Shape.Width *= Size;
		Move.Name = FText::FromString(FString::Printf(TEXT("%s %s"), bPerfect ? TEXT("Perfect") : TEXT("Drawn"), *Move.Name.ToString()));
	}

	bool RisingEdge(bool& bWasReady, bool bReadyNow)
	{
		const bool bRose = bReadyNow && !bWasReady;
		bWasReady = bReadyNow;
		return bRose;
	}
}

#undef LOCTEXT_NAMESPACE
