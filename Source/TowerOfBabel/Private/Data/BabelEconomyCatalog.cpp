#include "Data/BabelEconomyCatalog.h"

#define LOCTEXT_NAMESPACE "BabelEconomy"

namespace
{
	using E = EBabelAugmentEffect;

	FBabelTalismanDef& Component(TArray<FBabelTalismanDef>& L, FName Id, const FText& Name, const FText& Desc, int32 Cost,
		std::initializer_list<FBabelPassive> Passives)
	{
		FBabelTalismanDef& T = L.AddDefaulted_GetRef();
		T.Id = Id;
		T.Name = Name;
		T.Description = Desc;
		T.Tier = EBabelTalismanTier::Component;
		T.Cost = Cost;
		T.Passives = TArray<FBabelPassive>(Passives);
		return T;
	}

	FBabelTalismanDef& Finished(TArray<FBabelTalismanDef>& L, FName Id, const FText& Name, const FText& Desc, int32 Recipe,
		FName A, FName B, std::initializer_list<FBabelPassive> Passives, EBabelForce Force)
	{
		FBabelTalismanDef& T = L.AddDefaulted_GetRef();
		T.Id = Id;
		T.Name = Name;
		T.Description = Desc;
		T.Tier = EBabelTalismanTier::Finished;
		T.Cost = Recipe;
		T.Components = { A, B };
		T.Passives = TArray<FBabelPassive>(Passives);
		T.Force = Force;
		return T;
	}

	FBabelPassive P(E Effect, float Magnitude) { return FBabelPassive::Make(Effect, Magnitude); }
	FBabelPassive Stat(EBabelStat S, float Amount) { return FBabelPassive::Make(E::StatBoost, Amount, S); }

