#include "Misc/AutomationTest.h"
#include "Animation/BabelMontageTiming.h"
#include "Combat/BabelImpactFeedback.h"
#include "Core/BabelFeel.h"
#include "Core/BabelPerf.h"
#include "Game/BabelArena.h"
#include "Game/BabelGameMode.h"
#include "Game/BabelSlice.h"
#include "Data/BabelEnemyCatalog.h"

#if WITH_DEV_AUTOMATION_TESTS

#define BabelPolishTestFlags (EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelMontageFitTest, "Babel.Polish.Montage.FitPlayRate", BabelPolishTestFlags)
bool FBabelMontageFitTest::RunTest(const FString& Parameters)
{
	// An authored hit at 0.4 s with a 0.4 s design wind-up plays at 1x.
	TestTrue(TEXT("matching timing plays at 1x"), FMath::IsNearlyEqual(BabelMontageTiming::FitPlayRate(0.4f, 0.4f), 1.f));
	// Authored slower than design: speed it up so the hit lands on the design frame.
	TestTrue(TEXT("slow authoring speeds up"), BabelMontageTiming::FitPlayRate(0.6f, 0.4f) > 1.f);
	TestTrue(TEXT("fast authoring slows down"), BabelMontageTiming::FitPlayRate(0.3f, 0.4f) < 1.f);
	// Never so far that the animation turns to mush or a blur.
	TestTrue(TEXT("rate floor"), BabelMontageTiming::FitPlayRate(0.05f, 2.f) >= BabelMontageTiming::MinRate - KINDA_SMALL_NUMBER);
	TestTrue(TEXT("rate ceiling"), BabelMontageTiming::FitPlayRate(3.f, 0.2f) <= BabelMontageTiming::MaxRate + KINDA_SMALL_NUMBER);
	// Missing data never changes the speed.
	TestTrue(TEXT("no hit event"), FMath::IsNearlyEqual(BabelMontageTiming::FitPlayRate(-1.f, 0.4f), 1.f));
	TestTrue(TEXT("no wind-up"), FMath::IsNearlyEqual(BabelMontageTiming::FitPlayRate(0.4f, 0.f), 1.f));
	TestTrue(TEXT("null montage has no events"), BabelMontageTiming::FindEventTime(nullptr, FGameplayTag()) < 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelSliceRulesTest, "Babel.Polish.Slice.Rules", BabelPolishTestFlags)
bool FBabelSliceRulesTest::RunTest(const FString& Parameters)
{
	FBabelSliceConfig Slice;
	TestTrue(TEXT("slice is on by default"), Slice.bEnabled);
	TestTrue(TEXT("skills allowed"), Slice.Allows(EBabelRewardKind::Skill));
	TestTrue(TEXT("augments allowed"), Slice.Allows(EBabelRewardKind::Augment));
	TestFalse(TEXT("no stairs on one floor"), Slice.Allows(EBabelRewardKind::Path));
	TestFalse(TEXT("magic off"), Slice.Allows(EBabelRewardKind::Spell));
	TestFalse(TEXT("spellcraft off"), Slice.Allows(EBabelRewardKind::Spellcraft));
	TestTrue(TEXT("four slice enemies"), Slice.Enemies.Num() == 4);
	TestTrue(TEXT("thrall in pool"), Slice.AllowsEnemy(TEXT("KilnThrall")));
	TestFalse(TEXT("outsider not in pool"), Slice.AllowsEnemy(TEXT("EchoWraith")));

	FRandomStream Rng(7);
	TArray<FName> Wave = { TEXT("EchoWraith"), TEXT("KilnBrute"), TEXT("Penitent") };
	Slice.FilterWave(Wave, Rng);
	TestTrue(TEXT("wave keeps its size"), Wave.Num() == 3);
	for (const FName& Id : Wave)
	{
		TestTrue(*FString::Printf(TEXT("%s is a slice enemy"), *Id.ToString()), Slice.AllowsEnemy(Id));
	}
	TestTrue(TEXT("pool enemies stay put"), Wave[1] == FName(TEXT("KilnBrute")));

	// Authored waves: three lessons, all from the pool, the last one the hardest.
	for (int32 W = 0; W < 4; ++W)
	{
		const TArray<FName> Lesson = Slice.AuthoredWave(W);
		TestTrue(*FString::Printf(TEXT("wave %d has enemies"), W + 1), Lesson.Num() >= 3);
		for (const FName& Id : Lesson)
		{
			TestTrue(*FString::Printf(TEXT("wave %d: %s is real"), W + 1, *Id.ToString()), BabelEnemyCatalog::FindEnemy(Id) != nullptr);
		}
	}
	TestTrue(TEXT("first wave is thralls only"), !Slice.AuthoredWave(0).Contains(FName(TEXT("KilnBrute"))));
	TestTrue(TEXT("the brute comes last"), Slice.AuthoredWave(2).Contains(FName(TEXT("KilnBrute"))));

	Slice.bEnabled = false;
	TestTrue(TEXT("full game has no authored waves"), Slice.AuthoredWave(0).Num() == 0);
	TestTrue(TEXT("full game allows stairs"), Slice.Allows(EBabelRewardKind::Path));
	TestTrue(TEXT("full game allows any enemy"), Slice.AllowsEnemy(TEXT("EchoWraith")));
	TArray<FName> Untouched = { TEXT("EchoWraith") };
	Slice.FilterWave(Untouched, Rng);
	TestTrue(TEXT("full game leaves waves alone"), Untouched[0] == FName(TEXT("EchoWraith")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelPerfPresetTest, "Babel.Polish.Perf.Presets", BabelPolishTestFlags)
bool FBabelPerfPresetTest::RunTest(const FString& Parameters)
{
	for (const TCHAR* Name : { TEXT("Low"), TEXT("Medium"), TEXT("Demo60"), TEXT("High"), TEXT("Epic") })
	{
		const TArray<FString> Commands = BabelPerf::PresetCommands(Name);
		TestTrue(*FString::Printf(TEXT("%s has commands"), Name), Commands.Num() > 0);
		for (const FString& Cmd : Commands)
		{
			TestTrue(*FString::Printf(TEXT("%s: '%s' is a console assignment"), Name, *Cmd), Cmd.Contains(TEXT(" ")) && !Cmd.StartsWith(TEXT(" ")));
		}
	}
	TestTrue(TEXT("names are case-insensitive"), BabelPerf::PresetCommands(TEXT("demo60")).Num() > 0);
	TestTrue(TEXT("unknown preset is empty"), BabelPerf::PresetCommands(TEXT("Potato")).Num() == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelFeelPresetTest, "Babel.Polish.Feel.Presets", BabelPolishTestFlags)
bool FBabelFeelPresetTest::RunTest(const FString& Parameters)
{
	TestFalse(TEXT("unknown preset refused"), BabelFeel::ApplyPreset(TEXT("Floaty")));
	TestTrue(TEXT("snappy applies"), BabelFeel::ApplyPreset(TEXT("Snappy")));
	TestTrue(TEXT("snappy cancels earlier"), BabelFeel::CancelWindowScale() > 1.f);
	TestTrue(TEXT("weighty applies"), BabelFeel::ApplyPreset(TEXT("Weighty")));
	TestTrue(TEXT("weighty stops harder"), BabelFeel::HitStopScale() > 1.f);
	TestTrue(TEXT("default applies"), BabelFeel::ApplyPreset(TEXT("Default")));
	TestTrue(TEXT("default hit-stop is 1"), FMath::IsNearlyEqual(BabelFeel::HitStopScale(), 1.f));
	// Defaults defer to the character's own tuning.
	TestTrue(TEXT("buffer falls back"), FMath::IsNearlyEqual(BabelFeel::InputBuffer(0.3f), 0.3f));
	TestTrue(TEXT("camera distance falls back"), FMath::IsNearlyEqual(BabelFeel::CameraDistance(1400.f), 1400.f));
	TestTrue(TEXT("describe has lines"), BabelFeel::Describe().Num() > 3);

	// Hit-stop counter for the overlay: only the last second counts.
	BabelFeel::NoteHitStop(100.f);
	BabelFeel::NoteHitStop(100.5f);
	TestTrue(TEXT("two in the last second"), BabelFeel::HitStopsThisSecond(100.6f) >= 2);
	TestTrue(TEXT("old stops fall off"), BabelFeel::HitStopsThisSecond(105.f) == 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelImpactRulesTest, "Babel.Polish.Impact.Rules", BabelPolishTestFlags)
bool FBabelImpactRulesTest::RunTest(const FString& Parameters)
{
	using EK = EBabelImpactKind;
	TestTrue(TEXT("kill beats crit"), BabelImpact::KindFor(EBabelHitOutcome::Killed, true, true) == EK::Kill);
	TestTrue(TEXT("block keeps its look"), BabelImpact::KindFor(EBabelHitOutcome::Blocked, true, true) == EK::Block);
	TestTrue(TEXT("parry"), BabelImpact::KindFor(EBabelHitOutcome::Parried, false, false) == EK::Parry);
	TestTrue(TEXT("crit beats heavy"), BabelImpact::KindFor(EBabelHitOutcome::Hit, true, true) == EK::Crit);
	TestTrue(TEXT("heavy"), BabelImpact::KindFor(EBabelHitOutcome::Hit, true, false) == EK::Heavy);
	TestTrue(TEXT("stagger reads heavy"), BabelImpact::KindFor(EBabelHitOutcome::Staggered, false, false) == EK::Heavy);
	TestTrue(TEXT("plain hit"), BabelImpact::KindFor(EBabelHitOutcome::Hit, false, false) == EK::Hit);

	TestTrue(TEXT("bigger hits are stronger"), BabelImpact::StrengthFor(EK::Hit, 40.f) > BabelImpact::StrengthFor(EK::Hit, 8.f));
	TestTrue(TEXT("strength clamps high"), BabelImpact::StrengthFor(EK::Hit, 9999.f) <= 3.f);
	TestTrue(TEXT("strength clamps low"), BabelImpact::StrengthFor(EK::Hit, 0.f) >= 0.4f);
	TestTrue(TEXT("phase shift is the biggest"), BabelImpact::StrengthFor(EK::PhaseShift, 0.f) >= BabelImpact::StrengthFor(EK::Kill, 50.f));

	TestFalse(TEXT("plain hits leave no mark"), BabelImpact::LeavesDecal(EK::Hit));
	TestFalse(TEXT("blocks leave no mark"), BabelImpact::LeavesDecal(EK::Block));
	TestTrue(TEXT("slams crack the floor"), BabelImpact::LeavesDecal(EK::Slam));
	TestTrue(TEXT("phase shifts crack the floor"), BabelImpact::LeavesDecal(EK::PhaseShift));

	// Flashes are a frame of light, not a lamp; the phase shift is the one long one.
	for (uint8 K = 0; K <= uint8(EK::PhaseShift); ++K)
	{
		const float D = BabelImpact::FlashDuration(EK(K));
		TestTrue(*FString::Printf(TEXT("flash %d is short"), K), D > 0.f && D <= 0.5f);
		TestTrue(*FString::Printf(TEXT("flash %d has a shape"), K), BabelImpact::FlashShape(EK(K)).X > 0.f && BabelImpact::FlashShape(EK(K)).Y > 0.f);
	}
	TestTrue(TEXT("parry outshines a block"), BabelImpact::FlashShape(EK::Parry).X > BabelImpact::FlashShape(EK::Block).X);
	// Damage types are told apart by colour when there's no art.
	TestFalse(TEXT("mystical differs from physical"),
		BabelImpact::FallbackColor(EK::Hit, EBabelDamageType::Mystical).Equals(BabelImpact::FallbackColor(EK::Hit, EBabelDamageType::Physical)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBabelArenaLookTest, "Babel.Polish.Arena.Flicker", BabelPolishTestFlags)
bool FBabelArenaLookTest::RunTest(const FString& Parameters)
{
	float Lo = 10.f, Hi = -10.f;
	for (int32 i = 0; i < 2000; ++i)
	{
		const float F = BabelArenaLook::Flicker(i * 0.013f, 0.6f, 0.2f);
		Lo = FMath::Min(Lo, F);
		Hi = FMath::Max(Hi, F);
	}
	TestTrue(TEXT("flicker stays in band"), Lo >= 0.8f - KINDA_SMALL_NUMBER && Hi <= 1.2f + KINDA_SMALL_NUMBER);
	TestTrue(TEXT("flicker actually moves"), Hi - Lo > 0.1f);
	TestTrue(TEXT("zero amount is steady"), FMath::IsNearlyEqual(BabelArenaLook::Flicker(3.3f, 1.f, 0.f), 1.f));
	// Greybox wear is deterministic and stays near the base colour.
	TestTrue(TEXT("hash is stable"), BabelArenaLook::Hash01(5, 3) == BabelArenaLook::Hash01(5, 3));
	TestTrue(TEXT("hash varies"), BabelArenaLook::Hash01(5, 3) != BabelArenaLook::Hash01(6, 3));
	float HLo = 1.f, HHi = 0.f;
	for (int32 i = 0; i < 256; ++i)
	{
		const float V = BabelArenaLook::Hash01(i, 11);
		HLo = FMath::Min(HLo, V);
		HHi = FMath::Max(HHi, V);
	}
	TestTrue(TEXT("hash in [0,1] and spread"), HLo >= 0.f && HHi <= 1.f && HHi - HLo > 0.8f);
	const FLinearColor Base(0.2f, 0.16f, 0.13f);
	TestTrue(TEXT("walls are sootier"), BabelArenaLook::TileTint(Base, 3, 1.f).G < BabelArenaLook::TileTint(Base, 3, 0.f).G);
	TestTrue(TEXT("tints stay dark"), BabelArenaLook::TileTint(Base, 9, 0.f).R < 0.5f);
	TestTrue(TEXT("tiling grows with size"), BabelArenaLook::TilingFor(FVector(30.f, 30.f, 0.5f), 0.5f) > BabelArenaLook::TilingFor(FVector(2.f, 2.f, 1.f), 0.5f));
	return true;
}

#endif
