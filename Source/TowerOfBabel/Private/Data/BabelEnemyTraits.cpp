#include "Data/BabelEnemyTraits.h"

#define LOCTEXT_NAMESPACE "BabelEnemyTraits"

namespace
{
	using T = EBabelEnemyTrait;

	TArray<FBabelEnemyTraitDef> BuildDefs()
	{
		TArray<FBabelEnemyTraitDef> L;
		L.SetNum(int32(T::Count));
		auto Set = [&L](T Trait, const FText& Name, const FText& Desc, const FText& Hint)
		{
			FBabelEnemyTraitDef& D = L[int32(Trait)];
			D.Trait = Trait;
			D.Name = Name;
			D.Description = Desc;
			D.Hint = Hint;
		};
		Set(T::None, FText::GetEmpty(), FText::GetEmpty(), FText::GetEmpty());
		Set(T::Packbound, LOCTEXT("Packbound", "Packbound"), LOCTEXT("PackboundD", "Takes 15% less damage for each other thrall nearby (up to 30%)."), LOCTEXT("PackboundH", "split the pack"));
		Set(T::Skittish, LOCTEXT("Skittish", "Skittish"), LOCTEXT("SkittishD", "Hops back out of reach when hit (every 4s)."), LOCTEXT("SkittishH", "corner it"));
		Set(T::FrontPlate, LOCTEXT("FrontPlate", "Front Plate"), LOCTEXT("FrontPlateD", "Half damage from the front, +25% from behind."), LOCTEXT("FrontPlateH", "get behind it"));
		Set(T::Retaliate, LOCTEXT("Retaliate", "Retaliate"), LOCTEXT("RetaliateD", "Three hits in 2.5s and it answers: hyper armor and its attacks ready."), LOCTEXT("RetaliateH", "hit and step out"));
		Set(T::AegisHalo, LOCTEXT("AegisHalo", "Aegis Halo"), LOCTEXT("AegisHaloD", "Enemies near it take 25% less damage."), LOCTEXT("AegisHaloH", "kill it first"));
		Set(T::FragileUpClose, LOCTEXT("FragileUpClose", "Fragile Up Close"), LOCTEXT("FragileUpCloseD", "Takes 50% more damage from anything within arm's reach."), LOCTEXT("FragileUpCloseH", "close the gap"));
		Set(T::Volatile, LOCTEXT("Volatile", "Volatile"), LOCTEXT("VolatileD", "Bursts where it dies, after a telegraphed beat."), LOCTEXT("VolatileH", "kill it away from you"));
		Set(T::Armored, LOCTEXT("Armored", "Armored"), LOCTEXT("ArmoredD", "40% less damage until its poise breaks once; then the armor is cracked for good."), LOCTEXT("ArmoredH", "break it"));
		Set(T::Bloodlust, LOCTEXT("Bloodlust", "Bloodlust"), LOCTEXT("BloodlustD", "Heals 10% of its HP whenever it lands a hit."), LOCTEXT("BloodlustH", "don't trade"));
		Set(T::Incorporeal, LOCTEXT("Incorporeal", "Incorporeal"), LOCTEXT("IncorporealD", "Drifts in and out of phase every 3s; phased, it takes 65% less damage."), LOCTEXT("IncorporealH", "wait for it to be solid"));
		Set(T::WispShield, LOCTEXT("WispShield", "Wisp Shield"), LOCTEXT("WispShieldD", "The first hit every 5s is absorbed by its wisps."), LOCTEXT("WispShieldH", "pop it, then commit"));
		Set(T::DeepRoots, LOCTEXT("DeepRoots", "Deep Roots"), LOCTEXT("DeepRootsD", "Barely reacts to hits, and regrows 2% HP a second after 3s untouched."), LOCTEXT("DeepRootsH", "keep the pressure on"));
		Set(T::SlagSkin, LOCTEXT("SlagSkin", "Slag Skin"), LOCTEXT("SlagSkinD", "Half damage from physical hits, 50% more from crushing."), LOCTEXT("SlagSkinH", "bring a hammer"));
		Set(T::Taskmaster, LOCTEXT("Taskmaster", "Taskmaster"), LOCTEXT("TaskmasterD", "When it dies, every enemy near it is staggered."), LOCTEXT("TaskmasterH", "kill it among the crew"));
		Set(T::Censer, LOCTEXT("Censer", "Censer Smoke"), LOCTEXT("CenserD", "Heals other enemies near it 3 HP a second."), LOCTEXT("CenserH", "priority target"));
		Set(T::Momentum, LOCTEXT("Momentum", "Momentum"), LOCTEXT("MomentumD", "30% less damage while rolling, 40% more while it recovers."), LOCTEXT("MomentumH", "punish the stop"));
		Set(T::Enrage, LOCTEXT("Enrage", "Enrage"), LOCTEXT("EnrageD", "Below 40% HP it runs 30% faster and glows."), LOCTEXT("EnrageH", "finish it fast"));
		Set(T::BlinkAway, LOCTEXT("BlinkAway", "Blink Away"), LOCTEXT("BlinkAwayD", "Blinks away if you stay on top of it (every 6s)."), LOCTEXT("BlinkAwayH", "bait the blink"));
		Set(T::HexOnDeath, LOCTEXT("HexOnDeath", "Dying Hex"), LOCTEXT("HexOnDeathD", "Leaves a chilling hex circle where it falls."), LOCTEXT("HexOnDeathH", "step off its corpse"));
		Set(T::StoneShell, LOCTEXT("StoneShell", "Stone Shell"), LOCTEXT("StoneShellD", "Each quarter of HP lost, it hardens for 2s and takes 75% less damage."), LOCTEXT("StoneShellH", "time your burst"));
		Set(T::Brander, LOCTEXT("Brander", "Brander"), LOCTEXT("BranderD", "Its landed hits brand you for 4s: you take 25% more damage from everything."), LOCTEXT("BranderH", "don't get touched"));
		Set(T::Echoing, LOCTEXT("Echoing", "Echoing"), LOCTEXT("EchoingD", "Its strikes and rings land again 0.8s later in the same place, at 75%."), LOCTEXT("EchoingH", "wait out the echo"));
		Set(T::Fuse, LOCTEXT("Fuse", "Fuse"), LOCTEXT("FuseD", "Below half health it lights its fuse, runs at you, and bursts 2.5s later."), LOCTEXT("FuseH", "kill it fast or bait it"));
		Set(T::Martyr, LOCTEXT("Martyr", "Martyr"), LOCTEXT("MartyrD", "When it dies, enemies near it heal 25% and gain hyper armor for 3s."), LOCTEXT("MartyrH", "kill it last, or alone"));
		return L;
	}
}

