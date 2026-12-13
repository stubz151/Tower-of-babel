#include "Misc/AutomationTest.h"
#include "Data/BabelEconomyCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelEconomyTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTalismanCatalogTest, "Babel.Economy.TalismanCatalogWellFormed", BabelEconomyTestFlags)
bool FBabelTalismanCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	int32 NumComponents = 0;
	int32 NumFinished = 0;
	for (const FBabelTalismanDef& T : BabelEconomyCatalog::Talismans())
	{
		TestFalse(FString::Printf(TEXT("%s: unique id"), *T.Id.ToString()), Ids.Contains(T.Id));
		Ids.Add(T.Id);
		TestFalse(FString::Printf(TEXT("%s: has a name"), *T.Id.ToString()), T.Name.IsEmpty());
		TestTrue(FString::Printf(TEXT("%s: has passives"), *T.Id.ToString()), T.Passives.Num() > 0);
		TestFalse(FString::Printf(TEXT("%s: passives describe"), *T.Id.ToString()), BabelEconomyCatalog::DescribePassives(T.Passives).IsEmpty());
		if (T.Tier == EBabelTalismanTier::Component)
		{
			++NumComponents;
			TestEqual(FString::Printf(TEXT("%s: components have no recipe"), *T.Id.ToString()), T.Components.Num(), 0);
			TestTrue(FString::Printf(TEXT("%s: builds into something"), *T.Id.ToString()), BabelEconomyCatalog::BuildsInto(T.Id).Num() > 0);
		}
		else
		{
			++NumFinished;
			TestEqual(FString::Printf(TEXT("%s: two components"), *T.Id.ToString()), T.Components.Num(), 2);
			for (const FName& C : T.Components)
			{
				const FBabelTalismanDef* CDef = BabelEconomyCatalog::FindTalisman(C);
				TestNotNull(FString::Printf(TEXT("%s: component %s exists"), *T.Id.ToString(), *C.ToString()), CDef);
				TestTrue(FString::Printf(TEXT("%s: %s is a component"), *T.Id.ToString(), *C.ToString()),
					CDef && CDef->Tier == EBabelTalismanTier::Component);
			}
			TestTrue(FString::Printf(TEXT("%s: finished costs more than its parts"), *T.Id.ToString()),
				BabelEconomy::TotalCost(T.Id) > T.Cost);
		}
	}
	TestTrue(TEXT("at least 10 components"), NumComponents >= 10);
	TestTrue(TEXT("at least 14 finished talismans"), NumFinished >= 14);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBuildPriceTest, "Babel.Economy.BuildPriceUsesCarriedComponents", BabelEconomyTestFlags)
