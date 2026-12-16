#include "Misc/AutomationTest.h"
#include "Combat/BabelComboFields.h"
#include "Combat/BabelPhaseShift.h"
#include "Combat/BabelWeaponArt.h"
#include "Data/BabelAugmentTree.h"
#include "Game/BabelCoach.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelEconomyCatalog.h"
#include "Progression/BabelBuildComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelTreeTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAugmentTreeLinksTest, "Babel.Augments.Tree.LinksAreReal", BabelTreeTestFlags)
bool FBabelAugmentTreeLinksTest::RunTest(const FString& Parameters)
{
	for (const TPair<FName, TArray<FName>>& Pair : BabelAugmentTree::AllLinks())
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Pair.Key);
		TestNotNull(*FString::Printf(TEXT("%s exists"), *Pair.Key.ToString()), Def);
		TestTrue(*FString::Printf(TEXT("%s has a prerequisite"), *Pair.Key.ToString()), Pair.Value.Num() > 0);
		for (const FName& Need : Pair.Value)
		{
			TestNotNull(*FString::Printf(TEXT("%s needs real %s"), *Pair.Key.ToString(), *Need.ToString()), BabelCatalog::FindAugment(Need));
			TestTrue(*FString::Printf(TEXT("%s doesn't need itself"), *Pair.Key.ToString()), Need != Pair.Key);
		}
		// Every branch can be reached: at least one prerequisite is a root or leads back to one (no cycles).
		TSet<FName> Seen;
		TArray<FName> Frontier = { Pair.Key };
		bool bReachesRoot = false;
		while (Frontier.Num() && !bReachesRoot)
		{
			const FName Id = Frontier.Pop();
			if (Seen.Contains(Id))
			{
				continue;
			}
			Seen.Add(Id);
			const TArray<FName>& Needs = BabelAugmentTree::Prerequisites(Id);
			bReachesRoot |= Needs.Num() == 0;
			Frontier.Append(Needs);
		}
		TestTrue(*FString::Printf(TEXT("%s reaches a root"), *Pair.Key.ToString()), bReachesRoot);
	}
	TestTrue(TEXT("Loaded Die opens Sixes Explode"), BabelAugmentTree::Opens(TEXT("LoadedDie")).Contains(FName(TEXT("SixesExplode"))));
	TestFalse(TEXT("roots describe no prerequisite"), BabelAugmentTree::DescribePrerequisites(TEXT("LoadedDie")).Len() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAugmentTreeGateTest, "Babel.Augments.Tree.GatesOffersAndPicks", BabelTreeTestFlags)
