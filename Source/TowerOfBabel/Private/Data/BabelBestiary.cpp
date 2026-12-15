#include "Data/BabelBestiary.h"

#include "AI/BabelEnemyIntent.h"

#include "Data/BabelEnemyCatalog.h"
#include "Data/BabelEnemyTraits.h"
#include "Data/BabelItemTypes.h"

namespace BabelBestiary
{
	TArray<FName> AllIds()
	{
		TArray<FName> Out;
		for (const FBabelEnemyDef& D : BabelEnemyCatalog::Enemies()) { Out.Add(D.Id); }
		for (const FBabelEnemyDef& D : BabelEnemyCatalog::MiniBosses()) { Out.Add(D.Id); }
		for (const FBabelEnemyDef& D : BabelEnemyCatalog::Bosses()) { Out.Add(D.Id); }
		return Out;
	}

	float Resist(float Rating)
	{
		return Rating > 0.f ? Rating / (Rating + 100.f) : 0.f;
	}

	FString MoveName(EBabelEnemyMove Move)
	{
		switch (Move)
		{
		case EBabelEnemyMove::Strike: return TEXT("strike");
		case EBabelEnemyMove::Charge: return TEXT("charge");
		case EBabelEnemyMove::Leap: return TEXT("leap");
		case EBabelEnemyMove::Barrage: return TEXT("barrage");
		case EBabelEnemyMove::Nova: return TEXT("nova");
		case EBabelEnemyMove::Projectile: return TEXT("projectile");
		case EBabelEnemyMove::Blink: return TEXT("blink");
		case EBabelEnemyMove::Cross: return TEXT("cross");
		case EBabelEnemyMove::Vortex: return TEXT("vortex");
		case EBabelEnemyMove::Summon: return TEXT("summon");
		default: return TEXT("move");
		}
	}

	FString AnswerFor(EBabelEnemyMove Move, bool bUnblockable)
	{
		FString A;
		switch (Move)
		{
		case EBabelEnemyMove::Strike: A = TEXT("Step out of the shape, or block it and punish the recovery."); break;
		case EBabelEnemyMove::Charge: A = TEXT("Sidestep the lane late; it can't turn once it runs."); break;
		case EBabelEnemyMove::Leap: A = TEXT("Leave the circle before it fills; it lands open."); break;
		case EBabelEnemyMove::Barrage: A = TEXT("Keep moving: each circle lands a beat after the last."); break;
		case EBabelEnemyMove::Nova: A = TEXT("Step into the hole or out past the edge."); break;
		case EBabelEnemyMove::Projectile: A = TEXT("Dash through it, or let it follow you into cover."); break;
		case EBabelEnemyMove::Blink: A = TEXT("When it vanishes, dodge forward: the cone comes from behind."); break;
		case EBabelEnemyMove::Cross: A = TEXT("Stand between the spokes."); break;
		case EBabelEnemyMove::Vortex: A = TEXT("Fight the pull, then dash out before the burst."); break;
		case EBabelEnemyMove::Summon: A = TEXT("Hit the caller while it calls; kill the adds as they rise."); break;
		default: A = TEXT("Watch the telegraph."); break;
		}
		if (bUnblockable)
		{
			A += TEXT(" Orange: can't be blocked.");
		}
		return A;
	}

	namespace
	{
		FString StatusWord(EBabelStatus S)
		{
			switch (S)
			{
			case EBabelStatus::Burn: return TEXT("burns");
			case EBabelStatus::Chill: return TEXT("chills");
			case EBabelStatus::Sunder: return TEXT("sunders");
			case EBabelStatus::Bleed: return TEXT("bleeds");
			default: return FString();
			}
		}

