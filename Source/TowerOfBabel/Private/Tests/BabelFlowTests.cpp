#include "Misc/AutomationTest.h"
#include "Combat/BabelCastStyle.h"
#include "Combat/BabelWeaponArt.h"
#include "Data/BabelCatalog.h"
#include "Movement/BabelFlow.h"
#include "Progression/BabelIntrinsics.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelFlowTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDashChargesTest, "Babel.Flow.DashCharges", BabelFlowTestFlags)
bool FBabelDashChargesTest::RunTest(const FString& Parameters)
{
	FBabelDashCharges D;
	D.Reset(2, 1.f);
	TestEqual(TEXT("starts full"), D.Charges, 2);
	TestTrue(TEXT("first dash"), D.Consume());
	TestTrue(TEXT("second dash"), D.Consume());
	TestFalse(TEXT("empty: no third"), D.Consume());
	TestEqual(TEXT("still empty"), D.Charges, 0);
	D.Tick(0.5f);
	TestEqual(TEXT("half way: nothing yet"), D.Charges, 0);
	D.Tick(0.6f);
	TestEqual(TEXT("one back after a second"), D.Charges, 1);
	D.Tick(5.f);
	TestEqual(TEXT("never past max"), D.Charges, 2);
	TestEqual(TEXT("full: no progress kept"), D.Progress, 0.f);
	D.Consume();
	D.Refund(10);
	TestEqual(TEXT("refund caps at max"), D.Charges, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFlowRulesTest, "Babel.Flow.ChainsStrikesCancels", BabelFlowTestFlags)
bool FBabelFlowRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("first dash full cost"), BabelFlow::ChainStaminaScale(0), 1.f);
	TestTrue(TEXT("chained dashes cost less"), BabelFlow::ChainStaminaScale(1) < 1.f);
	TestTrue(TEXT("and less again"), BabelFlow::ChainStaminaScale(2) <= BabelFlow::ChainStaminaScale(1));
	TestEqual(TEXT("2 dashes at DEX 10"), BabelFlow::DashChargesFor(10), 2);
	TestEqual(TEXT("3 dashes at DEX 16"), BabelFlow::DashChargesFor(16), 3);
	TestTrue(TEXT("DEX refills faster"), BabelFlow::DashRechargeFor(20) < BabelFlow::DashRechargeFor(10));

	FBabelAttack Light;
	Light.Windup = 0.3f;
	Light.LungeDistance = 60.f;
	Light.BaseDamage = 5;
	Light.PoiseDamage = 10.f;
	const FBabelAttack Strike = BabelFlow::MakeDashStrike(Light);
	TestTrue(TEXT("dash strike is flagged"), Strike.bDashStrike);
	TestTrue(TEXT("comes out faster"), Strike.Windup < Light.Windup);
	TestTrue(TEXT("carries further"), Strike.LungeDistance > Light.LungeDistance);
	TestTrue(TEXT("hits harder"), Strike.BaseDamage > Light.BaseDamage && Strike.PoiseDamage > Light.PoiseDamage);

	TestFalse(TEXT("no cancel before the hit"), BabelFlow::CanCancelAttack(false, false, EBabelCancelInto::Dash, false));
	TestTrue(TEXT("light after hit: dash"), BabelFlow::CanCancelAttack(true, false, EBabelCancelInto::Dash, false));
	TestTrue(TEXT("light after hit: skill"), BabelFlow::CanCancelAttack(true, false, EBabelCancelInto::Skill, false));
	TestTrue(TEXT("heavy after hit: dash"), BabelFlow::CanCancelAttack(true, true, EBabelCancelInto::Dash, false));
	TestFalse(TEXT("heavy after hit: no skill"), BabelFlow::CanCancelAttack(true, true, EBabelCancelInto::Skill, false));
	TestTrue(TEXT("heavy skill cancel with the perk"), BabelFlow::CanCancelAttack(true, true, EBabelCancelInto::Skill, true));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelCastStyleTest, "Babel.Cast.EveryAbilityHasABody", BabelFlowTestFlags)