bool FBabelAugmentTreeGateTest::RunTest(const FString& Parameters)
{
	UBabelBuildComponent* Build = NewObject<UBabelBuildComponent>();
	Build->InitFromChampion(TEXT("Bard"));
	// Offers never include a branch whose seed you don't hold.
	FRandomStream Rng(77);
	for (int32 Round = 0; Round < 30; ++Round)
	{
		for (const FName& Id : Build->RollAugmentChoices(3, EBabelForce::Spirit, Rng, 4))
		{
			TestTrue(*FString::Printf(TEXT("%s prerequisites held"), *Id.ToString()), BabelAugmentTree::PrerequisitesMet(Id, Build->GetAugments()));
		}
	}
	// And a branch can't be taken directly.
	const bool bHadSeed = Build->GetAugments().Contains(FName(TEXT("Slipstream")));
	if (!bHadSeed)
	{
		TestFalse(TEXT("Perfect Read needs Slipstream first"), Build->AddAugment(TEXT("PerfectRead")));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAugmentTierTest, "Babel.Augments.Tree.TiersClimbWithFloorsAndLuck", BabelTreeTestFlags)
bool FBabelAugmentTierTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("no epics on the first floor"), BabelAugmentTree::TierWeight(EBabelRarity::Epic, 0, 10) == 0.f);
	TestTrue(TEXT("no legendaries before the fourth"), BabelAugmentTree::TierWeight(EBabelRarity::Legendary, 2, 10) == 0.f);
	TestTrue(TEXT("legendaries open on the fourth"), BabelAugmentTree::TierWeight(EBabelRarity::Legendary, 3, 10) > 0.f);
	TestTrue(TEXT("commons fade as you climb"),
		BabelAugmentTree::TierWeight(EBabelRarity::Common, 6, 10) < BabelAugmentTree::TierWeight(EBabelRarity::Common, 0, 10));
	TestTrue(TEXT("LUCK leans toward rares"),
		BabelAugmentTree::TierWeight(EBabelRarity::Rare, 2, 18) > BabelAugmentTree::TierWeight(EBabelRarity::Rare, 2, 10));
	TestTrue(TEXT("LUCK doesn't touch commons"),
		BabelAugmentTree::TierWeight(EBabelRarity::Common, 2, 18) == BabelAugmentTree::TierWeight(EBabelRarity::Common, 2, 10));

	// Every tier has something in it, and chain ends sit above Common.
	int32 PerTier[4] = {};
	for (const FBabelAugmentDef& Def : BabelCatalog::Augments())
	{
		++PerTier[FMath::Clamp(int32(BabelAugmentTree::Tier(Def)), 0, 3)];
		if (BabelAugmentTree::Prerequisites(Def.Id).Num() > 0)
		{
			TestTrue(*FString::Printf(TEXT("%s is above Common"), *Def.Id.ToString()), BabelAugmentTree::Tier(Def) != EBabelRarity::Common);
		}
	}
	for (int32 i = 0; i < 4; ++i)
	{
		TestTrue(*FString::Printf(TEXT("tier %d is stocked"), i), PerTier[i] > 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBrokerThemeTest, "Babel.Economy.BrokerThemesAndLuck", BabelTreeTestFlags)
bool FBabelBrokerThemeTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(5);
	bool bReliquaryEarly = false;
	int32 Seen[5] = {};
	EBabelBrokerTheme Last = EBabelBrokerTheme::ArmsDealer;
	for (int32 i = 0; i < 400; ++i)
	{
		bReliquaryEarly |= BabelEconomy::RollBrokerTheme(1, 14, Last, Rng) == EBabelBrokerTheme::Reliquary;
		Last = BabelEconomy::RollBrokerTheme(5, 12, Last, Rng);
		++Seen[uint8(Last)];
	}
	TestFalse(TEXT("no reliquary before floor 3"), bReliquaryEarly);
	for (int32 i = 0; i < 5; ++i)
	{
		TestTrue(*FString::Printf(TEXT("keeper %d shows up"), i), Seen[i] > 0);
		TestFalse(TEXT("keeper named"), BabelEconomy::BrokerThemeName(static_cast<EBabelBrokerTheme>(i)).IsEmpty());
	}
	TestTrue(TEXT("LUCK 10 finds no extra gold"), BabelEconomy::LuckGoldFindPct(10) == 0.f);
	TestTrue(TEXT("LUCK 14 finds +12%"), FMath::IsNearlyEqual(BabelEconomy::LuckGoldFindPct(14), 12.f));
	TestTrue(TEXT("LUCK gold find is capped"), BabelEconomy::LuckGoldFindPct(30) == 30.f);
	TestTrue(TEXT("fate gets dearer"), BabelEconomy::FateTokenPrice(2) > BabelEconomy::FateTokenPrice(0));
	TestTrue(TEXT("legendary blessings cost the most"), BabelEconomy::BlessingPriceForTier(3, 4) > BabelEconomy::BlessingPriceForTier(1, 4));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelComboTableTest, "Babel.Combat.ComboFields.Table", BabelTreeTestFlags)
