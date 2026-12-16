// Tower of Babel combat demo.

#include "Core/BabelFeel.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TowerOfBabel.h"

namespace
{
	TAutoConsoleVariable<float> CVarFeelHitStop(TEXT("babel.Feel.HitStop"), 1.f, TEXT("Hit-stop length multiplier."));
	TAutoConsoleVariable<float> CVarFeelBuffer(TEXT("babel.Feel.InputBuffer"), -1.f, TEXT("Input buffer seconds (-1: character default)."));
	TAutoConsoleVariable<float> CVarFeelShake(TEXT("babel.Feel.Shake"), 1.f, TEXT("Camera trauma multiplier."));
	TAutoConsoleVariable<float> CVarFeelCameraLag(TEXT("babel.Feel.CameraLag"), 0.f, TEXT("Camera lag speed (0: character default)."));
	TAutoConsoleVariable<float> CVarFeelCameraDistance(TEXT("babel.Feel.CameraDistance"), 0.f, TEXT("Camera arm length cm (0: character default)."));
	TAutoConsoleVariable<float> CVarFeelCameraPitch(TEXT("babel.Feel.CameraPitch"), 0.f, TEXT("Camera pitch degrees (0: character default)."));
	TAutoConsoleVariable<float> CVarFeelCancel(TEXT("babel.Feel.CancelWindow"), 1.f, TEXT("Chain and cancel window multiplier."));
	TAutoConsoleVariable<float> CVarFeelEnemyWindup(TEXT("babel.Feel.EnemyWindup"), 1.f, TEXT("Enemy telegraph length multiplier."));
	TAutoConsoleVariable<int32> CVarFeelFitMontages(TEXT("babel.Feel.FitMontages"), 1, TEXT("Stretch attack montages so the hit frame lands on the tuned wind-up."));
	TAutoConsoleVariable<int32> CVarShowFeel(TEXT("babel.ShowFeel"), 0, TEXT("Show the feel overlay."));

	struct FFeelPreset
	{
		const TCHAR* Name;
		float HitStop, Buffer, Shake, CameraLag, Cancel, EnemyWindup;
	};

	// Snappy: shorter freezes, longer cancel windows, a quicker camera. Weighty: longer freezes, tighter windows,
	// a heavier camera. Default: what the code ships with.
	const FFeelPreset FeelPresets[] = {
		{ TEXT("Default"), 1.f, -1.f, 1.f, 0.f, 1.f, 1.f },
		{ TEXT("Snappy"), 0.8f, 0.35f, 0.8f, 11.f, 1.25f, 1.f },
		{ TEXT("Weighty"), 1.4f, 0.25f, 1.2f, 6.f, 0.85f, 1.1f },
	};

	TArray<float> FeelHitStopLog;

