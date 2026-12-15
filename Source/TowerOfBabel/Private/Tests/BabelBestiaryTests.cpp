#include "Misc/AutomationTest.h"
#include "Data/BabelBestiary.h"
#include "Data/BabelEnemyCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelBestiaryTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBestiaryTest, "Babel.Manual.EveryMonsterHasAPage", BabelBestiaryTestFlags)
bool FBabelBestiaryTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Ids = BabelBestiary::AllIds();
	TestEqual(TEXT("every denizen, guardian and boss"), Ids.Num(),
		BabelEnemyCatalog::Enemies().Num() + BabelEnemyCatalog::MiniBosses().Num() + BabelEnemyCatalog::Bosses().Num());
	int32 Guardians = 0;
	for (const FName& Id : Ids)
	{
		FBabelBestiaryEntry E;
		const FString S = Id.ToString();
		TestTrue(*(S + TEXT(": page builds")), BabelBestiary::Make(Id, E));
		TestFalse(*(S + TEXT(": named")), E.Name.IsEmpty());
		TestTrue(*(S + TEXT(": has health")), E.Health > 0.f);
		TestTrue(*(S + TEXT(": at least one weakness")), E.Weaknesses.Num() > 0);
		TestTrue(*(S + TEXT(": at least one attack")), E.Attacks.Num() > 0);
		TestFalse(*(S + TEXT(": a spell tip")), E.SpellTip.IsEmpty());
		TestTrue(*(S + TEXT(": resists stay in 0..1")), E.PhysicalResist >= 0.f && E.PhysicalResist < 1.f && E.MysticalResist < 1.f && E.CrushingResist < 1.f);
		for (const FBabelBestiaryAttack& A : E.Attacks)
		{
			TestFalse(*(S + TEXT(": every attack says how to answer it")), A.Answer.IsEmpty() || A.Damage.IsEmpty());
		}
		Guardians += E.Tier == TEXT("Guardian") ? 1 : 0;
	}
	TestEqual(TEXT("guardians are marked"), Guardians, BabelEnemyCatalog::MiniBosses().Num());
	TestEqual(TEXT("resist curve"), BabelBestiary::Resist(100.f), 0.5f);
	TestTrue(TEXT("unblockable answers say so"), BabelBestiary::AnswerFor(EBabelEnemyMove::Strike, true).Contains(TEXT("blocked")));
	return true;
}

#endif
