#include "Data/BabelVault.h"

#define LOCTEXT_NAMESPACE "BabelVault"

namespace
{
	using E = EBabelAugmentEffect;

	FBabelPassive VaultP(E Effect, float Magnitude) { return FBabelPassive::Make(Effect, Magnitude); }

	FBabelRelicDef& VaultRelic(TArray<FBabelRelicDef>& L, FName Id, const FText& Name, const FText& Desc, int32 Price,
		std::initializer_list<FBabelPassive> Passives, const FBabelStatRequirement& Req, EBabelForce Force)
	{
		FBabelRelicDef& R = L.AddDefaulted_GetRef();
		R.Id = Id;
		R.Name = Name;
		R.Description = Desc;
		R.Price = Price;
		R.Passives = TArray<FBabelPassive>(Passives);
		R.Requirement = Req;
		R.Force = Force;
		return R;
	}

	TArray<FBabelRelicDef> BuildVaultRelics()
	{
		TArray<FBabelRelicDef> L;
		using Fo = EBabelForce;
		using Req = FBabelStatRequirement;

		// ---- Money that makes money ----
		VaultRelic(L, "UsurersCrown", LOCTEXT("UsurersCrown", "Crown of the Usurer"),
			LOCTEXT("UsurersCrownD", "+30% gold, and up to 10 more interest each floor: savings keep earning past 80."), 220,
			{ VaultP(E::GoldFind, 30.f) }, Req::Make(0, 0, 0, 12), Fo::Culture).InterestCapBonus = 10;
		VaultRelic(L, "BrokersThumb", LOCTEXT("BrokersThumb", "The Broker's Thumb"),
			LOCTEXT("BrokersThumbD", "Everything on the Broker's shelf costs 20% less. +2 gold per kill in your streak."), 240,
			{ VaultP(E::Bounty, 2.f) }, Req(), Fo::Culture).DiscountPct = 20;

		// ---- Build engines ----
		VaultRelic(L, "FirstKilnHeart", LOCTEXT("FirstKilnHeart", "Heart of the First Kiln"),
			LOCTEXT("FirstKilnHeartD", "Heavies quake a second time, hits burn 25% of the time, +30 max health."), 320,
			{ VaultP(E::Afterquake, 1.f), VaultP(E::Kindling, 25.f), VaultP(E::Vigor, 30.f) }, Req::Make(14), Fo::Demonic);
		VaultRelic(L, "SeventhChoirStone", LOCTEXT("SeventhChoirStone", "The Seventh Choir Stone"),
			LOCTEXT("SeventhChoirStoneD", "Skill echoes hit for 80%, runed skills +3, every cooldown runs 15% faster."), 340,
			{ VaultP(E::EchoChamber, 1.f), VaultP(E::RuneResonance, 3.f), VaultP(E::ArtMastery, 15.f) }, Req::Make(0, 0, 14), Fo::Angelic);
		VaultRelic(L, "GildedFate", LOCTEXT("GildedFate", "Gilded Fate"),
			LOCTEXT("GildedFateD", "Sixes explode, damage rolls twice and keeps the higher, crit range +1."), 360,
			{ VaultP(E::SixesExplode, 1.f), VaultP(E::BrutalRolls, 1.f), VaultP(E::KeenEdge, 1.f) }, Req::Make(0, 0, 0, 14), Fo::Spirit);
		VaultRelic(L, "CouriersLetter", LOCTEXT("CouriersLetter", "The Courier's Last Letter"),
			LOCTEXT("CouriersLetterD", "Dash strikes drag the crowd in, +12% speed, a wider perfect dodge."), 300,
			{ VaultP(E::Undertow, 1.f), VaultP(E::Swiftness, 12.f), VaultP(E::Slipstream, 0.1f) }, Req::Make(0, 14), Fo::Spirit);
		VaultRelic(L, "SeraphTongue", LOCTEXT("SeraphTongue", "Tongue of Seraphs"),
			LOCTEXT("SeraphTongueD", "A parry answers with a shockwave, parried shots fly back, ripostes hit 50% harder."), 300,
			{ VaultP(E::Retort, 1.f), VaultP(E::MirrorWard, 1.f), VaultP(E::Riposteur, 50.f) }, Req::Make(12, 0, 12), Fo::Angelic);
		VaultRelic(L, "BloodContract", LOCTEXT("BloodContract", "Contract in Blood"),
			LOCTEXT("BloodContractD", "Heal 10% of the damage you deal, kills take 2s off every cooldown, killing blows carry over."), 380,
			{ VaultP(E::Lifesteal, 10.f), VaultP(E::Bloodrush, 2.f), VaultP(E::Overkill, 1.f) }, Req::Make(12, 12), Fo::Demonic);
		VaultRelic(L, "ArchitectsRule", LOCTEXT("ArchitectsRule", "The Architect's Rule"),
			LOCTEXT("ArchitectsRuleD", "Your first hit of a duel rolls max, a perfect dodge makes the next hit roll max, telegraphs last 25% longer."), 400,
			{ VaultP(E::TowersFavor, 1.f), VaultP(E::PerfectRead, 1.f), VaultP(E::Foresight, 25.f) }, Req::Make(12, 12, 12, 12), Fo::Neutral);
		VaultRelic(L, "OldGrudges", LOCTEXT("OldGrudges", "Ember of Old Grudges"),
			LOCTEXT("OldGrudgesD", "Wrath fills 60% faster, and dash strikes and finishers make enemies deal 30% less for 4s."), 280,
			{ VaultP(E::WrathGain, 60.f), VaultP(E::Unnerve, 30.f) }, Req::Make(13), Fo::Neutral);
		return L;
	}
}

namespace BabelVault
{
	const TArray<FBabelRelicDef>& Relics()
	{
		static const TArray<FBabelRelicDef> List = BuildVaultRelics();
		return List;
	}

	const FBabelRelicDef* Find(FName Id)
	{
		return Relics().FindByPredicate([Id](const FBabelRelicDef& R) { return R.Id == Id; });
	}

	int32 Price(const FBabelRelicDef& Def, int32 FloorIndex)
	{
		return Def.Price + 15 * FMath::Max(0, FloorIndex);
	}

	FName Roll(const TArray<FName>& Owned, const FBabelStats& Stats, FRandomStream& Rng)
	{
		TArray<FName> Fits, Others;
		for (const FBabelRelicDef& R : Relics())
		{
			if (Owned.Contains(R.Id))
			{
				continue;
			}
			(R.Requirement.IsMetBy(Stats) ? Fits : Others).Add(R.Id);
		}
		// Mostly something you can use; sometimes a relic to save toward.
		const TArray<FName>& Pick = Fits.Num() && (Others.Num() == 0 || Rng.FRand() < 0.75f) ? Fits : Others;
		return Pick.Num() ? Pick[Rng.RandRange(0, Pick.Num() - 1)] : NAME_None;
	}
}

#undef LOCTEXT_NAMESPACE