namespace BabelEnemyTraits
{
	EBabelEnemyTrait TraitOf(FName EnemyId)
	{
		static const TMap<FName, EBabelEnemyTrait> Map = {
			{ TEXT("KilnThrall"), T::Packbound },
			{ TEXT("BrickHurler"), T::Skittish },
			{ TEXT("KilnBrute"), T::FrontPlate },
			{ TEXT("ChoirLancer"), T::Retaliate },
			{ TEXT("HaloWarden"), T::AegisHalo },
			{ TEXT("SeraphArcher"), T::FragileUpClose },
			{ TEXT("EmberImp"), T::Volatile },
			{ TEXT("BrimstoneHulk"), T::Armored },
			{ TEXT("ChainFiend"), T::Bloodlust },
			{ TEXT("AncestorShade"), T::Incorporeal },
			{ TEXT("WispMother"), T::WispShield },
			{ TEXT("RootTotem"), T::DeepRoots },
			{ TEXT("SlagGolem"), T::SlagSkin },
			{ TEXT("KilnOverseer"), T::Taskmaster },
			{ TEXT("CenserBearer"), T::Censer },
			{ TEXT("ThroneWheel"), T::Momentum },
			{ TEXT("Hellhound"), T::Enrage },
			{ TEXT("PitSummoner"), T::BlinkAway },
			{ TEXT("MireHag"), T::HexOnDeath },
			{ TEXT("StoneGuardian"), T::StoneShell },
			{ TEXT("AshenBrander"), T::Brander },
			{ TEXT("EchoWraith"), T::Echoing },
			{ TEXT("KilnSapper"), T::Fuse },
			{ TEXT("Penitent"), T::Martyr },
			// Floor guardians borrow a rule the floor has already taught you, at boss scale.
			{ TEXT("Kilnmother"), T::Armored },
			{ TEXT("Castellan"), T::FrontPlate },
			{ TEXT("Choirmaster"), T::Bloodlust },
			{ TEXT("Rootmother"), T::Incorporeal },
		};
		const EBabelEnemyTrait* Found = Map.Find(EnemyId);
		return Found ? *Found : T::None;
	}

