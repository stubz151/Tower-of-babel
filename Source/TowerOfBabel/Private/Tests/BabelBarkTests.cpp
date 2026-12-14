#include "Misc/AutomationTest.h"
#include "Data/BabelCatalog.h"
#include "Game/BabelBarks.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelBarkTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBarkCoverageTest, "Babel.Barks.Coverage", BabelBarkTestFlags)
bool FBabelBarkCoverageTest::RunTest(const FString& Parameters)
{
	// Every champion has something to say at every moment, and never too much at once.
	for (const FBabelChampionDef& C : BabelCatalog::Champions())
	{
		for (int32 i = 0; i < static_cast<int32>(EBabelBark::Count); ++i)
		{
			const TArray<FString>& Lines = BabelBarks::Lines(C.Id, static_cast<EBabelBark>(i));
			TestTrue(*FString::Printf(TEXT("%s has lines for moment %d"), *C.Id.ToString(), i), Lines.Num() >= 3);
			for (const FString& L : Lines)
			{
				TestTrue(*FString::Printf(TEXT("%s line fits on screen"), *C.Id.ToString()), L.Len() > 0 && L.Len() <= 64);
			}
		}
	}
	TestEqual(TEXT("an unknown champion says nothing"), BabelBarks::Lines(TEXT("Nobody"), EBabelBark::Kill).Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBarkPickTest, "Babel.Barks.NoRepeats", BabelBarkTestFlags)
bool FBabelBarkPickTest::RunTest(const FString& Parameters)
{
	FRandomStream Rng(7);
	int32 Last = INDEX_NONE;
	FString Prev;
	for (int32 i = 0; i < 40; ++i)
	{
		const FString Line = BabelBarks::Pick(TEXT("Brawn"), EBabelBark::Kill, Rng, Last);
		TestFalse(TEXT("never the same line twice in a row"), Line == Prev);
		Prev = Line;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelBarkGateTest, "Babel.Barks.Gate", BabelBarkTestFlags)
bool FBabelBarkGateTest::RunTest(const FString& Parameters)
{
	FBabelBarkGate Gate;
	TestTrue(TEXT("first kill can speak"), Gate.CanSpeak(EBabelBark::Kill, 100.f));
	Gate.NoteSpoken(EBabelBark::Kill, 100.f);
	TestFalse(TEXT("nothing small right after"), Gate.CanSpeak(EBabelBark::BigCrit, 101.f));
	TestTrue(TEXT("a rival always speaks"), Gate.CanSpeak(EBabelBark::RivalMeet, 101.f));
	TestFalse(TEXT("kill cooldown holds past the gap"), Gate.CanSpeak(EBabelBark::Kill, 110.f));
	TestTrue(TEXT("another moment after the gap"), Gate.CanSpeak(EBabelBark::BigCrit, 106.f));
	TestTrue(TEXT("kill again after its cooldown"), Gate.CanSpeak(EBabelBark::Kill, 121.f));
	TestTrue(TEXT("death always speaks"), FBabelBarkGate::IsImportant(EBabelBark::Death));
	TestTrue(TEXT("kills rarely speak"), FBabelBarkGate::ChanceFor(EBabelBark::Kill) < 0.5f);
	return true;
}

#endif