	FAutoConsoleCommand FeelPresetCommand(TEXT("babel.Feel.Preset"), TEXT("Feel preset: Default, Snappy or Weighty."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			const FString Name = Args.Num() ? Args[0] : FString(TEXT("Default"));
			if (!BabelFeel::ApplyPreset(Name))
			{
				UE_LOG(LogBabel, Warning, TEXT("Unknown feel preset %s (Default, Snappy, Weighty)."), *Name);
			}
		}));

	FAutoConsoleCommand FeelDumpCommand(TEXT("babel.Feel.Dump"), TEXT("Print every feel value."),
		FConsoleCommandDelegate::CreateLambda([]()
		{
			for (const FString& Line : BabelFeel::Describe())
			{
				UE_LOG(LogBabel, Display, TEXT("%s"), *Line);
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs SlowMoCommand(TEXT("babel.SlowMo"), TEXT("Global slow motion (0 or 1 resets)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (!World)
			{
				return;
			}
			const float Rate = Args.Num() ? FCString::Atof(*Args[0]) : 1.f;
			UGameplayStatics::SetGlobalTimeDilation(World, Rate <= 0.f ? 1.f : FMath::Clamp(Rate, 0.02f, 1.f));
		}));
}

float BabelFeel::HitStopScale() { return FMath::Clamp(CVarFeelHitStop.GetValueOnGameThread(), 0.f, 4.f); }

float BabelFeel::InputBuffer(float CharacterDefault)
{
	const float V = CVarFeelBuffer.GetValueOnGameThread();
	return V < 0.f ? CharacterDefault : FMath::Clamp(V, 0.f, 1.f);
}

float BabelFeel::ShakeScale() { return FMath::Clamp(CVarFeelShake.GetValueOnGameThread(), 0.f, 3.f); }

float BabelFeel::CameraLag(float CharacterDefault)
{
	const float V = CVarFeelCameraLag.GetValueOnGameThread();
	return V > 0.f ? V : CharacterDefault;
}

float BabelFeel::CameraDistance(float CharacterDefault)
{
	const float V = CVarFeelCameraDistance.GetValueOnGameThread();
	return V > 0.f ? FMath::Clamp(V, 400.f, 4000.f) : CharacterDefault;
}

float BabelFeel::CameraPitch(float CharacterDefault)
{
	const float V = CVarFeelCameraPitch.GetValueOnGameThread();
	return FMath::IsNearlyZero(V) ? CharacterDefault : FMath::Clamp(V, -85.f, -15.f);
}

float BabelFeel::CancelWindowScale() { return FMath::Clamp(CVarFeelCancel.GetValueOnGameThread(), 0.25f, 3.f); }
float BabelFeel::EnemyWindupScale() { return FMath::Clamp(CVarFeelEnemyWindup.GetValueOnGameThread(), 0.5f, 3.f); }
bool BabelFeel::FitMontages() { return CVarFeelFitMontages.GetValueOnGameThread() != 0; }
bool BabelFeel::ShowOverlay() { return CVarShowFeel.GetValueOnGameThread() != 0; }

bool BabelFeel::ApplyPreset(const FString& Name)
{
	for (const FFeelPreset& P : FeelPresets)
	{
		if (Name.Equals(P.Name, ESearchCase::IgnoreCase))
		{
			CVarFeelHitStop->Set(P.HitStop, ECVF_SetByConsole);
			CVarFeelBuffer->Set(P.Buffer, ECVF_SetByConsole);
			CVarFeelShake->Set(P.Shake, ECVF_SetByConsole);
			CVarFeelCameraLag->Set(P.CameraLag, ECVF_SetByConsole);
			CVarFeelCancel->Set(P.Cancel, ECVF_SetByConsole);
			CVarFeelEnemyWindup->Set(P.EnemyWindup, ECVF_SetByConsole);
			return true;
		}
	}
	return false;
}

TArray<FString> BabelFeel::Describe()
{
	return {
		FString::Printf(TEXT("babel.Feel.HitStop=%.2f"), CVarFeelHitStop.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.InputBuffer=%.2f"), CVarFeelBuffer.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.Shake=%.2f"), CVarFeelShake.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.CameraLag=%.1f"), CVarFeelCameraLag.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.CameraDistance=%.0f"), CVarFeelCameraDistance.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.CameraPitch=%.0f"), CVarFeelCameraPitch.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.CancelWindow=%.2f"), CVarFeelCancel.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.EnemyWindup=%.2f"), CVarFeelEnemyWindup.GetValueOnGameThread()),
		FString::Printf(TEXT("babel.Feel.FitMontages=%d"), CVarFeelFitMontages.GetValueOnGameThread()),
	};
}

void BabelFeel::NoteHitStop(float RealNow)
{
	FeelHitStopLog.Add(RealNow);
}

int32 BabelFeel::HitStopsThisSecond(float RealNow)
{
	FeelHitStopLog.RemoveAll([RealNow](float T) { return RealNow - T > 1.f; });
	return FeelHitStopLog.Num();
}