bool FBabelCastStyleTest::RunTest(const FString& Parameters)
{
	// Every kind with every family resolves to a real style.
	for (int32 k = 0; k <= static_cast<int32>(EBabelArtKind::Zone); ++k)
	{
		for (int32 f = 0; f <= static_cast<int32>(EBabelWeaponFamily::None); ++f)
		{
			const EBabelCastStyle Style = BabelCast::DefaultStyle(static_cast<EBabelArtKind>(k), static_cast<EBabelWeaponFamily>(f));
			TestTrue(FString::Printf(TEXT("kind %d family %d resolves"), k, f), Style != EBabelCastStyle::Auto);
		}
	}
	TestTrue(TEXT("explicit wins"), BabelCast::Resolve(EBabelCastStyle::Roar, EBabelArtKind::Burst, EBabelWeaponFamily::Blades) == EBabelCastStyle::Roar);
	TestTrue(TEXT("bows draw"), BabelCast::DefaultStyle(EBabelArtKind::Volley, EBabelWeaponFamily::Bows) == EBabelCastStyle::Draw);
	TestTrue(TEXT("leaps go overhead"), BabelCast::DefaultStyle(EBabelArtKind::Leap, EBabelWeaponFamily::Blunt) == EBabelCastStyle::Overhead);

	// Every style moves the body: the wound-up pose differs from the release.
	for (int32 i = 1; i <= static_cast<int32>(EBabelCastStyle::Offering); ++i)
	{
		const EBabelCastStyle Style = static_cast<EBabelCastStyle>(i);
		const FBabelCastPose W = BabelCast::WindupPose(Style);
		const FBabelCastPose R = BabelCast::ReleasePose(Style);
		const float Diff = FMath::Abs(W.Lean - R.Lean) + FMath::Abs(W.Twist - R.Twist) + FMath::Abs(W.Crouch - R.Crouch)
			+ FMath::Abs(W.ArmRaise - R.ArmRaise) + FMath::Abs(W.Reach - R.Reach) + FMath::Abs(W.Stretch - R.Stretch);
		TestTrue(FString::Printf(TEXT("%s: windup and release differ"), *BabelCast::StyleName(Style)), Diff > 0.5f);
	}

	// Phases in order, and home to neutral at the end.
	EBabelCastPhase Phase = EBabelCastPhase::None;
	BabelCast::Evaluate(EBabelCastStyle::Slam, 0.1f, 0.4f, 0.5f, Phase);
	TestTrue(TEXT("windup"), Phase == EBabelCastPhase::Windup);
	BabelCast::Evaluate(EBabelCastStyle::Slam, 0.4f + BabelCast::ReleaseTime * 0.5f, 0.4f, 0.5f, Phase);
	TestTrue(TEXT("release"), Phase == EBabelCastPhase::Release);
	BabelCast::Evaluate(EBabelCastStyle::Slam, 0.4f + BabelCast::ReleaseTime + 0.2f, 0.4f, 0.5f, Phase);
	TestTrue(TEXT("recover"), Phase == EBabelCastPhase::Recover);
	const FBabelCastPose End = BabelCast::Evaluate(EBabelCastStyle::Slam, 5.f, 0.4f, 0.5f, Phase);
	TestTrue(TEXT("done"), Phase == EBabelCastPhase::None);
	TestEqual(TEXT("neutral after"), End.Crouch, 0.f);

	// Anticipation: the first half of the windup covers less than half the pose.
	const FBabelCastPose Half = BabelCast::Evaluate(EBabelCastStyle::Slam, 0.2f, 0.4f, 0.5f, Phase);
	TestTrue(TEXT("eases in"), Half.Crouch < BabelCast::WindupPose(EBabelCastStyle::Slam).Crouch * 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelIntrinsicStateTest, "Babel.Intrinsics.State", BabelFlowTestFlags)
bool FBabelIntrinsicStateTest::RunTest(const FString& Parameters)
{
	// Full House: three different moves complete the hand; a repeat throws it in.
	FBabelHand Hand;
	TestFalse(TEXT("one card"), Hand.Play("Light"));
	TestFalse(TEXT("repeat resets"), Hand.Play("Light"));
	TestEqual(TEXT("repeat starts a new hand"), Hand.Cards.Num(), 1);
	TestFalse(TEXT("two"), Hand.Play("Heavy"));
	TestTrue(TEXT("three different: full"), Hand.Play("Skill0"));
	TestTrue(TEXT("ready"), Hand.bReady);

	// Momentum: builds, caps, decays after the delay.
	FBabelMomentum M;
	for (int32 i = 0; i < 9; ++i)
	{
		M.Gain();
	}
	TestEqual(TEXT("caps at max"), M.Stacks, FBabelMomentum::Max);
	M.Tick(FBabelMomentum::DecayDelay - 0.1f);
	TestEqual(TEXT("holds before the delay"), M.Stacks, FBabelMomentum::Max);
	M.Tick(0.2f);
	TestEqual(TEXT("one falls at the delay"), M.Stacks, FBabelMomentum::Max - 1);
	for (int32 i = 0; i < 20; ++i)
	{
		M.Tick(0.5f);
	}
	TestEqual(TEXT("all gone in time"), M.Stacks, 0);

	// Overcharge: casts close together weave; three weaves arm the blink.
	FBabelWeave W;
	TestFalse(TEXT("first cast is not a weave"), W.Cast(0.f));
	TestTrue(TEXT("second within the window"), W.Cast(1.f));
	TestTrue(TEXT("third"), W.Cast(2.f));
	TestTrue(TEXT("fourth arms the blink"), W.Cast(3.f) && W.bBlinkReady);
	TestFalse(TEXT("too slow breaks the chain"), W.Cast(10.f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelIntrinsicCatalogTest, "Babel.Intrinsics.EveryChampionHasOne", BabelFlowTestFlags)
bool FBabelIntrinsicCatalogTest::RunTest(const FString& Parameters)
{
	TSet<int32> Seen;
	for (const FBabelChampionDef& C : BabelCatalog::Champions())
	{
		const EBabelIntrinsic Id = BabelIntrinsics::ForChampion(C.Id);
		TestTrue(FString::Printf(TEXT("%s has an intrinsic"), *C.Id.ToString()), Id != EBabelIntrinsic::None);
		TestFalse(FString::Printf(TEXT("%s: one each"), *C.Id.ToString()), Seen.Contains(static_cast<int32>(Id)));
		Seen.Add(static_cast<int32>(Id));
		const FBabelIntrinsicDef& Def = BabelIntrinsics::Get(Id);
		TestTrue(FString::Printf(TEXT("%s: def matches"), *C.Id.ToString()), Def.Id == Id);
		TestFalse(FString::Printf(TEXT("%s: named"), *C.Id.ToString()), Def.Name.IsEmpty());
		TestFalse(FString::Printf(TEXT("%s: described"), *C.Id.ToString()), Def.Description.IsEmpty());
		TestFalse(FString::Printf(TEXT("%s: synergy hint"), *C.Id.ToString()), Def.Synergy.IsEmpty());
	}
	return true;
}

#endif
