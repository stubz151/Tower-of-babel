#include "Misc/AutomationTest.h"
#include "Combat/BabelHitReact.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelReactTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelHitReactChooseTest, "Babel.Animation.HitReact.Choose", BabelReactTestFlags)
bool FBabelHitReactChooseTest::RunTest(const FString& Parameters)
{
	FBabelHitReactInput In;
	In.DamageFraction = 0.01f;
	TestTrue(TEXT("a scratch is a twitch"), BabelHitReact::Choose(In) == EBabelHitReaction::Twitch);
	In.DamageFraction = 0.1f;
	TestTrue(TEXT("a clean hit flinches"), BabelHitReact::Choose(In) == EBabelHitReaction::Flinch);
	In.bCommitted = true;
	TestTrue(TEXT("mid-swing it only twitches"), BabelHitReact::Choose(In) == EBabelHitReaction::Twitch);
	In.bCommitted = false;
	In.bArmored = true;
	TestTrue(TEXT("hyper armor only twitches"), BabelHitReact::Choose(In) == EBabelHitReaction::Twitch);
	In.bArmored = false;
	In.bPoiseBroken = true;
	TestTrue(TEXT("poise break staggers"), BabelHitReact::Choose(In) == EBabelHitReaction::Stagger);
	In.bHeavy = true;
	TestTrue(TEXT("a heavy poise break knocks a soldier down"), BabelHitReact::Choose(In) == EBabelHitReaction::Knockdown);
	In.Weight = EBabelBodyWeight::Heavy;
	TestTrue(TEXT("a brute only stumbles"), BabelHitReact::Choose(In) == EBabelHitReaction::Stagger);
	In.Weight = EBabelBodyWeight::Colossal;
	TestTrue(TEXT("a boss never leaves its feet"), BabelHitReact::Choose(In) == EBabelHitReaction::Flinch);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelHitReactCurveTest, "Babel.Animation.HitReact.Curves", BabelReactTestFlags)
