#include "Misc/AutomationTest.h"
#include "Combat/BabelEnemyPose.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelPoseTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	float Distance(const FBabelCastPose& A, const FBabelCastPose& B)
	{
		return FMath::Abs(A.Lean - B.Lean) + FMath::Abs(A.Twist - B.Twist) + FMath::Abs(A.Crouch - B.Crouch)
			+ FMath::Abs(A.ArmRaise - B.ArmRaise) + FMath::Abs(A.Reach - B.Reach) + FMath::Abs(A.Stretch - B.Stretch);
	}

	const EBabelEnemyMove AllMoves[] = {
		EBabelEnemyMove::Strike, EBabelEnemyMove::Charge, EBabelEnemyMove::Leap, EBabelEnemyMove::Barrage, EBabelEnemyMove::Nova,
		EBabelEnemyMove::Projectile, EBabelEnemyMove::Blink, EBabelEnemyMove::Cross, EBabelEnemyMove::Vortex, EBabelEnemyMove::Summon };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelEnemyPoseKeysTest, "Babel.Anim.EnemyAttackPoses", BabelPoseTestFlags)
bool FBabelEnemyPoseKeysTest::RunTest(const FString& Parameters)
{
	const FBabelCastPose Neutral;
	for (EBabelEnemyMove Move : AllMoves)
	{
		const FString Name = FString::FromInt(static_cast<int32>(Move));
		const FBabelCastPose W = BabelEnemyPose::Key(Move, EBabelEnemyPosePhase::Windup);
		const FBabelCastPose R = BabelEnemyPose::Key(Move, EBabelEnemyPosePhase::Release);
		const FBabelCastPose C = BabelEnemyPose::Key(Move, EBabelEnemyPosePhase::Recover);
		// Anticipation reads: the coil is a real pose, and the release is far from it.
		TestTrue(*(TEXT("move ") + Name + TEXT(": wind-up is readable")), Distance(W, Neutral) >= 0.8f);
		TestTrue(*(TEXT("move ") + Name + TEXT(": release snaps away from the coil")), Distance(W, R) >= 1.0f);
		// Recovery is open: still away from neutral, so the punish window has a look.
		TestTrue(*(TEXT("move ") + Name + TEXT(": recovery stays open")), Distance(C, Neutral) >= 0.2f);
		// Everything stays in the rig's range.
		for (const FBabelCastPose& P : { W, R, C })
		{
			TestTrue(*(TEXT("move ") + Name + TEXT(": in range")), FMath::Abs(P.Lean) <= 1.f && FMath::Abs(P.Twist) <= 1.f
				&& P.Crouch >= 0.f && P.Crouch <= 1.f && FMath::Abs(P.Stretch) <= 1.f);
		}
		// Curves start and end where they should.
		TestTrue(*(TEXT("move ") + Name + TEXT(": wind-up starts neutral")), Distance(BabelEnemyPose::Evaluate(Move, EBabelEnemyPosePhase::Windup, 0.f), Neutral) < 0.01f);
		TestTrue(*(TEXT("move ") + Name + TEXT(": wind-up ends coiled")), Distance(BabelEnemyPose::Evaluate(Move, EBabelEnemyPosePhase::Windup, 1.f), W) < 0.01f);
		TestTrue(*(TEXT("move ") + Name + TEXT(": recovery ends neutral")), Distance(BabelEnemyPose::Evaluate(Move, EBabelEnemyPosePhase::Recover, 1.f), Neutral) < 0.01f);
		TestTrue(*(TEXT("move ") + Name + TEXT(": the coil arrives early (readable)")),
			Distance(BabelEnemyPose::Evaluate(Move, EBabelEnemyPosePhase::Windup, 0.4f), W) < Distance(W, Neutral) * 0.4f);
		TestTrue(*(TEXT("move ") + Name + TEXT(": release is held a beat")), BabelEnemyPose::ReleaseHold(Move) >= 0.12f);
	}
	TestEqual(TEXT("no tremble early"), BabelEnemyPose::Tremble(0.5f), 0.f);
	TestEqual(TEXT("full tremble at the end"), BabelEnemyPose::Tremble(1.f), 1.f);
	return true;
}

#endif