	TArray<FBabelTalismanDef> BuildTalismans()
	{
		TArray<FBabelTalismanDef> L;
		const EBabelStat Str = EBabelStat::Strength;
		const EBabelStat Dex = EBabelStat::Dexterity;
		const EBabelStat Intel = EBabelStat::Intelligence;
		const EBabelStat Lck = EBabelStat::Luck;

		// ---- Components: small, cheap, useful on their own ----
		Component(L, "IronNail", LOCTEXT("IronNail", "Iron Nail"), LOCTEXT("IronNailD", "A nail from the first scaffold. +8 armor."), 25, { P(E::IronSkin, 8.f) });
		Component(L, "EmberCoal", LOCTEXT("EmberCoal", "Ember Coal"), LOCTEXT("EmberCoalD", "Still warm from the kiln. Hits have a 10% chance to burn."), 30, { P(E::Kindling, 10.f) });
		Component(L, "LapisBead", LOCTEXT("LapisBead", "Lapis Bead"), LOCTEXT("LapisBeadD", "+8 ward."), 25, { P(E::RuneWard, 8.f) });
		Component(L, "Knucklebone", LOCTEXT("Knucklebone", "Weighted Knucklebone"), LOCTEXT("KnuckleboneD", "+1 LUCK."), 30, { Stat(Lck, 1.f) });
		Component(L, "BronzeBracer", LOCTEXT("BronzeBracer", "Bronze Bracer"), LOCTEXT("BronzeBracerD", "+1 STR."), 30, { Stat(Str, 1.f) });
		Component(L, "ReedQuill", LOCTEXT("ReedQuill", "Reed Quill"), LOCTEXT("ReedQuillD", "+1 INT."), 30, { Stat(Intel, 1.f) });
		Component(L, "FoxTooth", LOCTEXT("FoxTooth", "Fox Tooth"), LOCTEXT("FoxToothD", "+1 DEX."), 30, { Stat(Dex, 1.f) });
		Component(L, "ClayFlask", LOCTEXT("ClayFlask", "Clay Flask"), LOCTEXT("ClayFlaskD", "+15 max health."), 25, { P(E::Vigor, 15.f) });
		Component(L, "ThornyVine", LOCTEXT("ThornyVine", "Thorny Vine"), LOCTEXT("ThornyVineD", "Melee attackers take 3 damage when they hit you."), 30, { P(E::Thorns, 3.f) });
		Component(L, "CopperCoin", LOCTEXT("CopperCoin", "Copper Coin"), LOCTEXT("CopperCoinD", "+15% gold."), 20, { P(E::GoldFind, 15.f) });

		// ---- Finished: two components and a recipe price, a signature effect ----
		Finished(L, "SiegeCharm", LOCTEXT("SiegeCharm", "Siege-Breaker's Charm"),
			LOCTEXT("SiegeCharmD", "Every hit has a 15% chance to stagger outright."), 40, "BronzeBracer", "IronNail",
			{ Stat(Str, 1.f), P(E::IronSkin, 8.f), P(E::Bash, 15.f) }, EBabelForce::Demonic);
		Finished(L, "LeechIdol", LOCTEXT("LeechIdol", "Leech Idol"),
			LOCTEXT("LeechIdolD", "Heal 8% of all damage you deal."), 45, "ClayFlask", "FoxTooth",
			{ P(E::Vigor, 15.f), Stat(Dex, 1.f), P(E::Lifesteal, 8.f) }, EBabelForce::Demonic);
		Finished(L, "ThornwallAegis", LOCTEXT("ThornwallAegis", "Thornwall Aegis"),
			LOCTEXT("ThornwallAegisD", "Melee attackers take 8 damage. +12 armor."), 35, "ThornyVine", "IronNail",
			{ P(E::Thorns, 8.f), P(E::IronSkin, 12.f) }, EBabelForce::Spirit);
		Finished(L, "KilnHeart", LOCTEXT("KilnHeart", "Kiln Heart"),
			LOCTEXT("KilnHeartD", "20% burn chance, +25 max health, and burning ground can't hurt you."), 40, "EmberCoal", "ClayFlask",
			{ P(E::Kindling, 20.f), P(E::Vigor, 25.f), P(E::HazardWalker, 1.f) }, EBabelForce::Demonic);
		Finished(L, "Astrolabe", LOCTEXT("Astrolabe", "Scholar's Astrolabe"),
			LOCTEXT("AstrolabeD", "Skills and weapon arts come back 15% faster. +1 INT, +12 ward."), 45, "ReedQuill", "LapisBead",
			{ Stat(Intel, 1.f), P(E::RuneWard, 12.f), P(E::ArtMastery, 15.f) }, EBabelForce::Angelic);
		Finished(L, "ReapersCrescent", LOCTEXT("ReapersCrescent", "Reaper's Crescent"),
			LOCTEXT("ReapersCrescentD", "Your swings splash 35% of their base damage onto enemies near the one you hit."), 50, "FoxTooth", "BronzeBracer",
			{ Stat(Dex, 1.f), Stat(Str, 1.f), P(E::Cleave, 35.f) }, EBabelForce::Neutral);
		Finished(L, "GamblersPurse", LOCTEXT("GamblersPurse", "Gambler's Purse"),
			LOCTEXT("GamblersPurseD", "+30% gold, and +2 gold per kill for every kill in your streak."), 30, "CopperCoin", "Knucklebone",
			{ P(E::GoldFind, 30.f), Stat(Lck, 1.f), P(E::Bounty, 2.f) }, EBabelForce::Neutral);
		Finished(L, "HuntersSandals", LOCTEXT("HuntersSandals", "Hunter's Sandals"),
			LOCTEXT("HuntersSandalsD", "+12% move speed and +1 DEX."), 30, "FoxTooth", "CopperCoin",
			{ P(E::Swiftness, 12.f), Stat(Dex, 1.f), P(E::GoldFind, 10.f) }, EBabelForce::Spirit);
		Finished(L, "ExecutionersLedger", LOCTEXT("ExecutionersLedger", "Executioner's Ledger"),
			LOCTEXT("ExecutionersLedgerD", "Hits on enemies under 25% health add 1d8; crit on 19+."), 50, "ReedQuill", "Knucklebone",
			{ P(E::Executioner, 1.f), P(E::KeenEdge, 1.f), Stat(Lck, 1.f) }, EBabelForce::Neutral);
		Finished(L, "FrostglassLens", LOCTEXT("FrostglassLens", "Frostglass Lens"),
			LOCTEXT("FrostglassLensD", "20% chill chance; heavies shatter chilled targets for 1d8. +8 ward, +15 health."), 40, "LapisBead", "ClayFlask",
			{ P(E::Frostbite, 20.f), P(E::Shatter, 1.f), P(E::RuneWard, 8.f), P(E::Vigor, 15.f) }, EBabelForce::Angelic);
		Finished(L, "Wrathstone", LOCTEXT("Wrathstone", "Wrathstone"),
			LOCTEXT("WrathstoneD", "Wrath fills 40% faster. 10% burn chance, +1 STR."), 45, "EmberCoal", "BronzeBracer",
			{ P(E::WrathGain, 40.f), P(E::Kindling, 10.f), Stat(Str, 1.f) }, EBabelForce::Demonic);
		Finished(L, "PilgrimsLantern", LOCTEXT("PilgrimsLantern", "Pilgrim's Lantern"),
			LOCTEXT("PilgrimsLanternD", "Enemy telegraphs last 15% longer and perfect dodges come easier."), 40, "LapisBead", "Knucklebone",
			{ P(E::Foresight, 15.f), P(E::Slipstream, 0.05f), Stat(Lck, 1.f), P(E::RuneWard, 8.f) }, EBabelForce::Angelic);
		Finished(L, "BrambleCrown", LOCTEXT("BrambleCrown", "Bramble Crown"),
			LOCTEXT("BrambleCrownD", "Hits have a 20% chance to bleed; attackers take 5 damage."), 40, "ThornyVine", "FoxTooth",
			{ P(E::Hemorrhage, 20.f), P(E::Thorns, 5.f), Stat(Dex, 1.f) }, EBabelForce::Spirit);
		Finished(L, "TithePlate", LOCTEXT("TithePlate", "Tithe Plate"),
			LOCTEXT("TithePlateD", "Every kill heals 6 and pays a little more."), 35, "CopperCoin", "ClayFlask",
			{ P(E::Bloodthirst, 6.f), P(E::Vigor, 15.f), P(E::GoldFind, 15.f) }, EBabelForce::Angelic);
		return L;
	}