bool FBabelBuildPriceTest::RunTest(const FString& Parameters)
{
	const FBabelTalismanDef* Finished = BabelEconomyCatalog::Talismans().FindByPredicate(
		[](const FBabelTalismanDef& T) { return T.Tier == EBabelTalismanTier::Finished; });
	if (!TestNotNull(TEXT("a finished talisman exists"), Finished))
	{
		return false;
	}
	const FName A = Finished->Components[0];
	const FName B = Finished->Components[1];
	const int32 Full = BabelEconomy::TotalCost(Finished->Id);

	TArray<FName> Empty;
	TestEqual(TEXT("nothing carried: full price"), BabelEconomy::BuildPrice(Finished->Id, Empty), Full);

	TArray<FName> HasA;
	HasA.Add(FName("Unrelated"));
	HasA.Add(A);
	TArray<int32> Used;
	const int32 WithA = BabelEconomy::BuildPrice(Finished->Id, HasA, &Used);
	TestEqual(TEXT("one part carried: its cost is knocked off"), WithA, Full - BabelEconomy::TotalCost(A));
	TestEqual(TEXT("one carried part consumed"), Used.Num(), 1);
	TestTrue(TEXT("the consumed index is the matching part"), Used.Num() == 1 && Used[0] == 1);

	TArray<FName> HasBoth;
	HasBoth.Add(A);
	HasBoth.Add(B);
	TestEqual(TEXT("both parts carried: only the recipe price"), BabelEconomy::BuildPrice(Finished->Id, HasBoth), Finished->Cost);

	// A recipe that needs the same component twice must not reuse one carried copy.
	TArray<FName> OneCopy;
	OneCopy.Add(A);
	TArray<int32> UsedOnce;
	BabelEconomy::BuildPrice(Finished->Id, OneCopy, &UsedOnce);
	TestTrue(TEXT("each carried copy is used at most once"), UsedOnce.Num() <= 1);

	TestEqual(TEXT("selling returns half"), BabelEconomy::SellPrice(Finished->Id), Full / 2);
	TestEqual(TEXT("unknown talisman costs nothing"), BabelEconomy::BuildPrice(FName("NoSuchThing"), Empty), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBountyTest, "Babel.Economy.BountiesAndInterest", BabelEconomyTestFlags)
bool FBabelBountyTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("interest 1 per 10"), BabelEconomy::Interest(37), 3);
	TestEqual(TEXT("interest caps at 8"), BabelEconomy::Interest(500), 8);
	TestEqual(TEXT("no interest when broke"), BabelEconomy::Interest(0), 0);

	const int32 Grunt = BabelEconomy::KillBounty(1, false, false, 0, 0.f, 0.f);
	const int32 Brute = BabelEconomy::KillBounty(3, false, false, 0, 0.f, 0.f);
	const int32 Elite = BabelEconomy::KillBounty(3, true, false, 0, 0.f, 0.f);
	const int32 Summon = BabelEconomy::KillBounty(3, false, true, 0, 0.f, 0.f);
	TestTrue(TEXT("bigger threats pay more"), Brute > Grunt);
	TestTrue(TEXT("elites pay a premium"), Elite > Brute);
	TestTrue(TEXT("summons pay almost nothing (no farming)"), Summon < Grunt);
	TestTrue(TEXT("every kill pays something"), Summon >= 1);

	const int32 Streak = BabelEconomy::KillBounty(1, false, false, 5, 2.f, 0.f);
	TestEqual(TEXT("streak bounty adds per kill"), Streak, Grunt + 10);
	const int32 Capped = BabelEconomy::KillBounty(1, false, false, 50, 2.f, 0.f);
	TestEqual(TEXT("streak bounty caps at 10 kills"), Capped, Grunt + 20);
	TestEqual(TEXT("gold find scales bounties"), BabelEconomy::KillBounty(1, false, false, 0, 0.f, 100.f), Grunt * 2);

	TestTrue(TEXT("waves pay more on higher floors"), BabelEconomy::WaveBounty(5, 0.f) > BabelEconomy::WaveBounty(0, 0.f));
	TestTrue(TEXT("a rival is worth more than a wave"), BabelEconomy::RivalBounty(0, 0.f) > BabelEconomy::WaveBounty(0, 0.f));
	TestTrue(TEXT("tomes get dearer"), BabelEconomy::TomePrice(2) > BabelEconomy::TomePrice(0));
	TestTrue(TEXT("restocks get dearer"), BabelEconomy::ShopRerollPrice(3) > BabelEconomy::ShopRerollPrice(0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelWrathTest, "Babel.Economy.Wrath", BabelEconomyTestFlags)
bool FBabelWrathTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("dealing 10 gives 6 wrath"), BabelEconomy::WrathFromDealing(10.f, 0.f), 6.f);
	TestEqual(TEXT("taking 10 gives 12 wrath (comebacks)"), BabelEconomy::WrathFromTaking(10.f, 0.f), 12.f);
	TestEqual(TEXT("wrath gain scales"), BabelEconomy::WrathFromDealing(10.f, 50.f), 9.f);
	TestEqual(TEXT("healing gives no wrath"), BabelEconomy::WrathFromTaking(-20.f, 0.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelUltimateCatalogTest, "Babel.Economy.UltimatesWellFormed", BabelEconomyTestFlags)
bool FBabelUltimateCatalogTest::RunTest(const FString& Parameters)
{
	TSet<FName> Ids;
	TSet<int32> Schools;
	for (const FBabelUltimateDef& U : BabelEconomyCatalog::Ultimates())
	{
		TestFalse(FString::Printf(TEXT("%s: unique id"), *U.Id.ToString()), Ids.Contains(U.Id));
		Ids.Add(U.Id);
		TestTrue(FString::Printf(TEXT("%s: has a move"), *U.Id.ToString()), U.Move.IsValid());
		TestFalse(FString::Printf(TEXT("%s: has a description"), *U.Id.ToString()), U.Move.Description.IsEmpty());
		Schools.Add(static_cast<int32>(U.School));
		TestTrue(FString::Printf(TEXT("%s: findable"), *U.Id.ToString()), BabelEconomyCatalog::FindUltimate(U.Id) != nullptr);
	}
	TestTrue(TEXT("at least 7 ultimates"), Ids.Num() >= 7);
	TestTrue(TEXT("every school has an ultimate"), Schools.Num() >= 4);
	return true;
}

#endif
