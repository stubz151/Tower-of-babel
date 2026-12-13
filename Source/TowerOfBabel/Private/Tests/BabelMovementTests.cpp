#include "Misc/AutomationTest.h"
#include "Movement/BabelMovementComponent.h"
#include "Animation/BabelAnimInstance.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelMoveTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAccelCurveTest, "Babel.Movement.AccelerationEasesIntoTopSpeed", BabelMoveTestFlags)
bool FBabelAccelCurveTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("full start acceleration from a stand"), BabelMovement::AccelerationAt(0.f, 2600.f, 1000.f), 2600.f);
	TestEqual(TEXT("top acceleration at top speed"), BabelMovement::AccelerationAt(1.f, 2600.f, 1000.f), 1000.f);
	const float Half = BabelMovement::AccelerationAt(0.5f, 2600.f, 1000.f);
	TestTrue(TEXT("halfway is still punchy (above the midpoint)"), Half > 1800.f);
	TestTrue(TEXT("never below top acceleration"), BabelMovement::AccelerationAt(2.f, 2600.f, 1000.f) >= 1000.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTurnRateTest, "Babel.Movement.TurnRateFallsWithSpeed", BabelMoveTestFlags)
bool FBabelTurnRateTest::RunTest(const FString& Parameters)
{
	const float Slow = BabelMovement::TurnRateAt(0.f, 900.f, 420.f);
	const float Mid = BabelMovement::TurnRateAt(0.5f, 900.f, 420.f);
	const float Fast = BabelMovement::TurnRateAt(1.f, 900.f, 420.f);
	TestEqual(TEXT("standing turn"), Slow, 900.f);
	TestEqual(TEXT("running turn"), Fast, 420.f);
	TestTrue(TEXT("monotonic"), Slow > Mid && Mid > Fast);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPivotTest, "Babel.Movement.PivotOnlyOnHardReversalAtSpeed", BabelMoveTestFlags)
bool FBabelPivotTest::RunTest(const FString& Parameters)
{
	const FVector Running(400.f, 0.f, 0.f);
	TestTrue(TEXT("full reversal at speed pivots"), BabelMovement::IsPivot(Running, FVector(-1.f, 0.f, 0.f), 420.f, 130.f, 0.6f));
	TestFalse(TEXT("a 90 degree turn is not a pivot"), BabelMovement::IsPivot(Running, FVector(0.f, 1.f, 0.f), 420.f, 130.f, 0.6f));
	TestFalse(TEXT("a reversal while slow is not a pivot"), BabelMovement::IsPivot(FVector(100.f, 0.f, 0.f), FVector(-1.f, 0.f, 0.f), 420.f, 130.f, 0.6f));
	TestFalse(TEXT("no input, no pivot"), BabelMovement::IsPivot(Running, FVector::ZeroVector, 420.f, 130.f, 0.6f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelStrafeTest, "Babel.Movement.StrafeSlowerSidewaysAndBack", BabelMoveTestFlags)
bool FBabelStrafeTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("forward full speed"), BabelMovement::StrafeSpeedScale(0.f, 0.88f, 0.72f), 1.f);
	TestEqual(TEXT("sideways"), BabelMovement::StrafeSpeedScale(90.f, 0.88f, 0.72f), 0.88f);
	TestEqual(TEXT("sideways left"), BabelMovement::StrafeSpeedScale(-90.f, 0.88f, 0.72f), 0.88f);
	TestEqual(TEXT("backing away"), BabelMovement::StrafeSpeedScale(180.f, 0.88f, 0.72f), 0.72f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelStopDistanceTest, "Babel.Movement.StopDistance", BabelMoveTestFlags)
bool FBabelStopDistanceTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("v^2 / 2a"), BabelMovement::StopDistance(400.f, 1600.f), 50.f);
	TestEqual(TEXT("standing still"), BabelMovement::StopDistance(0.f, 1600.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDodgeKindTest, "Babel.Movement.DirectionalDodges", BabelMoveTestFlags)
bool FBabelDodgeKindTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("ahead is a roll"), BabelMovement::ClassifyDodge(10.f) == EBabelDodgeKind::Roll);
	TestTrue(TEXT("right is a sidestep right"), BabelMovement::ClassifyDodge(90.f) == EBabelDodgeKind::SidestepRight);
	TestTrue(TEXT("left is a sidestep left"), BabelMovement::ClassifyDodge(-80.f) == EBabelDodgeKind::SidestepLeft);
	TestTrue(TEXT("behind is a backstep"), BabelMovement::ClassifyDodge(175.f) == EBabelDodgeKind::Backstep);
	TestTrue(TEXT("behind (negative) is a backstep"), BabelMovement::ClassifyDodge(-170.f) == EBabelDodgeKind::Backstep);

	const FBabelDodgeShape Roll = BabelMovement::DodgeShape(EBabelDodgeKind::Roll);
	const FBabelDodgeShape Side = BabelMovement::DodgeShape(EBabelDodgeKind::SidestepLeft);
	const FBabelDodgeShape Back = BabelMovement::DodgeShape(EBabelDodgeKind::Backstep);
	TestTrue(TEXT("roll goes furthest"), Roll.DistanceScale > Side.DistanceScale && Side.DistanceScale > Back.DistanceScale);
	TestTrue(TEXT("roll has the most i-frames"), Roll.InvulnerableScale > Side.InvulnerableScale && Side.InvulnerableScale > Back.InvulnerableScale);
	TestTrue(TEXT("backstep recovers fastest"), Back.RecoveryScale < Side.RecoveryScale && Side.RecoveryScale < Roll.RecoveryScale);
	TestTrue(TEXT("backstep is cheapest"), Back.StaminaScale < Roll.StaminaScale);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFootIKTest, "Babel.Animation.FootIKPelvisAndFeet", BabelMoveTestFlags)