	FBabelAttack UltHit(const FText& Name, int32 Base, int32 Dice, int32 Sides, EBabelDamageType Type, EBabelStat Stat, float Poise, float Knockback)
	{
		FBabelAttack Hit;
		Hit.DisplayName = Name;
		Hit.BaseDamage = Base;
		Hit.DiceCount = Dice;
		Hit.DiceSides = FMath::Clamp(Sides, 2, 20);
		Hit.DamageType = Type;
		Hit.ScalingStat = Stat;
		Hit.PoiseDamage = Poise;
		Hit.Knockback = Knockback;
		Hit.bIsHeavy = true;
		Hit.bUnparryable = true;
		Hit.bIsSkill = true;
		return Hit;
	}

	FBabelShapeParams UltCircle(float Radius)
	{
		FBabelShapeParams S;
		S.Shape = EBabelTelegraphShape::Circle;
		S.Radius = Radius;
		return S;
	}

	FBabelUltimateDef& Ult(TArray<FBabelUltimateDef>& L, FName Id, EBabelSkillSchool School, const FText& Name, const FText& Desc,
		EBabelArtKind Kind, const FBabelStatRequirement& Req, float Windup, float Recovery)
	{
		FBabelUltimateDef& U = L.AddDefaulted_GetRef();
		U.Id = Id;
		U.School = School;
		U.Requirement = Req;
		U.Move.Name = Name;
		U.Move.Description = Desc;
		U.Move.Kind = Kind;
		U.Move.Windup = Windup;
		U.Move.Recovery = Recovery;
		U.Move.Cooldown = 1.f; // Wrath gates it, not time
		U.Move.StaminaCost = 0.f;
		U.Move.bHyperArmor = true;
		return U;
	}

