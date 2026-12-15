#include "Misc/AutomationTest.h"
#include "Combat/BabelOmens.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelOmenTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelOmenSealTest, "Babel.Omens.Seal", BabelOmenTestFlags)
bool FBabelOmenSealTest::RunTest(const FString& Parameters)
{
	FBabelSeal Seal;
	Seal.Feed();
	TestFalse(TEXT("feeding nothing plants nothing"), Seal.IsSet());
	Seal.Plant(10.f);
	TestEqual(TEXT("planted with one stack"), Seal.Stacks, 1);
	TestFalse(TEXT("not due before the fuse"), Seal.IsDue(10.5f));
	Seal.Plant(10.3f);
	TestEqual(TEXT("a second heavy feeds, not replants"), Seal.Stacks, 2);
	TestEqual(TEXT("and doesn't restart the fuse"), Seal.TimeLeft(10.3f), BabelOmens::SealFuse - 0.3f, 0.001f);
	for (int32 i = 0; i < 20; ++i)
	{
		Seal.Feed();
	}
	TestEqual(TEXT("stacks cap"), Seal.Stacks, BabelOmens::SealMaxStacks);
	TestTrue(TEXT("due after the fuse"), Seal.IsDue(10.f + BabelOmens::SealFuse));
	TestEqual(TEXT("burst: die + per stack"), Seal.BurstDamage(3, 4), 4 + 3 * BabelOmens::SealMaxStacks);
	Seal.Clear();
	TestFalse(TEXT("cleared"), Seal.IsSet());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelOmenCountersTest, "Babel.Omens.Counters", BabelOmenTestFlags)