bool FBabelComboTableTest::RunTest(const FString& Parameters)
{
	TSet<FString> Names;
	for (uint8 F = uint8(EBabelComboField::Fire); F <= uint8(EBabelComboField::Venom); ++F)
	{
		for (uint8 K = uint8(EBabelComboFinisher::Burst); K <= uint8(EBabelComboFinisher::Sweep); ++K)
		{
			const FBabelComboResult R = BabelCombo::Resolve(static_cast<EBabelComboField>(F), static_cast<EBabelComboFinisher>(K));
			TestTrue(TEXT("every pair resolves"), R.IsValid());
			TestFalse(TEXT("every combo is named"), R.Name.IsEmpty());
			TestFalse(*FString::Printf(TEXT("%s named once"), *R.Name), Names.Contains(R.Name));
			Names.Add(R.Name);
			// Every combo does something you can feel.
			const bool bDoesSomething = R.AddStatus.IsSet() || R.DamageScale > 1.f || R.KnockbackScale > 1.f || R.ExtraBurstRadius > 0.f
				|| R.HasBuff() || R.HealFraction > 0.f;
			TestTrue(*FString::Printf(TEXT("%s does something"), *R.Name), bDoesSomething);
		}
	}
	TestFalse(TEXT("no field, no combo"), BabelCombo::Resolve(EBabelComboField::None, EBabelComboFinisher::Burst).IsValid());
	TestTrue(TEXT("zones lay fields, they don't finish"), BabelCombo::FinisherFor(EBabelArtKind::Zone, true) == EBabelComboFinisher::None);
	TestTrue(TEXT("a leap is a leap finisher"), BabelCombo::FinisherFor(EBabelArtKind::Leap, true) == EBabelComboFinisher::Leap);
	TestTrue(TEXT("a volley shoots through"), BabelCombo::FinisherFor(EBabelArtKind::Volley, false) == EBabelComboFinisher::Projectile);

	FBabelAttack Burning;
	Burning.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.5f);
	TestTrue(TEXT("burning ground is a fire field"), BabelCombo::FieldFromHit(Burning) == EBabelComboField::Fire);
	TestTrue(TEXT("healing ground is light"), BabelCombo::FieldFromHit(Burning, true) == EBabelComboField::Light);
	FBabelAttack Plain;
	TestTrue(TEXT("plain physical ground holds nothing"), BabelCombo::FieldFromHit(Plain) == EBabelComboField::None);
	TestTrue(TEXT("enemies fed by frost chill"), BabelCombo::EnemyInfusion(EBabelComboField::Frost).Status == EBabelStatus::Chill);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPhaseShiftTest, "Babel.Bosses.PhaseShiftChoreography", BabelTreeTestFlags)
