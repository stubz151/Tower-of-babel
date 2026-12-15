#include "Misc/AutomationTest.h"
#include "Movement/BabelMoveFeel.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelMoveFeelTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDashCurveTest, "Babel.Movement.Feel.DashCurve", BabelMoveFeelTestFlags)
bool FBabelDashCurveTest::RunTest(const FString& Parameters)
{
	// Same distance as a flat dash: the curve's mean over 0..1 is 1.
	const int32 N = 1000;
	float Sum = 0.f;
	for (int32 i = 0; i < N; ++i)
	{
		Sum += BabelMoveFeel::DashProfile((i + 0.5f) / N);
	}
	TestTrue(TEXT("covers the same distance"), FMath::IsNearlyEqual(Sum / N, 1.f, 0.01f));
	TestTrue(TEXT("bursts out"), BabelMoveFeel::DashProfile(0.f) > 1.6f);
	TestTrue(TEXT("eases in"), BabelMoveFeel::DashProfile(1.f) < 0.7f);
	for (int32 i = 1; i <= 10; ++i)
	{
		TestTrue(TEXT("never speeds up again"), BabelMoveFeel::DashProfile(i / 10.f) <= BabelMoveFeel::DashProfile((i - 1) / 10.f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMoveFeelTest, "Babel.Movement.Feel.CarryBankCamera", BabelMoveFeelTestFlags)
bool FBabelMoveFeelTest::RunTest(const FString& Parameters)
{
	const float Walk = 420.f;
	TestTrue(TEXT("dash where you steer: run on at full speed"), BabelMoveFeel::DashExitSpeed(1.f, Walk, false) >= Walk);
	TestTrue(TEXT("dash against the stick: plant"), BabelMoveFeel::DashExitSpeed(-1.f, Walk, false) < Walk * 0.25f);
	TestTrue(TEXT("backsteps keep less"), BabelMoveFeel::DashExitSpeed(1.f, Walk, true) < BabelMoveFeel::DashExitSpeed(1.f, Walk, false));

	TestTrue(TEXT("bank right into a right turn"), BabelMoveFeel::BankDegrees(300.f, 1.f, 9.f) > 0.f);
	TestTrue(TEXT("bank left into a left turn"), BabelMoveFeel::BankDegrees(-300.f, 1.f, 9.f) < 0.f);
	TestTrue(TEXT("bank capped"), FMath::Abs(BabelMoveFeel::BankDegrees(5000.f, 1.3f, 9.f)) <= 9.f + KINDA_SMALL_NUMBER);
	TestTrue(TEXT("standing still doesn't bank"), BabelMoveFeel::BankDegrees(300.f, 0.f, 9.f) == 0.f);

	TestTrue(TEXT("plant from a sprint skids"), BabelMoveFeel::IsSkid(1.2f, true));
	TestFalse(TEXT("plant from a walk doesn't"), BabelMoveFeel::IsSkid(0.4f, true));

	const FVector Ahead = BabelMoveFeel::LookAhead(FVector(Walk * 2.f, 0.f, 0.f), Walk, 170.f);
	TestTrue(TEXT("look-ahead leads the run"), Ahead.X > 0.f && FMath::Abs(Ahead.Y) < 1.f);
	TestTrue(TEXT("look-ahead capped"), Ahead.Size() <= 170.f + 0.1f);
	TestTrue(TEXT("no look-ahead standing"), BabelMoveFeel::LookAhead(FVector::ZeroVector, Walk, 170.f).IsNearlyZero());

	TestEqual(TEXT("walking keeps the frame"), BabelMoveFeel::ArmScale(1.f), 1.f);
	TestTrue(TEXT("sprinting pulls out a touch"), BabelMoveFeel::ArmScale(1.45f) > 1.05f && BabelMoveFeel::ArmScale(3.f) <= 1.081f);
	TestTrue(TEXT("chained dashes punch harder"), BabelMoveFeel::DashPunch(2) > BabelMoveFeel::DashPunch(0));
	return true;
}

#endif