		FString TraitWeakness(EBabelEnemyTrait Trait)
		{
			switch (Trait)
			{
			case EBabelEnemyTrait::Packbound: return TEXT("alone: pull it away from its pack");
			case EBabelEnemyTrait::Skittish: return TEXT("cornered against a wall");
			case EBabelEnemyTrait::FrontPlate: return TEXT("hits from behind");
			case EBabelEnemyTrait::Retaliate: return TEXT("short trades: two hits, then step out");
			case EBabelEnemyTrait::AegisHalo: return TEXT("dying first: it shields everything near it");
			case EBabelEnemyTrait::FragileUpClose: return TEXT("close range");
			case EBabelEnemyTrait::Volatile: return TEXT("being killed far from you");
			case EBabelEnemyTrait::Armored: return TEXT("a broken poise: then it cracks for good");
			case EBabelEnemyTrait::Bloodlust: return TEXT("never being hit: it heals on every hit it lands");
			case EBabelEnemyTrait::Incorporeal: return TEXT("its solid beat");
			case EBabelEnemyTrait::WispShield: return TEXT("fast hits: the first one only pops the shield");
			case EBabelEnemyTrait::DeepRoots: return TEXT("constant pressure: it regrows if left alone");
			case EBabelEnemyTrait::SlagSkin: return TEXT("crushing weapons");
			case EBabelEnemyTrait::Taskmaster: return TEXT("dying in the middle of its crew");
			case EBabelEnemyTrait::Censer: return TEXT("dying first: it heals its allies");
			case EBabelEnemyTrait::Momentum: return TEXT("the stop after it rolls");
			case EBabelEnemyTrait::Enrage: return TEXT("a fast burst: it rages below 40%");
			case EBabelEnemyTrait::BlinkAway: return TEXT("bait it in, then catch it");
			case EBabelEnemyTrait::HexOnDeath: return TEXT("being killed in the open");
			case EBabelEnemyTrait::StoneShell: return TEXT("bursts timed between its hardenings");
			case EBabelEnemyTrait::Brander: return TEXT("parries and dodges: a brand only lands on a hit");
			case EBabelEnemyTrait::Echoing: return TEXT("punishing after the echo, not the first blow");
			case EBabelEnemyTrait::Fuse: return TEXT("burst from full: never let it sit at half");
			case EBabelEnemyTrait::Martyr: return TEXT("being pulled away from the crowd before it dies");
			default: return FString();
			}
		}

		FString SpellTipFor(const FBabelEnemyDef& D, EBabelEnemyTrait Trait)
		{
			if (Trait == EBabelEnemyTrait::Packbound || Trait == EBabelEnemyTrait::Taskmaster || !D.PhaseSummonId.IsNone())
			{
				return TEXT("Kindle the crowd, then Gale: Wildfire jumps to every body near it.");
			}
			if (D.MoveSpeed >= 380.f || Trait == EBabelEnemyTrait::Momentum || Trait == EBabelEnemyTrait::BlinkAway)
			{
				return TEXT("Stir it with Gale, then Hush: Stillwind freezes it where it stands.");
			}
			if (D.MaxPoise >= 70.f || Trait == EBabelEnemyTrait::Armored || Trait == EBabelEnemyTrait::StoneShell)
			{
				return TEXT("Frost it with Hush, then Ash: Shatter breaks poise and deals x1.6.");
			}
			if (D.PreferredRange >= 500.f || Trait == EBabelEnemyTrait::FragileUpClose)
			{
				return TEXT("Gale then Ash: an Updraft throws it down where you can reach it.");
			}
			return TEXT("Kindle it, then Hush: Scald sunders it for everything after.");
		}
	}