	TArray<FBabelUltimateDef> BuildUltimates()
	{
		TArray<FBabelUltimateDef> L;
		using K = EBabelArtKind;
		using S = EBabelSkillSchool;
		using DT = EBabelDamageType;
		{
			FBabelUltimateDef& U = Ult(L, "TowerFall", S::Might, LOCTEXT("TowerFall", "Tower Fall"),
				LOCTEXT("TowerFallD", "Raise your weapon and bring a storey of the Tower down around you: a huge crushing slam that staggers everything."),
				K::Burst, FBabelStatRequirement::Make(13), 0.8f, 0.7f);
			U.Move.Shape = UltCircle(430.f);
			U.Move.Hit = UltHit(U.GetName(), 14, 3, 8, DT::Crushing, EBabelStat::Strength, 120.f, 500.f);
			U.Move.bEcho = true;
			U.Move.EchoDelay = 0.5f;
			U.Move.EchoDamageScale = 0.4f;
		}
		{
			FBabelUltimateDef& U = Ult(L, "ChorusOfTongues", S::Arcane, LOCTEXT("ChorusOfTongues", "Chorus of Tongues"),
				LOCTEXT("ChorusOfTonguesD", "Every language at once. Everything near you staggers and is chilled; you stand untouched in the middle."),
				K::Burst, FBabelStatRequirement::Make(0, 0, 13), 0.5f, 0.5f);
			U.Move.Shape = UltCircle(520.f);
			U.Move.Hit = UltHit(U.GetName(), 6, 2, 6, DT::Mystical, EBabelStat::Intelligence, 300.f, 250.f);
			U.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 3);
		}
		{
			FBabelUltimateDef& U = Ult(L, "Ascendance", S::Might, LOCTEXT("Ascendance", "Ascendance"),
				LOCTEXT("AscendanceD", "Become the Tower's champion for 10s: +4 to every hit, no stagger, heal 15% of damage dealt, 15% faster. Heals 25 now."),
				K::Warcry, FBabelStatRequirement::Make(12), 0.3f, 0.3f);
			U.Move.Hit = UltHit(U.GetName(), 0, 0, 4, DT::Physical, EBabelStat::Strength, 0.f, 0.f);
			U.Move.Buff.Label = U.GetName();
			U.Move.Buff.Duration = 10.f;
			U.Move.Buff.FlatDamage = 4;
			U.Move.Buff.bHyperArmor = true;
			U.Move.Buff.LifestealPct = 15.f;
			U.Move.Buff.MoveSpeedScale = 1.15f;
			U.Move.Buff.HealOnCast = 25.f;
		}
		{
			FBabelUltimateDef& U = Ult(L, "LastWord", S::Shadow, LOCTEXT("LastWord", "The Last Word"),
				LOCTEXT("LastWordD", "Vanish and strike your target from behind for 10 + 2d10, plus 30% of the health it's already lost."),
				K::Blink, FBabelStatRequirement::Make(0, 13), 0.2f, 0.4f);
			U.Move.Shape = UltCircle(170.f);
			U.Move.TravelDistance = 900.f;
			U.Move.bPlaceAtTarget = true;
			U.Move.Hit = UltHit(U.GetName(), 10, 2, 10, DT::Physical, EBabelStat::Dexterity, 60.f, 200.f);
			U.Move.Hit.MissingHealthPct = 30.f;
		}
		{
			FBabelUltimateDef& U = Ult(L, "FortunesLedger", S::Fortune, LOCTEXT("FortunesLedger", "Fortune's Ledger"),
				LOCTEXT("FortunesLedgerD", "The book of debts opens. For 8s you crit on 14+ and every hit deals +3."),
				K::Warcry, FBabelStatRequirement::Make(0, 0, 0, 13), 0.3f, 0.3f);
			U.Move.Hit = UltHit(U.GetName(), 0, 0, 4, DT::Physical, EBabelStat::Luck, 0.f, 0.f);
			U.Move.Buff.Label = U.GetName();
			U.Move.Buff.Duration = 8.f;
			U.Move.Buff.CritThresholdDrop = 6;
			U.Move.Buff.FlatDamage = 3;
		}
		{
			FBabelUltimateDef& U = Ult(L, "GildedCage", S::Fortune, LOCTEXT("GildedCage", "Gilded Cage"),
				LOCTEXT("GildedCageD", "Golden bars fall around your target: for 4s everything inside is chilled, sundered and ground down."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 11, 12), 0.4f, 0.4f);
			U.Move.Shape = UltCircle(380.f);
			U.Move.TravelDistance = 900.f;
			U.Move.bPlaceAtTarget = true;
			U.Move.LingerSeconds = 4.f;
			U.Move.Hit = UltHit(U.GetName(), 3, 1, 6, DT::Mystical, EBabelStat::Luck, 15.f, 0.f);
			U.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 1);
		}
		{
			FBabelUltimateDef& U = Ult(L, "Stampede", S::Shadow, LOCTEXT("Stampede", "Stampede of Shades"),
				LOCTEXT("StampedeD", "Charge the length of the arena with every champion who fell here at your side. Untouchable while you run."),
				K::Dash, FBabelStatRequirement::Make(11, 12), 0.25f, 0.4f);
			U.Move.Shape.Shape = EBabelTelegraphShape::Line;
			U.Move.Shape.Length = 900.f;
			U.Move.Shape.Width = 220.f;
			U.Move.TravelDistance = 900.f;
			U.Move.Hit = UltHit(U.GetName(), 9, 2, 8, DT::Physical, EBabelStat::Dexterity, 80.f, 450.f);
			U.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
		}

		// Every ultimate gets a body language of its own: the biggest moves need the clearest silhouettes.
		const TPair<FName, EBabelCastStyle> Styles[] = {
			{ "TowerFall", EBabelCastStyle::Overhead }, { "ChorusOfTongues", EBabelCastStyle::Roar }, { "Ascendance", EBabelCastStyle::Roar },
			{ "LastWord", EBabelCastStyle::Vanish }, { "FortunesLedger", EBabelCastStyle::Channel }, { "GildedCage", EBabelCastStyle::Throw },
			{ "Stampede", EBabelCastStyle::Charge } };
		for (const TPair<FName, EBabelCastStyle>& Pair : Styles)
		{
			if (FBabelUltimateDef* U = L.FindByPredicate([&Pair](const FBabelUltimateDef& Def) { return Def.Id == Pair.Key; }))
			{
				U->Move.CastStyle = Pair.Value;
			}
		}
		return L;
	}
}