bool FBabelPhaseShiftTest::RunTest(const FString& Parameters)
{
	for (bool bFinal : { false, true })
	{
		// Beats run in order and end.
		uint8 LastBeat = 0;
		for (float T = 0.f; T < BabelPhaseShift::TotalTime(bFinal) + 0.2f; T += 0.05f)
		{
			const uint8 Beat = uint8(BabelPhaseShift::Sample(T, bFinal).Beat);
			TestTrue(TEXT("beats never go backwards"), Beat >= LastBeat);
			LastBeat = Beat;
		}
		TestTrue(TEXT("it ends"), LastBeat == uint8(EBabelPhaseBeat::Done));
		TestTrue(TEXT("it rises"), BabelPhaseShift::Sample(BabelPhaseShift::BeatStart(EBabelPhaseBeat::Gather, bFinal) + 0.1f, bFinal).Lift > 100.f);
		TestTrue(TEXT("it lands before the roar"), BabelPhaseShift::Sample(BabelPhaseShift::BeatStart(EBabelPhaseBeat::Roar, bFinal) + 0.01f, bFinal).Lift < 1.f);

		// Rings: inside out, landing in order during Gather, with a gap you can stand in, all outside the dive.
		float PrevOuter = BabelPhaseShift::DiveRadius(bFinal);
		float PrevLand = BabelPhaseShift::BeatStart(EBabelPhaseBeat::Gather, bFinal);
		for (int32 i = 0; i < BabelPhaseShift::RingCount(bFinal); ++i)
		{
			float Inner = 0.f, Outer = 0.f, LandAt = 0.f;
			BabelPhaseShift::Ring(i, bFinal, Inner, Outer, LandAt);
			TestTrue(TEXT("a body-wide gap before each ring"), Inner - PrevOuter >= 90.f);
			TestTrue(TEXT("rings land in order"), LandAt > PrevLand);
			TestTrue(TEXT("rings land before the dive"), LandAt < BabelPhaseShift::BeatStart(EBabelPhaseBeat::Roar, bFinal));
			TestTrue(TEXT("never below the fair telegraph minimum"), LandAt - BabelPhaseShift::BeatStart(EBabelPhaseBeat::Gather, bFinal) >= 0.45f);
			PrevOuter = Outer;
			PrevLand = LandAt;
		}
	}
	TestTrue(TEXT("the last phase is bigger"), BabelPhaseShift::TotalTime(true) > BabelPhaseShift::TotalTime(false));
	TestTrue(TEXT("and throws another ring"), BabelPhaseShift::RingCount(true) > BabelPhaseShift::RingCount(false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelComboRolesTest, "Babel.Combat.ComboFields.RolesAndSteps", BabelTreeTestFlags)
bool FBabelComboRolesTest::RunTest(const FString& Parameters)
{
	FBabelWeaponArt Pool;
	Pool.Kind = EBabelArtKind::Zone;
	Pool.LingerSeconds = 3.f;
	Pool.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.5f);
	FBabelWeaponArt Jump;
	Jump.Kind = EBabelArtKind::Leap;
	TestTrue(TEXT("a burning zone lays fire"), BabelCombo::FieldForMove(Pool) == EBabelComboField::Fire);
	TestTrue(TEXT("a leap lays nothing"), BabelCombo::FieldForMove(Jump) == EBabelComboField::None);
	TestEqual(TEXT("fire + leap is a comet, either way round"), BabelCombo::PairName(Pool, Jump), FString(TEXT("Comet")));
	TestEqual(TEXT("...and the other way"), BabelCombo::PairName(Jump, Pool), FString(TEXT("Comet")));
	TestTrue(TEXT("two leaps don't pair"), BabelCombo::PairName(Jump, Jump).IsEmpty());
	TestFalse(TEXT("roles are described"), BabelCombo::DescribeMoveRole(Pool).IsEmpty());
	FBabelWeaponArt Named = Jump;
	Named.LingerSeconds = 2.f;
	Named.Field = EBabelComboField::Storm;
	TestTrue(TEXT("an authored field wins"), BabelCombo::FieldForMove(Named) == EBabelComboField::Storm);
	for (uint8 F = uint8(EBabelComboField::Fire); F <= uint8(EBabelComboField::Venom); ++F)
	{
		const FBabelComboResult Step = BabelCombo::ResolveStep(static_cast<EBabelComboField>(F));
		TestTrue(TEXT("every field gives a step"), Step.IsValid() && !Step.Name.IsEmpty() && (Step.HasBuff() || Step.HealFraction > 0.f));
		TestTrue(TEXT("steps don't touch the hit"), !Step.AddStatus.IsSet() && Step.DamageScale == 1.f);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCoachTest, "Babel.Game.CoachTipsOnceInTurn", BabelTreeTestFlags)
bool FBabelCoachTest::RunTest(const FString& Parameters)
{
	FBabelCoach Coach;
	Coach.Offer(EBabelTip::OwnField, 0.f);
	TestFalse(TEXT("the first tip shows at once"), Coach.GetCurrentText().IsEmpty());
	Coach.Tick(2.f);
	TestFalse(TEXT("first tip shows"), Coach.GetCurrentText().IsEmpty());
	Coach.Offer(EBabelTip::Broker, 2.5f);
	TestEqual(TEXT("second tip waits"), Coach.NumQueued(), 1);
	Coach.Offer(EBabelTip::OwnField, 3.f);
	TestEqual(TEXT("a seen tip never repeats"), Coach.NumQueued(), 1);
	Coach.Tick(2.f + FBabelCoach::ShowSeconds + 0.1f);
	TestTrue(TEXT("a pause between tips"), Coach.GetCurrentText().IsEmpty());
	Coach.Tick(2.f + FBabelCoach::ShowSeconds + FBabelCoach::GapSeconds + 0.2f);
	TestEqual(TEXT("then the next"), Coach.GetCurrentText(), FBabelCoach::Text(EBabelTip::Broker));
	Coach.bEnabled = false;
	TestTrue(TEXT("off means silent"), Coach.GetCurrentText().IsEmpty());
	for (uint8 T = 0; T < uint8(EBabelTip::Count); ++T)
	{
		TestFalse(TEXT("every tip has text"), FBabelCoach::Text(static_cast<EBabelTip>(T)).IsEmpty());
	}
	return true;
}

#endif