bool FBabelOmenCountersTest::RunTest(const FString& Parameters)
{
	FBabelOverwhelm Over;
	int32 Fired = 0;
	for (int32 i = 1; i <= 30; ++i)
	{
		const bool bNow = Over.Note();
		Fired += bNow ? 1 : 0;
		if (i == BabelOmens::OverwhelmEvery)
		{
			TestTrue(TEXT("the tenth overwhelms"), bNow);
		}
	}
	TestEqual(TEXT("every tenth, three in thirty"), Fired, 3);
	TestEqual(TEXT("a full count to the next"), Over.Left(), BabelOmens::OverwhelmEvery);
	TestEqual(TEXT("6% of 200 HP + 6"), BabelOmens::OverwhelmDamage(200.f, 6.f), 18);

	FBabelGrudge Grudge;
	Grudge.Take(20.f, 50.f, 0.f);
	TestTrue(TEXT("warm"), Grudge.IsReady(1.f));
	Grudge.Take(200.f, 50.f, 1.f);
	TestEqual(TEXT("capped"), Grudge.Bank, BabelOmens::GrudgeCap, 0.001f);
	TestEqual(TEXT("paid back in full while warm"), Grudge.Spend(2.f), static_cast<int32>(BabelOmens::GrudgeCap));
	TestEqual(TEXT("empty after"), Grudge.Spend(2.1f), 0);
	Grudge.Take(10.f, 50.f, 5.f);
	TestEqual(TEXT("a cold grudge is forgotten"), Grudge.Spend(5.f + BabelOmens::GrudgeSeconds + 0.1f), 0);

	TestEqual(TEXT("overkill: the spare"), BabelOmens::OverkillExcess(7.f, 20), 13);
	TestEqual(TEXT("no spare"), BabelOmens::OverkillExcess(30.f, 20), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelOmenRulesTest, "Babel.Omens.Rules", BabelOmenTestFlags)
bool FBabelOmenRulesTest::RunTest(const FString& Parameters)
{
	const TArray<int32> Jumps = BabelOmens::PickArcTargets({ 500.f, 120.f, 300.f, 90.f }, BabelOmens::ArcRange, BabelOmens::ArcJumps);
	TestEqual(TEXT("two jumps"), Jumps.Num(), 2);
	TestTrue(TEXT("nearest first, out of range skipped"), Jumps.Num() == 2 && Jumps[0] == 3 && Jumps[1] == 1);
	TestEqual(TEXT("nobody near: no arc"), BabelOmens::PickArcTargets({ 900.f }, BabelOmens::ArcRange, 2).Num(), 0);

	TestEqual(TEXT("exposed +20%"), BabelOmens::IncomingScale(true, 20.f, false, 30.f), 1.2f, 0.001f);
	TestEqual(TEXT("unnerved -30%"), BabelOmens::IncomingScale(false, 20.f, true, 30.f), 0.7f, 0.001f);
	TestEqual(TEXT("both"), BabelOmens::IncomingScale(true, 20.f, true, 30.f), 0.84f, 0.001f);
	TestEqual(TEXT("neither"), BabelOmens::IncomingScale(false, 20.f, false, 30.f), 1.f, 0.001f);

	// Every omen hit is marked, so omens never set each other off forever.
	FBabelAttack Heavy;
	Heavy.BaseDamage = 12;
	const FBabelAttack Hits[] = { BabelOmens::MakeArc(2), BabelOmens::MakeSealBurst(10), BabelOmens::MakeAfterquake(Heavy),
		BabelOmens::MakeRetort(Heavy), BabelOmens::MakeOverwhelm(15), BabelOmens::MakeCarry(5, FText::GetEmpty(), EBabelDamageType::Physical) };
	for (const FBabelAttack& A : Hits)
	{
		TestTrue(TEXT("marked as an omen"), A.bOmen);
		TestTrue(TEXT("can't be parried"), A.bUnparryable);
		TestEqual(TEXT("costs nothing"), A.StaminaCost, 0.f);
		TestEqual(TEXT("links nothing"), static_cast<int32>(A.ComboLink), 0);
	}
	TestEqual(TEXT("afterquake: half the heavy"), BabelOmens::MakeAfterquake(Heavy).BaseDamage, 6);

	FBabelSeal Seal;
	TestEqual(TEXT("clean body, no text"), BabelOmens::Describe(false, false, Seal, 0.f), FString());
	Seal.Plant(0.f);
	TestTrue(TEXT("seal shows"), BabelOmens::Describe(true, false, Seal, 0.f).Contains(TEXT("SEAL x1")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelOmenCatalogTest, "Babel.Omens.Catalog", BabelOmenTestFlags)
bool FBabelOmenCatalogTest::RunTest(const FString& Parameters)
{
	using E = EBabelAugmentEffect;
	struct FExpect { const TCHAR* Id; E Effect; EBabelAugmentSlot Slot; };
	const FExpect Expect[] = {
		{ TEXT("Arcwire"), E::Arcwire, EBabelAugmentSlot::Attack },
		{ TEXT("Reckoning"), E::Reckoning, EBabelAugmentSlot::Heavy },
		{ TEXT("Afterquake"), E::Afterquake, EBabelAugmentSlot::Heavy },
		{ TEXT("Undertow"), E::Undertow, EBabelAugmentSlot::Dash },
		{ TEXT("Unnerve"), E::Unnerve, EBabelAugmentSlot::Dash },
		{ TEXT("Retort"), E::Retort, EBabelAugmentSlot::Parry },
		{ TEXT("LaidBare"), E::LaidBare, EBabelAugmentSlot::None },
		{ TEXT("Overwhelm"), E::Overwhelm, EBabelAugmentSlot::None },
		{ TEXT("Overkill"), E::Overkill, EBabelAugmentSlot::None },
		{ TEXT("Grudge"), E::Grudge, EBabelAugmentSlot::None },
	};
	for (const FExpect& X : Expect)
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(X.Id);
		if (!TestNotNull(*FString::Printf(TEXT("%s exists"), X.Id), Def))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s: effect"), X.Id), Def->Effect == X.Effect);
		TestTrue(*FString::Printf(TEXT("%s: slot"), X.Id), BabelAugments::SlotOf(*Def) == X.Slot);
		TestFalse(*FString::Printf(TEXT("%s: not filler"), X.Id), BabelAugments::IsFiller(Def->Effect));
		TestFalse(*FString::Printf(TEXT("%s: offered in the demo"), X.Id), Def->bNeedsSpells);
		TestFalse(*FString::Printf(TEXT("%s: has a description"), X.Id), Def->Description.IsEmpty());
	}
	const FBabelAugmentDef* Storm = BabelCatalog::FindAugment(TEXT("StormVerdict"));
	if (TestNotNull(TEXT("Storm Verdict"), Storm))
	{
		TestTrue(TEXT("arcs and seals"), Storm->Carries(E::Arcwire) && Storm->Carries(E::Reckoning));
		TestTrue(TEXT("a Concord"), BabelAugments::IsConcord(*Storm));
	}
	const FBabelAugmentDef* Riptide = BabelCatalog::FindAugment(TEXT("RiptideFurnace"));
	if (TestNotNull(TEXT("Riptide Furnace"), Riptide))
	{
		TestTrue(TEXT("pull, quake, overwhelm"), Riptide->Carries(E::Undertow) && Riptide->Carries(E::Afterquake) && Riptide->Carries(E::Overwhelm));
	}
	return true;
}

#endif
