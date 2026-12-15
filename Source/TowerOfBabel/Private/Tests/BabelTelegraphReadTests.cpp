#include "Misc/AutomationTest.h"
#include "Combat/BabelTelegraphActor.h"
#include "Combat/BabelTelegraphRead.h"
#include "Data/BabelEnemyCatalog.h"
#include "AI/BabelEnemyIntent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelReadTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelReadColoursTest, "Babel.Telegraphs.Read.Colours", BabelReadTestFlags)
bool FBabelReadColoursTest::RunTest(const FString& Parameters)
{
	using S = EBabelTelegraphStyle;
	const FLinearColor Red = BabelTelegraphRead::StyleColor(S::Danger);
	const FLinearColor Amber = BabelTelegraphRead::StyleColor(S::Unblockable);
	TestTrue(TEXT("red and amber are far apart (30+ degrees of hue)"), BabelTelegraphRead::HueGap(Red, Amber) >= 30.f);
	TestTrue(TEXT("ally blue is nothing like danger"), BabelTelegraphRead::HueGap(Red, BabelTelegraphRead::StyleColor(S::Ally)) >= 120.f);
	TestTrue(TEXT("harmful"), BabelTelegraphRead::IsHarmful(S::Danger) && BabelTelegraphRead::IsHarmful(S::Unblockable));
	TestFalse(TEXT("markers aren't"), BabelTelegraphRead::IsHarmful(S::Spawn) || BabelTelegraphRead::IsHarmful(S::Aim));

	TestTrue(TEXT("dim while aiming"), BabelTelegraphRead::OutlineBrightness(S::Danger, false, 0.f) < 0.5f);
	TestEqual(TEXT("bright once locked"), BabelTelegraphRead::OutlineBrightness(S::Danger, true, 0.f), 1.f, 0.001f);
	float Lo = 1.f, Hi = 0.f;
	for (int32 i = 0; i < 100; ++i)
	{
		const float B = BabelTelegraphRead::OutlineBrightness(S::Unblockable, true, i * 0.01f);
		Lo = FMath::Min(Lo, B);
		Hi = FMath::Max(Hi, B);
	}
	TestTrue(TEXT("amber pulses (readable without colour)"), Hi - Lo > 0.3f);

	const FLinearColor Early = BabelTelegraphRead::FillColor(Red, 0.5f);
	const FLinearColor Late = BabelTelegraphRead::FillColor(Red, 1.f);
	TestTrue(TEXT("plain until the last moment"), Early.Equals(Red));
	TestTrue(TEXT("whitens at the end"), Late.G > Red.G + 0.3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelReadCommitTest, "Babel.Telegraphs.Read.CommitWindow", BabelReadTestFlags)
bool FBabelReadCommitTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("long wind-ups keep their tracking"), BabelTelegraphRead::EffectiveTrackFraction(0.5f, 1.2f), 0.5f, 0.001f);
	const float Quick = BabelTelegraphRead::EffectiveTrackFraction(0.6f, 0.5f);
	TestTrue(TEXT("quick ones lock early enough"), (1.f - Quick) * 0.5f >= BabelTelegraphRead::MinCommitWindow - 0.001f);

	// Every enemy attack, even as the quicker second part of a string, gives at least the commit window after the lock.
	TArray<const TArray<FBabelEnemyDef>*> Rosters = { &BabelEnemyCatalog::Enemies(), &BabelEnemyCatalog::Bosses(), &BabelEnemyCatalog::MiniBosses() };
	for (const TArray<FBabelEnemyDef>* Roster : Rosters)
	{
		for (const FBabelEnemyDef& E : *Roster)
		{
			for (const FBabelEnemyAttackDef& A : E.Attacks)
			{
				const float Shortest = FMath::Max(0.45f, A.Telegraph * BabelEnemyIntent::FollowUpTelegraphScale);
				const float Track = BabelTelegraphRead::EffectiveTrackFraction(A.TrackFraction, Shortest);
				TestTrue(*FString::Printf(TEXT("%s/%s: time to react after the lock"), *E.Id.ToString(), *A.Name.ToString()),
					(1.f - Track) * Shortest >= BabelTelegraphRead::MinCommitWindow - 0.001f);
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelReadEdgeTest, "Babel.Telegraphs.Read.EdgeArrows", BabelReadTestFlags)
bool FBabelReadEdgeTest::RunTest(const FString& Parameters)
{
	const FVector2D Size(1920.f, 1080.f);
	FVector2D Pos;
	float Angle = 0.f;
	TestFalse(TEXT("on screen: no arrow"), BabelTelegraphRead::EdgeArrow(FVector2D(900.f, 500.f), Size, 40.f, Pos, Angle));
	TestTrue(TEXT("off the right edge"), BabelTelegraphRead::EdgeArrow(FVector2D(2600.f, 540.f), Size, 40.f, Pos, Angle));
	TestEqual(TEXT("pinned inside the right edge"), Pos.X, 1880.f, 0.5f);
	TestEqual(TEXT("pointing right"), Angle, 0.f, 0.5f);
	TestTrue(TEXT("off the top"), BabelTelegraphRead::EdgeArrow(FVector2D(960.f, -400.f), Size, 40.f, Pos, Angle));
	TestEqual(TEXT("pinned below the top"), Pos.Y, 40.f, 0.5f);
	return true;
}

#endif