	bool Make(FName Id, FBabelBestiaryEntry& Out)
	{
		const FBabelEnemyDef* D = BabelEnemyCatalog::FindEnemy(Id);
		if (!D)
		{
			return false;
		}
		Out = FBabelBestiaryEntry();
		Out.Id = D->Id;
		Out.Name = D->Name.ToString();
		Out.Lore = D->Lore.ToString();
		const bool bGuardian = BabelEnemyCatalog::MiniBosses().ContainsByPredicate([Id](const FBabelEnemyDef& E) { return E.Id == Id; });
		Out.Tier = bGuardian ? TEXT("Guardian") : (D->bBoss ? TEXT("Boss") : (D->bElite ? TEXT("Elite") : TEXT("Denizen")));
		Out.Force = D->Force;
		Out.Health = D->MaxHealth;
		Out.Poise = D->MaxPoise;
		Out.PhysicalResist = Resist(D->Armor);
		Out.CrushingResist = Resist(D->PoiseDefense);
		Out.MysticalResist = Resist(D->Ward);
		Out.Speed = D->MoveSpeed;
		Out.PreferredRange = D->PreferredRange;

		const EBabelEnemyTrait Trait = BabelEnemyTraits::TraitOf(Id);
		if (Trait != EBabelEnemyTrait::None)
		{
			const FBabelEnemyTraitDef& T = BabelEnemyTraits::Def(Trait);
			Out.TraitName = T.Name.ToString();
			Out.TraitDescription = T.Description.ToString();
			Out.TraitHint = T.Hint.ToString();
		}

		// Defenses: the lowest is the weakness, anything well above it a resistance.
		struct FDef { const TCHAR* Name; float R; };
		const FDef Defs[3] = { { TEXT("physical"), Out.PhysicalResist }, { TEXT("crushing"), Out.CrushingResist }, { TEXT("mystical"), Out.MysticalResist } };
		float Lowest = 1.f;
		for (const FDef& F : Defs) { Lowest = FMath::Min(Lowest, F.R); }
		for (const FDef& F : Defs)
		{
			if (F.R <= Lowest + 0.05f && F.R < 0.3f)
			{
				Out.Weaknesses.Add(FString::Printf(TEXT("%s damage (%d%% resisted)"), F.Name, FMath::RoundToInt(F.R * 100.f)));
			}
			else if (F.R >= Lowest + 0.12f)
			{
				Out.Resistances.Add(FString::Printf(TEXT("%s (%d%%)"), F.Name, FMath::RoundToInt(F.R * 100.f)));
			}
		}
		if (Trait == EBabelEnemyTrait::SlagSkin)
		{
			Out.Weaknesses.AddUnique(TEXT("crushing damage (its skin cracks)"));
			Out.Resistances.AddUnique(TEXT("cuts (slag skin)"));
		}
		const FString TW = TraitWeakness(Trait);
		if (!TW.IsEmpty())
		{
			Out.Weaknesses.Add(TW);
		}
		if (D->MaxPoise <= 30.f && !D->bBoss)
		{
			Out.Weaknesses.Add(TEXT("staggers easily: any heavy breaks it"));
		}
		else if (D->MaxPoise >= 90.f)
		{
			Out.Resistances.Add(TEXT("stagger (high poise): bring crushing or Shatter"));
		}

		if (Out.Weaknesses.Num() == 0)
		{
			// Nothing soft about it: point at the least-bad option.
			const FDef* Best = &Defs[0];
			for (const FDef& F : Defs) { if (F.R < Best->R) { Best = &F; } }
			Out.Weaknesses.Add(FString::Printf(TEXT("%s damage, least resisted (%d%%)"), Best->Name, FMath::RoundToInt(Best->R * 100.f)));
		}

		for (const FBabelEnemyAttackDef& A : D->Attacks)
		{
			FBabelBestiaryAttack& L = Out.Attacks.AddDefaulted_GetRef();
			L.Name = A.Name.ToString();
			L.Kind = MoveName(A.Move);
			L.Damage = A.Hit.DiceCount > 0
				? FString::Printf(TEXT("%d + %dd%d %s"), A.Hit.BaseDamage, A.Hit.DiceCount, A.Hit.DiceSides, *BabelDamage::TypeName(A.Hit.DamageType))
				: FString::Printf(TEXT("%d %s"), A.Hit.BaseDamage, *BabelDamage::TypeName(A.Hit.DamageType));
			L.Telegraph = A.Telegraph;
			L.bUnblockable = A.Hit.bUnblockable;
			L.Answer = AnswerFor(A.Move, A.Hit.bUnblockable);
			L.Status = A.Hit.OnHitStatus.IsSet() ? StatusWord(A.Hit.OnHitStatus.Status) : FString();
			if (D->Attacks.IsValidIndex(A.FollowUp))
			{
				static const TCHAR* Whens[] = { TEXT("always"), TEXT("if it hits you"), TEXT("if you got away"), TEXT("if you stay close") };
				const int32 When = FMath::Clamp<int32>(A.FollowUpWhen, 0, 3);
				L.FlowsInto = FString::Printf(TEXT("flows into %s (%s)"), *D->Attacks[A.FollowUp].Name.ToString(), Whens[When]);
			}
			const EBabelAnswer Answers = BabelEnemyIntent::AnswerOf(A);
			if (Answers != EBabelAnswer::None)
			{
				L.Punishes = FString::Printf(TEXT("punishes %s"), *BabelEnemyIntent::HabitName(Answers));
			}
		}
		Out.SpellTip = SpellTipFor(*D, Trait);
		return true;
	}
}