	const FBabelEnemyTraitDef& Def(EBabelEnemyTrait Trait)
	{
		static const TArray<FBabelEnemyTraitDef> Defs = BuildDefs();
		const int32 Index = int32(Trait);
		return Defs.IsValidIndex(Index) ? Defs[Index] : Defs[0];
	}

	float DamageTakenScale(EBabelEnemyTrait Trait, const FBabelTraitContext& C)
	{
		float Scale = 1.f;
		switch (Trait)
		{
		case T::Packbound: Scale = 1.f - 0.15f * FMath::Clamp(C.PackmatesNear, 0, 2); break;
		case T::FrontPlate: Scale = C.bFrontal ? 0.5f : 1.25f; break;
		case T::FragileUpClose: Scale = C.AttackerDistance <= FragileRange ? 1.5f : 1.f; break;
		case T::Armored: Scale = C.bArmorCracked ? 1.f : 0.6f; break;
		case T::Incorporeal: Scale = C.bPhased ? 0.35f : 1.f; break;
		case T::WispShield: Scale = C.bShieldUp ? 0.f : 1.f; break;
		case T::SlagSkin:
			Scale = C.DamageType == EBabelDamageType::Physical ? 0.5f : (C.DamageType == EBabelDamageType::Crushing ? 1.5f : 1.f);
			break;
		case T::Momentum: Scale = C.bRolling ? 0.7f : (C.bRecovering ? 1.4f : 1.f); break;
		case T::StoneShell: Scale = C.bHardened ? 0.25f : 1.f; break;
		default: break;
		}
		// Wardens shield the others (not each other: kill one and the rest are exposed).
		if (C.WardensNear > 0 && Trait != T::AegisHalo)
		{
			Scale *= HaloScale;
		}
		return Scale;
	}

	bool IsPhased(float Time, float Offset)
	{
		const float Phase = FMath::Fmod(FMath::Max(0.f, Time + Offset), PhaseCycle);
		return Phase >= PhaseCycle * 0.5f;
	}

	int32 ShellSteps(float HealthFraction)
	{
		const float Lost = 1.f - FMath::Clamp(HealthFraction, 0.f, 1.f);
		return FMath::Clamp(FMath::FloorToInt(Lost / 0.25f + 1e-4f), 0, 3);
	}
}

namespace BabelEnemyTraits
{
	bool FuseLights(float HealthFraction)
	{
		return HealthFraction > 0.f && HealthFraction < FuseAt;
	}

	float MartyrHealFor(float AllyMaxHealth)
	{
		return FMath::Max(0.f, AllyMaxHealth) * MartyrHeal;
	}

	FBabelAttack MakeEcho(const FBabelAttack& Original)
	{
		FBabelAttack A = Original;
		A.DisplayName = FText::Format(LOCTEXT("EchoName", "Echo of {0}"), Original.DisplayName);
		A.BaseDamage = FMath::Max(1, FMath::RoundToInt(Original.BaseDamage * EchoDamageScale));
		A.PoiseDamage = Original.PoiseDamage * EchoDamageScale;
		A.bUnparryable = true;
		return A;
	}
}

#undef LOCTEXT_NAMESPACE
