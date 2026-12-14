#include "Misc/AutomationTest.h"
#include "Combat/BabelSwingPose.h"
#include "Data/BabelSkillCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelSwingTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	float Dist(const FBabelCastPose& A, const FBabelCastPose& B)
	{
		return FMath::Abs(A.Lean - B.Lean) + FMath::Abs(A.Twist - B.Twist) + FMath::Abs(A.Crouch - B.Crouch)
			+ FMath::Abs(A.ArmRaise - B.ArmRaise) + FMath::Abs(A.Reach - B.Reach) + FMath::Abs(A.Stretch - B.Stretch);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSwingArcsTest, "Babel.Anim.SwingArcs", BabelSwingTestFlags)
bool FBabelSwingArcsTest::RunTest(const FString& Parameters)
{
	const FBabelCastPose Neutral;
	for (int32 a = 0; a <= static_cast<int32>(EBabelSwingArc::ClawLeft); ++a)
	{
		const EBabelSwingArc Arc = static_cast<EBabelSwingArc>(a);
		const FString Name = FString::Printf(TEXT("arc %d"), a);
		const FBabelCastPose W = BabelSwingPose::Key(Arc, EBabelSwingPhase::Windup);
		const FBabelCastPose R = BabelSwingPose::Key(Arc, EBabelSwingPhase::Release);
		TestTrue(*(Name + TEXT(": a real coil")), Dist(W, Neutral) >= 0.8f);
		TestTrue(*(Name + TEXT(": the release snaps away from it")), Dist(W, R) >= 0.6f);
		TestTrue(*(Name + TEXT(": wind-up starts neutral")), Dist(BabelSwingPose::Evaluate(Arc, EBabelSwingPhase::Windup, 0.f, false), Neutral) < 0.01f);
		TestTrue(*(Name + TEXT(": recovery returns to guard")), Dist(BabelSwingPose::Evaluate(Arc, EBabelSwingPhase::Recover, 1.f, false), Neutral) < 0.01f);
		// Heavies coil deeper than lights, and never leave the rig's range.
		const FBabelCastPose HW = BabelSwingPose::Evaluate(Arc, EBabelSwingPhase::Windup, 1.f, true);
		TestTrue(*(Name + TEXT(": heavy coils deeper")), Dist(HW, Neutral) > Dist(W, Neutral));
		TestTrue(*(Name + TEXT(": heavy stays in range")), FMath::Abs(HW.Lean) <= 1.f && FMath::Abs(HW.Twist) <= 1.f && HW.Crouch <= 1.f);
	}

	// A chain reads as forehand, backhand, finisher: consecutive steps differ.
	for (EBabelWeaponFamily F : { EBabelWeaponFamily::Blades, EBabelWeaponFamily::Blunt, EBabelWeaponFamily::Polearms, EBabelWeaponFamily::Cards, EBabelWeaponFamily::Natural })
	{
		TestTrue(TEXT("steps 1 and 2 differ"), BabelSwingPose::ArcFor(F, 0) != BabelSwingPose::ArcFor(F, 1));
		TestTrue(TEXT("steps 2 and 3 differ"), BabelSwingPose::ArcFor(F, 1) != BabelSwingPose::ArcFor(F, 2));
		TestTrue(TEXT("the chain loops"), BabelSwingPose::ArcFor(F, 3) == BabelSwingPose::ArcFor(F, 0));
	}
	TestTrue(TEXT("a backhand mirrors the forehand"), FMath::IsNearlyEqual(
		BabelSwingPose::Key(EBabelSwingArc::SlashLeft, EBabelSwingPhase::Windup).Twist,
		-BabelSwingPose::Key(EBabelSwingArc::SlashRight, EBabelSwingPhase::Windup).Twist));
	TestTrue(TEXT("heavies hold the contact longer"), BabelSwingPose::ReleaseHold(true) > BabelSwingPose::ReleaseHold(false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSkillRolesTest, "Babel.Skills.Roles", BabelSwingTestFlags)
bool FBabelSkillRolesTest::RunTest(const FString& Parameters)
{
	// Every role exists in the catalog, so offers can always fill a gap.
	TMap<EBabelSkillRole, int32> Count;
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		Count.FindOrAdd(BabelSkills::RoleOf(Def.Move))++;
	}
	for (EBabelSkillRole Role : { EBabelSkillRole::Damage, EBabelSkillRole::Movement, EBabelSkillRole::Control, EBabelSkillRole::Guard })
	{
		TestTrue(*FString::Printf(TEXT("%s skills exist"), *BabelSkills::RoleName(Role)), Count.FindRef(Role) >= 3);
	}

	FBabelWeaponArt Dash;
	Dash.Kind = EBabelArtKind::Dash;
	TestTrue(TEXT("a dash moves you"), BabelSkills::RoleOf(Dash) == EBabelSkillRole::Movement);
	FBabelWeaponArt Hook;
	Hook.Kind = EBabelArtKind::Wave;
	Hook.Hit.Knockback = -300.f;
	TestTrue(TEXT("a pull controls"), BabelSkills::RoleOf(Hook) == EBabelSkillRole::Control);
	FBabelWeaponArt Cry;
	Cry.Kind = EBabelArtKind::Warcry;
	TestTrue(TEXT("a war cry guards"), BabelSkills::RoleOf(Cry) == EBabelSkillRole::Guard);
	return true;
}

#endif
