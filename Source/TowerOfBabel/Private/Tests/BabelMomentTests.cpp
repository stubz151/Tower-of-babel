#include "Misc/AutomationTest.h"
#include "Game/BabelMoments.h"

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

#endif
