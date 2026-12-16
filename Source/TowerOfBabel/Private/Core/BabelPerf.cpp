// Tower of Babel combat demo.

#include "Core/BabelPerf.h"

#include "Characters/BabelEnemyCharacter.h"
#include "Combat/BabelProjectile.h"
#include "Combat/BabelTelegraphActor.h"
#include "Components/LightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "TowerOfBabel.h"
#include "Misc/App.h"
#include "UObject/UObjectIterator.h"

DEFINE_STAT(STAT_BabelCharacterTick);
DEFINE_STAT(STAT_BabelEnemyBrain);
DEFINE_STAT(STAT_BabelTelegraphTick);
DEFINE_STAT(STAT_BabelDirector);
DEFINE_STAT(STAT_BabelHUD);
DEFINE_STAT(STAT_BabelImpact);

namespace
{
	TAutoConsoleVariable<int32> CVarPerfAutoPreset(TEXT("babel.Perf.AutoPreset"), 1, TEXT("Apply the Demo60 preset on start."));
	bool bPerfStartupApplied = false;

	FAutoConsoleCommandWithWorldAndArgs PerfPresetCommand(TEXT("babel.Perf.Preset"), TEXT("Low, Medium, Demo60, High or Epic."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Name = Args.Num() ? Args[0] : FString(TEXT("Demo60"));
			if (!BabelPerf::ApplyPreset(World, Name))
			{
				UE_LOG(LogBabel, Warning, TEXT("Unknown perf preset %s (Low, Medium, Demo60, High, Epic)."), *Name);
			}
		}));

	FAutoConsoleCommandWithWorld PerfReportCommand(TEXT("babel.Perf.Report"), TEXT("Print what the frame is carrying."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			for (const FString& Line : BabelPerf::Report(World))
			{
				UE_LOG(LogBabel, Display, TEXT("%s"), *Line);
			}
		}));
}

TArray<FString> BabelPerf::PresetCommands(const FString& Name)
{
	// The arena is small and lit by a few fires, so Lumen's cost is mostly screen probes and reflections, and
	// shadows are mostly the fire lights. Demo60 keeps Lumen GI (the fire bounce is the look) and trims the rest.
	if (Name.Equals(TEXT("Low"), ESearchCase::IgnoreCase))
	{
		return { TEXT("sg.ResolutionQuality 70"), TEXT("sg.ViewDistanceQuality 1"), TEXT("sg.ShadowQuality 1"), TEXT("sg.GlobalIlluminationQuality 1"),
			TEXT("sg.ReflectionQuality 1"), TEXT("sg.PostProcessQuality 1"), TEXT("sg.EffectsQuality 1"), TEXT("sg.FoliageQuality 0"),
			TEXT("r.VolumetricFog 0"), TEXT("t.MaxFPS 60") };
	}
	if (Name.Equals(TEXT("Medium"), ESearchCase::IgnoreCase))
	{
		return { TEXT("sg.ResolutionQuality 80"), TEXT("sg.ViewDistanceQuality 2"), TEXT("sg.ShadowQuality 2"), TEXT("sg.GlobalIlluminationQuality 2"),
			TEXT("sg.ReflectionQuality 2"), TEXT("sg.PostProcessQuality 2"), TEXT("sg.EffectsQuality 2"), TEXT("r.VolumetricFog 1"),
			TEXT("r.VolumetricFog.GridPixelSize 16"), TEXT("t.MaxFPS 60") };
	}
	if (Name.Equals(TEXT("Demo60"), ESearchCase::IgnoreCase))
	{
		return { TEXT("sg.ResolutionQuality 100"), TEXT("sg.ViewDistanceQuality 2"), TEXT("sg.ShadowQuality 2"), TEXT("sg.GlobalIlluminationQuality 3"),
			TEXT("sg.ReflectionQuality 2"), TEXT("sg.PostProcessQuality 3"), TEXT("sg.EffectsQuality 3"), TEXT("sg.TextureQuality 3"),
			TEXT("r.AntiAliasingMethod 4"), TEXT("r.ScreenPercentage 75"), TEXT("r.TSR.History.ScreenPercentage 100"),
			TEXT("r.Lumen.ScreenProbeGather.DownsampleFactor 16"), TEXT("r.Lumen.Reflections.MaxRoughnessToTrace 0.4"),
			TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal 1"), TEXT("r.VolumetricFog.GridPixelSize 12"), TEXT("r.MotionBlurQuality 0"),
			TEXT("t.MaxFPS 0") };
	}
	if (Name.Equals(TEXT("High"), ESearchCase::IgnoreCase))
	{
		return { TEXT("sg.ResolutionQuality 100"), TEXT("sg.ViewDistanceQuality 3"), TEXT("sg.ShadowQuality 3"), TEXT("sg.GlobalIlluminationQuality 3"),
			TEXT("sg.ReflectionQuality 3"), TEXT("sg.PostProcessQuality 3"), TEXT("sg.EffectsQuality 3"), TEXT("r.ScreenPercentage 85"),
			TEXT("r.MotionBlurQuality 0"), TEXT("t.MaxFPS 0") };
	}
	if (Name.Equals(TEXT("Epic"), ESearchCase::IgnoreCase))
	{
		return { TEXT("scalability 3"), TEXT("r.ScreenPercentage 100"), TEXT("r.MotionBlurQuality 0"), TEXT("t.MaxFPS 0") };
	}
	return {};
}

