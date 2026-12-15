#include "Misc/AutomationTest.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelEnemyCatalog.h"
#include "Data/BabelEnemyTraits.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelMiniBossTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelGuardianTest, "Babel.Enemies.Guardians", BabelMiniBossTestFlags)
bool FBabelGuardianTest::RunTest(const FString& Parameters)
{
	const TArray<FBabelEnemyDef>& Guardians = BabelEnemyCatalog::MiniBosses();
	TestEqual(TEXT("four guardians"), Guardians.Num(), 4);
	for (const FBabelEnemyDef& G : Guardians)
	{
		const FString Id = G.Id.ToString();
		TestTrue(*(Id + TEXT(": found by id")), BabelEnemyCatalog::FindEnemy(G.Id) == &G);
		TestTrue(*(Id + TEXT(": boss bar and elite")), G.bBoss && G.bElite);
		TestTrue(*(Id + TEXT(": a second phase")), G.PhaseThresholds.Num() == 1 && G.PhaseLines.Num() >= 1);
		TestTrue(*(Id + TEXT(": calls real help")), BabelEnemyCatalog::FindEnemy(G.PhaseSummonId) != nullptr);
		TestTrue(*(Id + TEXT(": a few heavy moves")), G.Attacks.Num() >= 3 && G.Attacks.Num() <= 5);
		TestTrue(*(Id + TEXT(": its own trait")), BabelEnemyTraits::TraitOf(G.Id) != EBabelEnemyTrait::None);

		const TArray<FName> Trophies = BabelCatalog::TrophiesFor(G.Id);
		TestEqual(*(Id + TEXT(": three trophies")), Trophies.Num(), 3);
		for (const FName& T : Trophies)
		{
			const FBabelAugmentDef* Def = BabelCatalog::FindAugment(T);
			TestTrue(*(Id + TEXT(": trophy exists")), Def != nullptr);
			if (Def)
			{
				TestTrue(*(Id + TEXT(": trophy knows its guardian")), Def->IsTrophy() && Def->TrophyFrom == G.Id);
			}
		}
	}

	// Floors 2, 4 and 6 (indices 1, 3, 5) have a guardian; the rest don't.
	for (int32 Floor = 0; Floor < 8; ++Floor)
	{
		const bool bExpected = Floor == 1 || Floor == 3 || Floor == 5;
		const FName Id = BabelEnemyCatalog::MiniBossForFloor(Floor, 8, EBabelForce::Angelic);
		TestTrue(*FString::Printf(TEXT("floor %d guardian"), Floor), !Id.IsNone() == bExpected);
	}
	TestTrue(TEXT("forces pick their guardian"), BabelEnemyCatalog::MiniBossForFloor(1, 8, EBabelForce::Demonic) != BabelEnemyCatalog::MiniBossForFloor(1, 8, EBabelForce::Spirit));
	return true;
}

#endif