bool FBabelFootIKTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("flat ground: no drop"), BabelLocomotion::PelvisOffsetFor(0.f, 0.f, 35.f), 0.f);
	TestEqual(TEXT("one foot on a step: no drop (the other foot bends)"), BabelLocomotion::PelvisOffsetFor(15.f, 0.f, 35.f), 0.f);
	TestEqual(TEXT("one foot over a dip: drop to it"), BabelLocomotion::PelvisOffsetFor(-12.f, 0.f, 35.f), -12.f);
	TestEqual(TEXT("drop is capped"), BabelLocomotion::PelvisOffsetFor(-80.f, 0.f, 35.f), -35.f);

	const FRotator Flat = BabelLocomotion::FootRotationFromNormal(FVector::UpVector, FRotator::ZeroRotator, 30.f);
	TestTrue(TEXT("flat ground: flat foot"), Flat.IsNearlyZero(0.01f));
	// Ground rising ahead: the normal leans back toward -X.
	const FRotator Uphill = BabelLocomotion::FootRotationFromNormal(FVector(-0.26f, 0.f, 0.97f), FRotator::ZeroRotator, 30.f);
	TestTrue(TEXT("uphill tilts the toes up"), Uphill.Pitch > 5.f);
	const FRotator Steep = BabelLocomotion::FootRotationFromNormal(FVector(-0.9f, 0.f, 0.3f), FRotator::ZeroRotator, 30.f);
	TestTrue(TEXT("tilt is capped"), Steep.Pitch <= 30.f + KINDA_SMALL_NUMBER);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelTurnInPlaceTest, "Babel.Animation.TurnInPlace", BabelMoveTestFlags)
bool FBabelTurnInPlaceTest::RunTest(const FString& Parameters)
{
	bool bTurning = false;
	// Capsule turns 40 degrees while standing: feet stay planted, the offset absorbs it.
	float Offset = BabelLocomotion::StepRootYawOffset(0.f, 40.f, true, 70.f, 360.f, 1.f / 60.f, bTurning);
	TestEqual(TEXT("small turn absorbed"), Offset, -40.f);
	TestFalse(TEXT("not stepping yet"), bTurning);

	// Another 40: past the threshold, the feet start stepping round.
	Offset = BabelLocomotion::StepRootYawOffset(Offset, 40.f, true, 70.f, 360.f, 1.f / 60.f, bTurning);
	TestTrue(TEXT("stepping"), bTurning);
	TestTrue(TEXT("offset shrinking toward zero"), Offset > -80.f && Offset < 0.f);

	for (int32 i = 0; i < 120 && bTurning; ++i)
	{
		Offset = BabelLocomotion::StepRootYawOffset(Offset, 0.f, true, 70.f, 360.f, 1.f / 60.f, bTurning);
	}
	TestFalse(TEXT("turn finishes"), bTurning);
	TestEqual(TEXT("feet caught up"), Offset, 0.f);

	// Moving: no turn in place, offset bleeds away.
	Offset = BabelLocomotion::StepRootYawOffset(30.f, 10.f, false, 70.f, 360.f, 0.5f, bTurning);
	TestTrue(TEXT("moving bleeds the offset"), FMath::Abs(Offset) < 30.f);
	return true;
}

#endif
