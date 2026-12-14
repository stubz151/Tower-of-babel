#include "Misc/AutomationTest.h"
#include "Game/BabelPaths.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelPathTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPathCatalogTest, "Babel.Paths.Catalog", BabelPathTestFlags)
bool FBabelPathCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	for (const FBabelPathDef& D : BabelPaths::All())
	{
		TestFalse(TEXT("has an id"), D.Id.IsNone());
		TestFalse(TEXT("has a name"), D.Name.IsEmpty());
		TestFalse(TEXT("has a description"), D.Description.IsEmpty());
		TestTrue(TEXT("has weight"), D.Weight > 0);
		TestTrue(TEXT("find works"), BabelPaths::Find(D.Id) == &D);
		Ids.Add(D.Id);
	}
	TestEqual(TEXT("ids are unique"), Ids.Num(), BabelPaths::All().Num());
	TestTrue(TEXT("at least 3 stairs open on floor 2"), BabelPaths::All().Num() >= 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPathRollTest, "Babel.Paths.Roll", BabelPathTestFlags)
bool FBabelPathRollTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(1234);
	for (int32 Floor = 1; Floor < 8; ++Floor)
	{
		const bool bSummit = Floor == 7;
		for (int32 Trial = 0; Trial < 50; ++Trial)
		{
			TArray<FName> Out;
			BabelPaths::Roll(Floor, bSummit, 3, Rng, Out);
			TestEqual(TEXT("three stairs"), Out.Num(), 3);
			TSet<FName> Unique(Out);
			TestEqual(TEXT("no repeats"), Unique.Num(), Out.Num());
			for (const FName& Id : Out)
			{
				const FBabelPathDef* D = BabelPaths::Find(Id);
				TestTrue(TEXT("known stair"), D != nullptr);
				if (D)
				{
					TestTrue(TEXT("respects min floor"), Floor >= D->MinFloor);
					TestFalse(TEXT("no wave stairs before the Summit"), bSummit && D->bNeedsWaves);
				}
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAltarTest, "Babel.Paths.Altar", BabelPathTestFlags)
bool FBabelAltarTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("1 is cursed"), BabelPaths::AltarOutcome(1) == EBabelAltarOutcome::Cursed);
	TestTrue(TEXT("5 is cursed"), BabelPaths::AltarOutcome(5) == EBabelAltarOutcome::Cursed);
	TestTrue(TEXT("6 is coin"), BabelPaths::AltarOutcome(6) == EBabelAltarOutcome::Coin);
	TestTrue(TEXT("14 is coin"), BabelPaths::AltarOutcome(14) == EBabelAltarOutcome::Coin);
	TestTrue(TEXT("15 is blessed"), BabelPaths::AltarOutcome(15) == EBabelAltarOutcome::Blessing);
	TestTrue(TEXT("20 is the jackpot"), BabelPaths::AltarOutcome(20) == EBabelAltarOutcome::Jackpot);

	TestEqual(TEXT("no luck, no help"), BabelPaths::AltarRoll(10, 0), 10);
	TestEqual(TEXT("+4 luck adds 2"), BabelPaths::AltarRoll(10, 4), 12);
	TestEqual(TEXT("bad luck never hurts"), BabelPaths::AltarRoll(10, -2), 10);
	TestEqual(TEXT("capped at 20"), BabelPaths::AltarRoll(19, 6), 20);

	TestTrue(TEXT("purse grows with the floor"), BabelPaths::CountingHouseGold(5) > BabelPaths::CountingHouseGold(1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPathModsTest, "Babel.Paths.Mods", BabelPathTestFlags)
bool FBabelPathModsTest::RunTest(const FString& Parameters)
{
	const FBabelFloorMods G = BabelPaths::ModsFor(EBabelPath::Gauntlet);
	TestEqual(TEXT("gauntlet adds a wave"), G.ExtraWaves, 1);
	TestTrue(TEXT("gauntlet pays more"), G.GoldScale > 1.f);
	TestTrue(TEXT("gauntlet gives a second augment"), G.bBonusAugment);

	TestEqual(TEXT("quiet removes a wave"), BabelPaths::ModsFor(EBabelPath::Quiet).ExtraWaves, -1);
	TestEqual(TEXT("pact strengthens the rival"), BabelPaths::ModsFor(EBabelPath::Pact).RivalLevels, 1);

	const FBabelFloorMods Now = BabelPaths::ModsFor(EBabelPath::CountingHouse);
	TestEqual(TEXT("immediate stairs leave the floor alone"), Now.ExtraWaves, 0);
	TestEqual(TEXT("full health"), Now.StartHealth, 1.f);
	return true;
}

#endif
