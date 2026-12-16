#include "Misc/AutomationTest.h"
#include "Game/BabelMoments.h"
#include "UI/BabelPopupStyle.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelMomentTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMomentCurvesTest, "Babel.Polish.Moments.Curves", BabelMomentTestFlags)
bool FBabelMomentCurvesTest::RunTest(const FString& Parameters)
{
	using EM = EBabelMoment;
	const EM All[] = { EM::FloorIntro, EM::WaveClear, EM::RivalEntrance, EM::FinishingBlow, EM::Fallen, EM::Victory };
	for (const EM K : All)
	{
		const float D = BabelMoments::Duration(K);
		TestTrue(*FString::Printf(TEXT("moment %d is short"), int32(K)), D > 0.5f && D <= 3.5f);
		for (float T = 0.f; T < D; T += 0.05f)
		{
			const float Bars = BabelMoments::Letterbox(K, T);
			const float Dil = BabelMoments::Dilation(K, T);
			const float Arm = BabelMoments::ArmScale(K, T);
			TestTrue(TEXT("letterbox in range"), Bars >= 0.f && Bars <= 1.f);
			TestTrue(TEXT("never freezes time"), Dil >= 0.09f && Dil <= 1.f);
			TestTrue(TEXT("arm stays sane"), Arm >= 0.6f && Arm <= 1.8f);
			TestTrue(TEXT("title alpha in range"), BabelMoments::TitleAlpha(K, T) >= 0.f && BabelMoments::TitleAlpha(K, T) <= 1.f);
			TestTrue(TEXT("saturation in range"), BabelMoments::Saturation(K, T) >= 0.1f && BabelMoments::Saturation(K, T) <= 1.2f);
		}
		// Every moment hands time back.
		TestTrue(*FString::Printf(TEXT("moment %d ends at full speed"), int32(K)), FMath::IsNearlyEqual(BabelMoments::Dilation(K, D), 1.f));
		TestFalse(*FString::Printf(TEXT("moment %d frees input at the end"), int32(K)), BabelMoments::LocksInput(K, D - 0.01f));
	}
	// The intro starts high and settles exactly on the fight view.
	TestTrue(TEXT("intro starts pulled out"), BabelMoments::ArmScale(EM::FloorIntro, 0.f) > 1.5f);
	TestTrue(TEXT("intro lands on the normal view"), FMath::IsNearlyEqual(BabelMoments::ArmScale(EM::FloorIntro, BabelMoments::Duration(EM::FloorIntro) - 0.01f), 1.f, 0.01f));
	// The finishing blow is the deepest slow motion in the game, and leans in.
	TestTrue(TEXT("finishing blow is slow"), BabelMoments::Dilation(EM::FinishingBlow, 0.3f) < BabelMoments::Dilation(EM::WaveClear, 0.2f));
	TestTrue(TEXT("finishing blow leans in"), BabelMoments::ArmScale(EM::FinishingBlow, 0.5f) < 0.85f);
	// Death drains the colour; victory warms it.
	TestTrue(TEXT("death drains colour"), BabelMoments::Saturation(EM::Fallen, 2.f) < 0.3f);
	TestTrue(TEXT("victory flushes gold"), BabelMoments::GoldFlush(EM::Victory, 1.5f) > 0.5f);
	TestTrue(TEXT("no gold elsewhere"), BabelMoments::GoldFlush(EM::FinishingBlow, 0.5f) == 0.f);
	// Intros hold input only for their opening beat.
	TestTrue(TEXT("intro holds input at first"), BabelMoments::LocksInput(EM::FloorIntro, 0.2f));
	TestFalse(TEXT("wave clear never holds input"), BabelMoments::LocksInput(EM::WaveClear, 0.2f));
	// The stamp pops and settles at 1.
	TestTrue(TEXT("stamp pops"), BabelMoments::StampScale(0.f) > 1.5f);
	TestTrue(TEXT("stamp settles"), FMath::IsNearlyEqual(BabelMoments::StampScale(1.f), 1.f, 0.01f));
	// A finished or empty moment is inactive.
	FBabelMomentState S;
	TestFalse(TEXT("empty moment inactive"), S.IsActive(10.f));
	S.Kind = EM::WaveClear;
	S.StartReal = 10.f;
	TestTrue(TEXT("active inside"), S.IsActive(10.5f));
	TestFalse(TEXT("inactive after"), S.IsActive(20.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPopupStyleTest, "Babel.Polish.Popups", BabelMomentTestFlags)
bool FBabelPopupStyleTest::RunTest(const FString& Parameters)
{
	using EP = EBabelPopupStyle;
	// Bigger hits are bigger numbers; crits bigger again; everything pops in and settles.
	TestTrue(TEXT("big hit is bigger"), BabelPopups::Scale(EP::Damage, 40.f, 1.f) > BabelPopups::Scale(EP::Damage, 5.f, 1.f));
	TestTrue(TEXT("crit is bigger"), BabelPopups::Scale(EP::Crit, 20.f, 1.f) > BabelPopups::Scale(EP::Damage, 20.f, 1.f));
	TestTrue(TEXT("pops in"), BabelPopups::Scale(EP::Damage, 20.f, 0.f) > 1.5f * BabelPopups::Scale(EP::Damage, 20.f, 1.f) * 0.9f);
	TestTrue(TEXT("scale capped"), BabelPopups::Scale(EP::Crit, 9999.f, 1.f) < 2.2f);
	// Dealt numbers rise, taken numbers fall.
	TestTrue(TEXT("dealt rises"), BabelPopups::Offset(EP::Damage, 3, 0.5f).Y < -30.f);
	TestTrue(TEXT("taken falls"), BabelPopups::Offset(EP::Taken, 3, 0.5f).Y > 0.f);
	// A flurry fans out both ways.
	bool bLeft = false, bRight = false;
	for (int32 Seed = 0; Seed < 32; ++Seed)
	{
		const float X = BabelPopups::Offset(EP::Damage, Seed, 0.6f).X;
		bLeft |= X < -10.f;
		bRight |= X > 10.f;
	}
	TestTrue(TEXT("fans out both ways"), bLeft && bRight);
	// Fades out by the end, full at the start; crits shiver only briefly.
	for (const EP S : { EP::Text, EP::Damage, EP::Crit, EP::Kill, EP::Taken })
	{
		TestTrue(TEXT("full at start"), FMath::IsNearlyEqual(BabelPopups::Alpha(S, 0.f), 1.f));
		TestTrue(TEXT("gone at end"), BabelPopups::Alpha(S, BabelPopups::Lifetime(S)) <= 0.01f);
	}
	TestTrue(TEXT("crit shivers"), !BabelPopups::Shiver(EP::Crit, 1, 0.05f).IsNearlyZero() || !BabelPopups::Shiver(EP::Crit, 2, 0.07f).IsNearlyZero());
	TestTrue(TEXT("shiver stops"), BabelPopups::Shiver(EP::Crit, 1, 0.5f).IsNearlyZero());
	TestTrue(TEXT("no shiver on plain hits"), BabelPopups::Shiver(EP::Damage, 1, 0.05f).IsNearlyZero());
	// Multikills.
	TestTrue(TEXT("single kill has no callout"), BabelPopups::MultikillName(1).IsEmpty());
	TestTrue(TEXT("double"), BabelPopups::MultikillName(2) == TEXT("DOUBLE"));
	TestTrue(TEXT("big chains have a name"), !BabelPopups::MultikillName(9).IsEmpty());
	TestTrue(TEXT("single kill pays nothing extra"), BabelPopups::MultikillGold(1) == 0);
	for (int32 C = 2; C < 8; ++C)
	{
		TestTrue(TEXT("each step pays more"), BabelPopups::MultikillGold(C) > BabelPopups::MultikillGold(C - 1));
	}
	return true;
}

#endif