bool BabelPerf::ApplyPreset(UWorld* World, const FString& Name)
{
	const TArray<FString> Commands = PresetCommands(Name);
	if (Commands.Num() == 0)
	{
		return false;
	}
	for (const FString& Command : Commands)
	{
		if (World)
		{
			UKismetSystemLibrary::ExecuteConsoleCommand(World, Command, nullptr);
		}
		else if (GEngine)
		{
			GEngine->Exec(nullptr, *Command);
		}
	}
	UE_LOG(LogBabel, Display, TEXT("Perf preset %s applied (%d settings)."), *Name, Commands.Num());
	return true;
}

void BabelPerf::ApplyStartupPreset(UWorld* World)
{
	if (bPerfStartupApplied || CVarPerfAutoPreset.GetValueOnGameThread() == 0 || (World && !World->IsGameWorld()))
	{
		return;
	}
	bPerfStartupApplied = true;
	ApplyPreset(World, TEXT("Demo60"));
}

TArray<FString> BabelPerf::Report(const UWorld* World)
{
	TArray<FString> Lines;
	if (!World)
	{
		return Lines;
	}
	int32 Enemies = 0, Telegraphs = 0, Lingering = 0, Projectiles = 0, Lights = 0, ShadowLights = 0;
	for (TActorIterator<ABabelEnemyCharacter> It(const_cast<UWorld*>(World)); It; ++It) { Enemies += It->IsDead() ? 0 : 1; }
	for (const TWeakObjectPtr<ABabelTelegraphActor>& T : ABabelTelegraphActor::GetActive())
	{
		if (T.IsValid() && T->GetWorld() == World)
		{
			++Telegraphs;
			Lingering += T->IsComboFieldLive() ? 1 : 0;
		}
	}
	for (TActorIterator<ABabelProjectile> It(const_cast<UWorld*>(World)); It; ++It) { ++Projectiles; }
	for (TObjectIterator<ULightComponent> It; It; ++It)
	{
		if (It->GetWorld() == World && It->IsRegistered() && It->IsVisible())
		{
			++Lights;
			ShadowLights += It->CastShadows ? 1 : 0;
		}
	}
	const float FrameMs = static_cast<float>(FApp::GetDeltaTime() * 1000.0);
	Lines.Add(FString::Printf(TEXT("Frame: %.2f ms, %.0f fps (target 16.67 ms). For thread and GPU times use 'stat unit' and 'stat gpu'."),
		FrameMs, FrameMs > 0.f ? 1000.f / FrameMs : 0.f));
	Lines.Add(FString::Printf(TEXT("Enemies %d, telegraphs %d (%d lingering fields), projectiles %d"), Enemies, Telegraphs, Lingering, Projectiles));
	Lines.Add(FString::Printf(TEXT("Lights %d (%d casting shadows: keep it under 8 in view)"), Lights, ShadowLights));
	return Lines;
}