namespace BabelEconomyCatalog
{
	const TArray<FBabelTalismanDef>& Talismans()
	{
		static const TArray<FBabelTalismanDef> List = BuildTalismans();
		return List;
	}

	const FBabelTalismanDef* FindTalisman(FName Id)
	{
		return Talismans().FindByPredicate([Id](const FBabelTalismanDef& T) { return T.Id == Id; });
	}

	TArray<FName> BuildsInto(FName ComponentId)
	{
		TArray<FName> Out;
		for (const FBabelTalismanDef& T : Talismans())
		{
			if (T.Components.Contains(ComponentId))
			{
				Out.Add(T.Id);
			}
		}
		return Out;
	}

	const TArray<FBabelUltimateDef>& Ultimates()
	{
		static const TArray<FBabelUltimateDef> List = BuildUltimates();
		return List;
	}

	const FBabelUltimateDef* FindUltimate(FName Id)
	{
		return Ultimates().FindByPredicate([Id](const FBabelUltimateDef& U) { return U.Id == Id; });
	}

	FString DescribePassives(const TArray<FBabelPassive>& Passives)
	{
		TArray<FString> Parts;
		for (const FBabelPassive& P : Passives)
		{
			const int32 M = FMath::RoundToInt(P.Magnitude);
			switch (P.Effect)
			{
			case E::StatBoost:
			{
				static const TCHAR* Names[] = { TEXT("STR"), TEXT("DEX"), TEXT("INT"), TEXT("LUCK") };
				const int32 Index = FMath::Clamp(static_cast<int32>(P.Stat), 0, 3);
				Parts.Add(FString::Printf(TEXT("+%d %s"), M, Names[Index]));
				break;
			}
			case E::IronSkin:     Parts.Add(FString::Printf(TEXT("+%d armor"), M)); break;
			case E::RuneWard:     Parts.Add(FString::Printf(TEXT("+%d ward"), M)); break;
			case E::Vigor:        Parts.Add(FString::Printf(TEXT("+%d health"), M)); break;
			case E::Kindling:     Parts.Add(FString::Printf(TEXT("%d%% burn"), M)); break;
			case E::Frostbite:    Parts.Add(FString::Printf(TEXT("%d%% chill"), M)); break;
			case E::Hemorrhage:   Parts.Add(FString::Printf(TEXT("%d%% bleed"), M)); break;
			case E::Thorns:       Parts.Add(FString::Printf(TEXT("%d thorns"), M)); break;
			case E::Lifesteal:    Parts.Add(FString::Printf(TEXT("%d%% lifesteal"), M)); break;
			case E::Bash:         Parts.Add(FString::Printf(TEXT("%d%% bash"), M)); break;
			case E::Cleave:       Parts.Add(FString::Printf(TEXT("%d%% cleave"), M)); break;
			case E::Swiftness:    Parts.Add(FString::Printf(TEXT("+%d%% speed"), M)); break;
			case E::GoldFind:     Parts.Add(FString::Printf(TEXT("+%d%% gold"), M)); break;
			case E::Bounty:       Parts.Add(FString::Printf(TEXT("+%d streak bounty"), M)); break;
			case E::WrathGain:    Parts.Add(FString::Printf(TEXT("+%d%% wrath"), M)); break;
			case E::ArtMastery:   Parts.Add(FString::Printf(TEXT("-%d%% cooldowns"), M)); break;
			case E::Foresight:    Parts.Add(FString::Printf(TEXT("+%d%% telegraphs"), M)); break;
			case E::KeenEdge:     Parts.Add(FString::Printf(TEXT("crit range +%d"), M)); break;
			case E::Bloodthirst:  Parts.Add(FString::Printf(TEXT("heal %d on kill"), M)); break;
			case E::Executioner:  Parts.Add(TEXT("execute 1d8")); break;
			case E::Shatter:      Parts.Add(TEXT("shatter")); break;
			case E::HazardWalker: Parts.Add(TEXT("fireproof")); break;
			case E::Slipstream:   Parts.Add(TEXT("wider perfect dodge")); break;
			default: break;
			}
		}
		return FString::Join(Parts, TEXT(", "));
	}
}