bool FBabelHitReactCurveTest::RunTest(const FString& Parameters)
{
	const EBabelHitReaction All[] = { EBabelHitReaction::Twitch, EBabelHitReaction::Flinch, EBabelHitReaction::Stagger, EBabelHitReaction::Knockdown };
	float LastDuration = 0.f;
	for (const EBabelHitReaction R : All)
	{
		const float D = BabelHitReact::Duration(R, EBabelBodyWeight::Medium);
		TestTrue(TEXT("bigger reactions last longer"), D > LastDuration);
		LastDuration = D;
		const FBabelReactFrame Start = BabelHitReact::Evaluate(R, 0.f, EBabelBodyWeight::Medium);
		const FBabelReactFrame Peak = BabelHitReact::Evaluate(R, 0.2f, EBabelBodyWeight::Medium);
		const FBabelReactFrame End = BabelHitReact::Evaluate(R, 1.f, EBabelBodyWeight::Medium);
		TestTrue(TEXT("starts neutral"), FMath::Abs(Start.Pose.Lean) < 0.05f);
		TestTrue(TEXT("leans away from the hit"), Peak.Pose.Lean < -0.1f);
		TestTrue(TEXT("ends neutral"), FMath::Abs(End.Pose.Lean) < 0.02f && FMath::Abs(End.Pose.Twist) < 0.02f && FMath::Abs(End.Pose.Crouch) < 0.02f);
		TestTrue(TEXT("ends on the floor"), FMath::Abs(End.Lift) < 0.5f);
		TestTrue(TEXT("never slides backward toward the attacker"), End.Slide >= 0.f);
	}
	TestTrue(TEXT("light bodies slide further"), BabelHitReact::Evaluate(EBabelHitReaction::Stagger, 1.f, EBabelBodyWeight::Light).Slide
		> BabelHitReact::Evaluate(EBabelHitReaction::Stagger, 1.f, EBabelBodyWeight::Heavy).Slide);
	TestTrue(TEXT("knockdown fits inside a stagger"), BabelHitReact::Duration(EBabelHitReaction::Knockdown, EBabelBodyWeight::Light) < 1.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDeathChooseTest, "Babel.Animation.Death.Choose", BabelReactTestFlags)
bool FBabelDeathChooseTest::RunTest(const FString& Parameters)
{
	FBabelKillContext K;
	TestTrue(TEXT("a plain kill crumples"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Crumple);
	K.bHeavy = true;
	TestTrue(TEXT("a heavy kill flings"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Fling);
	K.OverkillFraction = 0.8f;
	TestTrue(TEXT("huge overkill launches"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Launch);
	K.Weight = EBabelBodyWeight::Heavy;
	TestTrue(TEXT("brutes don't fly"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Fling);
	K = FBabelKillContext();
	K.ChillStacks = 1;
	K.DamageType = EBabelDamageType::Crushing;
	TestTrue(TEXT("frozen and crushed shatters"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Shatter);
	K = FBabelKillContext();
	K.BurnStacks = 2;
	TestTrue(TEXT("burning bodies ember out"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::EmberOut);
	K = FBabelKillContext();
	K.BleedStacks = 3;
	TestTrue(TEXT("bled bodies bleed out"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Bleedout);
	K = FBabelKillContext();
	K.DamageType = EBabelDamageType::Mystical;
	K.OverkillFraction = 0.3f;
	TestTrue(TEXT("mystical overkill unravels"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Unravel);
	K.Weight = EBabelBodyWeight::Colossal;
	TestTrue(TEXT("bosses fall where they stand"), BabelHitReact::ChooseDeath(K) == EBabelDeathStyle::Crumple);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelDeathCurveTest, "Babel.Animation.Death.Curves", BabelReactTestFlags)
bool FBabelDeathCurveTest::RunTest(const FString& Parameters)
{
	for (int32 s = 0; s < int32(EBabelDeathStyle::Count); ++s)
	{
		const EBabelDeathStyle Style = EBabelDeathStyle(s);
		const FString Name = BabelHitReact::DeathName(Style);
		const float D = BabelHitReact::DeathDuration(Style);
		// The game mode removes a body 3s after death: every death plays out before that.
		TestTrue(*FString::Printf(TEXT("%s: finishes before the body is removed"), *Name), D > 0.2f && D < 2.5f);
		float MinLift = 0.f;
		for (float T = 0.f; T <= D; T += 0.05f)
		{
			const FBabelDeathFrame F = BabelHitReact::EvaluateDeath(Style, T, EBabelBodyWeight::Light);
			MinLift = FMath::Min(MinLift, F.Lift);
			TestTrue(*FString::Printf(TEXT("%s: scale stays in 0..1"), *Name), F.Scale >= -0.01f && F.Scale <= 1.01f);
		}
		TestTrue(*FString::Printf(TEXT("%s: never sinks through the floor"), *Name), MinLift >= -0.01f);
		const FBabelDeathFrame End = BabelHitReact::EvaluateDeath(Style, D + 1.f, EBabelBodyWeight::Medium);
		TestTrue(*FString::Printf(TEXT("%s: lands"), *Name), End.Lift < 50.f);
		const bool bGone = Style == EBabelDeathStyle::Shatter || Style == EBabelDeathStyle::Unravel;
		TestTrue(*FString::Printf(TEXT("%s: %s"), *Name, bGone ? TEXT("comes apart") : TEXT("leaves a body")), bGone ? End.Scale < 0.05f : End.Scale > 0.5f);
	}
	TestTrue(TEXT("a launch flies further than a fling"), BabelHitReact::EvaluateDeath(EBabelDeathStyle::Launch, 2.f, EBabelBodyWeight::Medium).Travel
		> BabelHitReact::EvaluateDeath(EBabelDeathStyle::Fling, 2.f, EBabelBodyWeight::Medium).Travel);
	TestTrue(TEXT("weights"), BabelHitReact::WeightOf(500.f, 1.f, true) == EBabelBodyWeight::Colossal
		&& BabelHitReact::WeightOf(20.f, 0.7f, false) == EBabelBodyWeight::Light && BabelHitReact::WeightOf(200.f, 1.5f, false) == EBabelBodyWeight::Heavy);
	return true;
}

#endif
