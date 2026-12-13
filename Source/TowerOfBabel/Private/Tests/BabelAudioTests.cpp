#include "Misc/AutomationTest.h"
#include "Audio/BabelAudioTypes.h"
#include "Audio/BabelSynth.h"
#include "Movement/BabelMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelAudioTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSynthTest, "Babel.Audio.SynthRendersEveryCue", BabelAudioTestFlags)
bool FBabelSynthTest::RunTest(const FString& Parameters)
{
	for (int32 i = 0; i < static_cast<int32>(EBabelSoundCue::Count); ++i)
	{
		const EBabelSoundCue Cue = static_cast<EBabelSoundCue>(i);
		const FString Name = BabelAudio::CueName(Cue);
		const TArray<int16> A = BabelSynth::Render(Cue, 1);
		const TArray<int16> B = BabelSynth::Render(Cue, 2);
		TestTrue(FString::Printf(TEXT("%s: renders"), *Name), A.Num() > 0);
		const float Peak = BabelSynth::Peak(A);
		TestTrue(FString::Printf(TEXT("%s: audible"), *Name), Peak > 0.3f);
		TestTrue(FString::Printf(TEXT("%s: no clipping"), *Name), Peak <= 0.99f);
		TestTrue(FString::Printf(TEXT("%s: right length"), *Name),
			FMath::Abs(A.Num() - BabelSynth::Duration(Cue) * BabelSynth::SampleRate) <= 2.f);
		TestTrue(FString::Printf(TEXT("%s: variations differ"), *Name), A != B);
		if (A.Num() > 0)
		{
			TestTrue(FString::Printf(TEXT("%s: ends quietly (no click)"), *Name), FMath::Abs(static_cast<int32>(A.Last())) < 1500);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelVoiceLimitTest, "Babel.Audio.VoiceLimiting", BabelAudioTestFlags)
bool FBabelVoiceLimitTest::RunTest(const FString& Parameters)
{
	FBabelSoundCueDef Def;
	Def.MinInterval = 0.05f;
	Def.MaxVoices = 2;
	Def.VoiceWindow = 0.3f;
	TestTrue(TEXT("first plays"), BabelAudio::CanPlay(Def, {}, 1.f));
	TestFalse(TEXT("too soon after the last"), BabelAudio::CanPlay(Def, { 0.98f }, 1.f));
	TestFalse(TEXT("voice cap reached"), BabelAudio::CanPlay(Def, { 0.8f, 0.9f }, 1.f));
	TestTrue(TEXT("old voices expire"), BabelAudio::CanPlay(Def, { 0.5f, 0.9f }, 1.f));

	FRandomStream Rng(7);
	int32 Last = 0;
	for (int32 i = 0; i < 50; ++i)
	{
		const int32 Next = BabelAudio::PickVariation(4, Last, Rng);
		TestTrue(TEXT("never the same variation twice"), Next != Last && Next >= 0 && Next < 4);
		Last = Next;
	}
	TestEqual(TEXT("one variation"), BabelAudio::PickVariation(1, 0, Rng), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMusicTest, "Babel.Audio.AdaptiveMusic", BabelAudioTestFlags)
bool FBabelMusicTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("silence between fights"), BabelAudio::CombatIntensity(false, false, 0, 3, 1.f), 0.f);
	const float Light = BabelAudio::CombatIntensity(true, false, 1, 4, 1.f);
	const float Full = BabelAudio::CombatIntensity(true, false, 4, 4, 1.f);
	const float Hurt = BabelAudio::CombatIntensity(true, false, 1, 4, 0.1f);
	TestTrue(TEXT("a full field is hotter"), Full > Light);
	TestTrue(TEXT("low health is hotter"), Hurt > Light);
	TestTrue(TEXT("duels are hot"), BabelAudio::CombatIntensity(false, true, 0, 3, 1.f) >= 0.75f);

	const FVector Calm = BabelAudio::LayerVolumes(0.f);
	const FVector Mid = BabelAudio::LayerVolumes(0.5f);
	const FVector Max = BabelAudio::LayerVolumes(1.f);
	TestTrue(TEXT("calm alone at 0"), Calm.X > 0.99f && Calm.Y < 0.01f && Calm.Z < 0.01f);
	TestTrue(TEXT("combat at 0.5, no danger yet"), Mid.Y > 0.99f && Mid.Z < 0.01f);
	TestTrue(TEXT("danger at 1"), Max.Z > 0.99f);
	// Equal power across the calm-combat crossfade: no dip in loudness.
	for (float I = 0.f; I <= 0.4f; I += 0.05f)
	{
		const FVector L = BabelAudio::LayerVolumes(I);
		TestTrue(TEXT("equal power"), FMath::IsNearlyEqual(L.X * L.X + L.Y * L.Y, 1.f, 0.01f));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelAudioRulesTest, "Babel.Audio.ImpactsHeartbeatStrides", BabelAudioTestFlags)
bool FBabelAudioRulesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("crushing sounds crushing"), BabelAudio::ImpactCue(EBabelDamageType::Crushing) == EBabelSoundCue::HitCrushing);
	TestTrue(TEXT("mystical sounds mystical"), BabelAudio::ImpactCue(EBabelDamageType::Mystical) == EBabelSoundCue::HitMystical);
	const FVector2D Small = BabelAudio::ImpactShape(3.f, false, false);
	const FVector2D Big = BabelAudio::ImpactShape(30.f, true, true);
	TestTrue(TEXT("big hits are louder"), Big.X > Small.X);
	TestTrue(TEXT("big hits are deeper"), Big.Y < Small.Y);

	TestEqual(TEXT("no heartbeat when healthy"), BabelAudio::HeartbeatInterval(0.8f), 0.f);
	TestTrue(TEXT("heartbeat when low"), BabelAudio::HeartbeatInterval(0.2f) > 0.f);
	TestTrue(TEXT("faster near death"), BabelAudio::HeartbeatInterval(0.05f) < BabelAudio::HeartbeatInterval(0.25f));

	TestTrue(TEXT("running strides are longer"), BabelAudio::StrideLength(450.f, 1.f) > BabelAudio::StrideLength(150.f, 1.f));
	TestTrue(TEXT("big bodies stride further"), BabelAudio::StrideLength(300.f, 1.5f) > BabelAudio::StrideLength(300.f, 1.f));

	TestTrue(TEXT("parries duck the music"), BabelAudio::DefaultCueDef(EBabelSoundCue::Parry).DuckMusic > 0.f);
	TestTrue(TEXT("footsteps are quiet"), BabelAudio::DefaultCueDef(EBabelSoundCue::Footstep).Volume < 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelStickAimTest, "Babel.Movement.StickAndAimAssist", BabelAudioTestFlags)
bool FBabelStickAimTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("drift inside the dead zone is ignored"), BabelMovement::ShapeStick(FVector2D(0.1f, 0.05f), 0.18f).IsZero());
	const FVector2D Full = BabelMovement::ShapeStick(FVector2D(0.f, 1.f), 0.18f);
	TestTrue(TEXT("full tilt is full speed"), FMath::IsNearlyEqual(Full.Size(), 1.f, 0.001f));
	const FVector2D Half = BabelMovement::ShapeStick(FVector2D(0.6f, 0.f), 0.18f);
	TestTrue(TEXT("half tilt walks"), Half.Size() < 0.6f && Half.Size() > 0.1f);
	const FVector2D Diag = BabelMovement::ShapeStick(FVector2D(0.5f, 0.5f), 0.18f);
	TestTrue(TEXT("direction kept"), FMath::IsNearlyEqual(Diag.X, Diag.Y, 0.001f));

	const FVector Input(1.f, 0.f, 0.f);
	const float Ahead = BabelMovement::AimScore(FVector(300.f, 0.f, 0.f), Input, 450.f, 70.f);
	const float NearButBehind = BabelMovement::AimScore(FVector(-100.f, 0.f, 0.f), Input, 450.f, 70.f);
	TestTrue(TEXT("the enemy you push toward is a target"), Ahead >= 0.f);
	TestTrue(TEXT("the one behind you isn't"), NearButBehind < 0.f);
	TestTrue(TEXT("out of reach isn't"), BabelMovement::AimScore(FVector(600.f, 0.f, 0.f), Input, 450.f, 70.f) < 0.f);
	TestEqual(TEXT("no input: nearest"), BabelMovement::AimScore(FVector(0.f, 200.f, 0.f), FVector::ZeroVector, 450.f, 70.f), 200.f);

	TestEqual(TEXT("no target: base lunge"), BabelMovement::MagnetLunge(0.f, 200.f, 60.f, false), 60.f);
	TestEqual(TEXT("already close: no lunge"), BabelMovement::MagnetLunge(100.f, 200.f, 60.f, true), 0.f);
	TestTrue(TEXT("far: capped"), BabelMovement::MagnetLunge(1000.f, 200.f, 60.f, true) <= 150.f);
	return true;
}

#endif