namespace BabelEconomy
{
	int32 KillBounty(int32 Threat, bool bElite, bool bSummoned, int32 Streak, float BountyPerStreak, float GoldFindPct)
	{
		const float Base = bSummoned ? 1.f : 3.f * FMath::Max(1, Threat) + (bElite ? 12.f : 0.f);
		const float StreakBonus = BountyPerStreak * FMath::Clamp(Streak, 0, 10);
		return FMath::Max(1, FMath::RoundToInt((Base + StreakBonus) * (1.f + GoldFindPct / 100.f)));
	}

	int32 WaveBounty(int32 FloorIndex, float GoldFindPct)
	{
		return FMath::RoundToInt((10.f + 3.f * FloorIndex) * (1.f + GoldFindPct / 100.f));
	}

	int32 RivalBounty(int32 FloorIndex, float GoldFindPct)
	{
		return FMath::RoundToInt((40.f + 10.f * FloorIndex) * (1.f + GoldFindPct / 100.f));
	}

	int32 Interest(int32 Gold, int32 Cap)
	{
		return FMath::Clamp(Gold / 10, 0, FMath::Max(0, Cap));
	}

	int32 TotalCost(FName TalismanId)
	{
		const FBabelTalismanDef* T = BabelEconomyCatalog::FindTalisman(TalismanId);
		if (!T)
		{
			return 0;
		}
		int32 Sum = T->Cost;
		for (const FName& C : T->Components)
		{
			Sum += TotalCost(C);
		}
		return Sum;
	}

	int32 BuildPrice(FName TalismanId, const TArray<FName>& Carried, TArray<int32>* OutUsedIndices)
	{
		const FBabelTalismanDef* T = BabelEconomyCatalog::FindTalisman(TalismanId);
		if (!T)
		{
			return 0;
		}
		int32 Price = T->Cost;
		TArray<bool> Used;
		Used.Init(false, Carried.Num());
		for (const FName& C : T->Components)
		{
			int32 Found = INDEX_NONE;
			for (int32 i = 0; i < Carried.Num(); ++i)
			{
				if (!Used[i] && Carried[i] == C)
				{
					Found = i;
					break;
				}
			}
			if (Found != INDEX_NONE)
			{
				Used[Found] = true;
				if (OutUsedIndices)
				{
					OutUsedIndices->Add(Found);
				}
			}
			else
			{
				Price += TotalCost(C);
			}
		}
		return Price;
	}

	int32 SellPrice(FName TalismanId)
	{
		return TotalCost(TalismanId) / 2;
	}

