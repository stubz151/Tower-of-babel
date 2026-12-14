#include "Misc/AutomationTest.h"
#include "Game/BabelGameMode.h"
#include "Game/BabelSaveGame.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelMetaTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFloorRulesTest, "Babel.Meta.FloorRules", BabelMetaTestFlags)
bool FBabelFloorRulesTest::RunTest(const FString& Parameters)
{
	const ABabelGameMode* GM = GetDefault<ABabelGameMode>();
	const TArray<FBabelFloorDef>& Floors = GM->GetFloors();
	TestEqual(TEXT("eight floors"), Floors.Num(), 8);

	TSet<uint8> Seen;
	for (const FBabelFloorDef& F : Floors)
	{
		TestTrue(*FString::Printf(TEXT("%s has a real rule"), *F.Name.ToString()), F.RuleId != EBabelFloorRule::None);
		TestFalse(*FString::Printf(TEXT("%s has rule text"), *F.Name.ToString()), F.Rule.IsEmpty());
		Seen.Add(static_cast<uint8>(F.RuleId));
	}
	TestEqual(TEXT("every floor's rule is different"), Seen.Num(), Floors.Num());
	TestTrue(TEXT("the Summit speaks decrees"), Floors.Num() > 0 && Floors.Last().RuleId == EBabelFloorRule::Decrees);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDecreeNamesTest, "Babel.Meta.DecreeNames", BabelMetaTestFlags)
bool FBabelDecreeNamesTest::RunTest(const FString& Parameters)
{
	const EBabelDecree All[] = { EBabelDecree::Silence, EBabelDecree::Fervor, EBabelDecree::Stillness, EBabelDecree::Clarity };
	TSet<FString> Names;
	for (EBabelDecree D : All)
	{
		const FString Name = ABabelGameMode::DecreeName(D);
		TestFalse(TEXT("decree has a name"), Name.IsEmpty());
		Names.Add(Name);
	}
	TestEqual(TEXT("decree names are distinct"), Names.Num(), 4);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSaveRecordTest, "Babel.Meta.SaveRecords", BabelMetaTestFlags)
bool FBabelSaveRecordTest::RunTest(const FString& Parameters)
{
	UBabelSaveGame* Save = NewObject<UBabelSaveGame>();
	const FName Brawn(TEXT("Brawn"));
	const FName Fizz(TEXT("Fizz"));

	// Fall on floor 3 to a rival: they take the hall.
	Save->RecordRun(Brawn, 3, false, Fizz);
	const FBabelChampionRecord* R = Save->FindRecord(Brawn);
	TestTrue(TEXT("record exists"), R != nullptr);
	if (!R)
	{
		return false;
	}
	TestEqual(TEXT("one run"), R->Runs, 1);
	TestEqual(TEXT("no wins"), R->Wins, 0);
	TestEqual(TEXT("best floor 3"), R->BestFloor, 3);
	TestTrue(TEXT("the rival conquers"), Save->GetConqueror() == Fizz);

	// Fall on floor 2 to the waves: best floor stays, conqueror stays.
	Save->RecordRun(Brawn, 2, false, NAME_None);
	R = Save->FindRecord(Brawn);
	TestEqual(TEXT("two runs"), R->Runs, 2);
	TestEqual(TEXT("best floor kept"), R->BestFloor, 3);
	TestTrue(TEXT("waves don't take the hall"), Save->GetConqueror() == Fizz);

	// Win: the hall is yours again.
	Save->RecordRun(Brawn, 8, true, NAME_None);
	R = Save->FindRecord(Brawn);
	TestEqual(TEXT("one win"), R->Wins, 1);
	TestEqual(TEXT("best floor 8"), R->BestFloor, 8);
	TestTrue(TEXT("conqueror cleared"), Save->GetConqueror().IsNone());
	TestEqual(TEXT("total runs"), Save->GetTotalRuns(), 3);
	TestEqual(TEXT("total wins"), Save->GetTotalWins(), 1);

	// You can't conquer yourself.
	Save->RecordRun(Brawn, 1, false, Brawn);
	TestTrue(TEXT("no self conquest"), Save->GetConqueror().IsNone());
	return true;
}

#endif