	int32 DraughtPrice(int32 FloorIndex) { return 30 + 5 * FloorIndex; }
	int32 TomePrice(int32 TomesBought) { return 70 + 35 * FMath::Max(0, TomesBought); }
	int32 LessonPrice(int32 FloorIndex) { return 55 + 10 * FloorIndex; }
	int32 BlessingPrice(int32 FloorIndex) { return 85 + 10 * FloorIndex; }
	int32 ShopRerollPrice(int32 RerollsThisVisit) { return 8 + 6 * FMath::Max(0, RerollsThisVisit); }

	int32 BlessingPriceForTier(int32 TierIndex, int32 FloorIndex)
	{
		static const int32 Base[] = { 60, 110, 180, 280 };
		return Base[FMath::Clamp(TierIndex, 0, 3)] + 10 * FMath::Max(0, FloorIndex);
	}

	int32 FateTokenPrice(int32 TokensBought) { return 45 + 15 * FMath::Max(0, TokensBought); }

	float LuckGoldFindPct(int32 Luck) { return FMath::Clamp(3.f * (Luck - 10), 0.f, 30.f); }

	EBabelBrokerTheme RollBrokerTheme(int32 FloorIndex, int32 Luck, EBabelBrokerTheme Last, FRandomStream& Rng)
	{
		const float LuckLean = FMath::Max(0.f, 0.06f * (Luck - 10));
		struct FThemeWeight { EBabelBrokerTheme Theme; float Weight; };
		TArray<FThemeWeight, TInlineAllocator<5>> W;
		W.Add({ EBabelBrokerTheme::ArmsDealer, 1.f });
		W.Add({ EBabelBrokerTheme::Apothecary, 0.8f });
		W.Add({ EBabelBrokerTheme::Charmwright, 0.8f });
		W.Add({ EBabelBrokerTheme::Temple, 0.9f + LuckLean });
		if (FloorIndex >= 2)
		{
			W.Add({ EBabelBrokerTheme::Reliquary, 0.5f + 0.1f * FloorIndex + 2.f * LuckLean });
		}
		float Total = 0.f;
		for (FThemeWeight& T : W)
		{
			if (T.Theme == Last)
			{
				T.Weight *= 0.25f; // the same keeper twice in a row happens, but rarely
			}
			Total += T.Weight;
		}
		float Roll = Rng.FRandRange(0.f, Total);
		for (const FThemeWeight& T : W)
		{
			Roll -= T.Weight;
			if (Roll <= 0.f)
			{
				return T.Theme;
			}
		}
		return W.Last().Theme;
	}

	FString BrokerThemeName(EBabelBrokerTheme Theme)
	{
		switch (Theme)
		{
		case EBabelBrokerTheme::ArmsDealer: return TEXT("THE ARMS DEALER");
		case EBabelBrokerTheme::Apothecary: return TEXT("THE APOTHECARY");
		case EBabelBrokerTheme::Charmwright: return TEXT("THE CHARMWRIGHT");
		case EBabelBrokerTheme::Temple: return TEXT("THE WAYSIDE TEMPLE");
		case EBabelBrokerTheme::Reliquary: return TEXT("THE RELIQUARY");
		default: return TEXT("THE BROKER");
		}
	}

	FString BrokerThemeLine(EBabelBrokerTheme Theme)
	{
		switch (Theme)
		{
		case EBabelBrokerTheme::ArmsDealer: return TEXT("Racks of forged steel, and a sack nobody has opened.");
		case EBabelBrokerTheme::Apothecary: return TEXT("Every bottle in the tower, and none of them labelled honestly.");
		case EBabelBrokerTheme::Charmwright: return TEXT("Bring what you carry: she finishes it.");
		case EBabelBrokerTheme::Temple: return TEXT("Blessings, priced by how rare the god is feeling.");
		case EBabelBrokerTheme::Reliquary: return TEXT("Two relics behind glass. Saved up? Good.");
		default: return FString();
		}
	}

	float WrathFromDealing(float Damage, float WrathGainPct)
	{
		return FMath::Max(0.f, Damage) * 0.6f * (1.f + WrathGainPct / 100.f);
	}

	float WrathFromTaking(float Damage, float WrathGainPct)
	{
		return FMath::Max(0.f, Damage) * 1.2f * (1.f + WrathGainPct / 100.f);
	}
}

#undef LOCTEXT_NAMESPACE
