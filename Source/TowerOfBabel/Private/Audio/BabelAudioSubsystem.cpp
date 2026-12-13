#include "Audio/BabelAudioSubsystem.h"

#include "Audio/BabelSynth.h"
#include "Characters/BabelCharacter.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Game/BabelGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWaveProcedural.h"
#include "TowerOfBabel.h"

namespace
{
	constexpr int32 SynthVariations = 4;
	const FBabelSoundCueDef& FallbackDef()
	{
		static const FBabelSoundCueDef Def;
		return Def;
	}
}

void UBabelAudioSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Rng.GenerateNewSeed();
}

void UBabelAudioSubsystem::Deinitialize()
{
	for (UAudioComponent* Stem : MusicStems)
	{
		if (Stem)
		{
			Stem->Stop();
		}
	}
	MusicStems.Reset();
	Super::Deinitialize();
}

bool UBabelAudioSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBabelAudioSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBabelAudioSubsystem, STATGROUP_Tickables);
}

void UBabelAudioSubsystem::SetSoundSet(UBabelSoundSet* InSet)
{
	SoundSet = InSet;
	ResolvedDefs.Reset();
	bMusicStarted = false;
	StartMusic();
}

const FBabelSoundCueDef& UBabelAudioSubsystem::GetDef(EBabelSoundCue Cue)
{
	if (const FBabelSoundCueDef* Found = ResolvedDefs.Find(Cue))
	{
		return *Found;
	}
	FBabelSoundCueDef Def = BabelAudio::DefaultCueDef(Cue);
	if (SoundSet)
	{
		if (const FBabelSoundCueDef* FromSet = SoundSet->Cues.Find(Cue))
		{
			Def = *FromSet;
		}
	}
	return ResolvedDefs.Add(Cue, Def);
}

USoundAttenuation* UBabelAudioSubsystem::GetAttenuation()
{
	if (SoundSet && SoundSet->Attenuation)
	{
		return SoundSet->Attenuation;
	}
	if (!DefaultAttenuation)
	{
		// The camera hangs high over the arena: a wide inner radius so on-screen sounds stay full,
		// fading out over the next 30 m so off-screen fights are heard but not loud.
		DefaultAttenuation = NewObject<USoundAttenuation>(this);
		DefaultAttenuation->Attenuation.bAttenuate = true;
		DefaultAttenuation->Attenuation.bSpatialize = true;
		DefaultAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
		DefaultAttenuation->Attenuation.AttenuationShapeExtents = FVector(1800.f, 0.f, 0.f);
		DefaultAttenuation->Attenuation.FalloffDistance = 3000.f;
	}
	return DefaultAttenuation;
}

USoundBase* UBabelAudioSubsystem::MakeSynthSound(EBabelSoundCue Cue)
{
	const int32 Variation = BabelAudio::PickVariation(SynthVariations, LastVariation.FindRef(Cue), Rng);
	LastVariation.Add(Cue, Variation);
	const int32 Key = static_cast<int32>(Cue) * 16 + Variation;
	TArray<int16>* Pcm = SynthCache.Find(Key);
	if (!Pcm)
	{
		Pcm = &SynthCache.Add(Key, BabelSynth::Render(Cue, Variation + 1));
	}
	if (Pcm->Num() == 0)
	{
		return nullptr;
	}
	// A fresh procedural wave per play: it streams the cached PCM once and is collected afterwards.
	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(BabelSynth::SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = static_cast<float>(Pcm->Num()) / BabelSynth::SampleRate;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm->GetData()), Pcm->Num() * sizeof(int16));
	return Wave;
}

bool UBabelAudioSubsystem::PlayCue(EBabelSoundCue Cue, const FVector& Location, float InIntensity, float PitchScale)
{
	UWorld* World = GetWorld();
	if (!World || Cue == EBabelSoundCue::Count)
	{
		return false;
	}
	const FBabelSoundCueDef& Def = GetDef(Cue);
	const float Now = World->GetRealTimeSeconds();
	TArray<float>& Recent = RecentPlays.FindOrAdd(Cue);
	Recent.RemoveAll([Now, &Def](float T) { return Now - T > FMath::Max(Def.VoiceWindow, Def.MinInterval); });
	if (!BabelAudio::CanPlay(Def, Recent, Now))
	{
		return false;
	}

	USoundBase* Sound = nullptr;
	const bool bSynth = Def.Variations.Num() == 0;
	if (!bSynth)
	{
		const int32 Index = BabelAudio::PickVariation(Def.Variations.Num(), LastVariation.FindRef(Cue), Rng);
		LastVariation.Add(Cue, Index);
		Sound = Def.Variations[Index];
	}
	else if (!SoundSet || SoundSet->bSynthFallback)
	{
		Sound = MakeSynthSound(Cue);
	}
	if (!Sound)
	{
		return false;
	}

	const float Effects = SoundSet ? SoundSet->EffectsVolume : 1.f;
	const float Volume = Def.Volume * FMath::Clamp(InIntensity, 0.f, 2.f) * Effects * MasterVolume;
	float Pitch = Rng.FRandRange(Def.PitchMin, Def.PitchMax) * PitchScale;
	if (InIntensity > 1.f)
	{
		Pitch *= FMath::Lerp(1.f, 0.9f, FMath::Clamp(InIntensity - 1.f, 0.f, 1.f));
	}
	// The synth's procedural waves play at their own rate: pitch would be ignored or glitch, so keep it at 1.
	if (bSynth)
	{
		Pitch = 1.f;
	}

	if (Def.b2D)
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume, Pitch);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, GetAttenuation());
	}
	Recent.Add(Now);

	if (Def.DuckMusic > 0.f)
	{
		DuckMusic(Def.DuckMusic * FMath::Clamp(InIntensity, 0.5f, 1.5f));
	}
	return true;
}

bool UBabelAudioSubsystem::Play(const UObject* WorldContext, EBabelSoundCue Cue, const FVector& Location, float InIntensity, float PitchScale)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	UBabelAudioSubsystem* Audio = World ? World->GetSubsystem<UBabelAudioSubsystem>() : nullptr;
	return Audio && Audio->PlayCue(Cue, Location, InIntensity, PitchScale);
}

void UBabelAudioSubsystem::DuckMusic(float Amount, float Recover)
{
	const float Target = FMath::Clamp(Amount, 0.f, 0.9f);
	if (Target > Duck)
	{
		Duck = Target;
		DuckRecoverRate = Target / FMath::Max(0.05f, Recover);
	}
}

void UBabelAudioSubsystem::StartMusic()
{
	if (bMusicStarted || !SoundSet)
	{
		return;
	}
	const FBabelMusicLayers& M = SoundSet->Music;
	USoundBase* Layers[4] = { M.Calm, M.Combat, M.Danger, M.Rival };
	MusicStems.Reset();
	for (USoundBase* Layer : Layers)
	{
		UAudioComponent* Stem = Layer ? UGameplayStatics::CreateSound2D(this, Layer, 0.f, 1.f, 0.f, nullptr, true, false) : nullptr;
		if (Stem)
		{
			// All stems start together and loop together; mixing them is just volume.
			Stem->bAutoDestroy = false;
			Stem->SetVolumeMultiplier(0.001f);
			Stem->Play();
		}
		MusicStems.Add(Stem);
	}
	bMusicStarted = true;
}

void UBabelAudioSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Real time: hit-stop and perfect-dodge slow-mo don't slow the mix down.
	const UWorld* World = GetWorld();
	const float Dilation = World ? FMath::Max(0.01f, World->GetWorldSettings()->GetEffectiveTimeDilation()) : 1.f;
	const float RealDelta = DeltaTime / Dilation;
	TickMusic(RealDelta);
	TickHeartbeat(RealDelta);
}

void UBabelAudioSubsystem::TickMusic(float DeltaTime)
{
	const UWorld* World = GetWorld();
	const ABabelGameMode* GM = World ? World->GetAuthGameMode<ABabelGameMode>() : nullptr;
	const float Target = GM ? GM->GetCombatIntensity() : 0.f;
	// Rise fast (a fight starts now), fall slowly (the tension lingers after the last kill).
	const float Rate = Target > Intensity ? 1.5f : 0.25f;
	Intensity = FMath::FInterpConstantTo(Intensity, Target, DeltaTime, Rate);

	Duck = FMath::Max(0.f, Duck - DuckRecoverRate * DeltaTime);

	const APawn* Pawn = World ? UGameplayStatics::GetPlayerPawn(World, 0) : nullptr;
	const ABabelCharacter* Player = Cast<ABabelCharacter>(Pawn);
	const float HealthFrac = Player ? Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()) : 1.f;
	const float TargetMuffle = MuffleOverride >= 0.f ? MuffleOverride : FMath::Clamp((0.3f - HealthFrac) / 0.3f, 0.f, 1.f);
	Muffle = FMath::FInterpTo(Muffle, TargetMuffle, DeltaTime, 3.f);

	if (MusicStems.Num() < 4 || !SoundSet)
	{
		return;
	}
	const bool bRival = GM && GM->GetPhase() == EBabelRunPhase::Duel && GM->GetCurrentRival() && MusicStems[3];
	const FVector Layers = BabelAudio::LayerVolumes(Intensity);
	const float Base = SoundSet->MusicVolume * MasterVolume * (1.f - Duck);
	const float Volumes[4] =
	{
		bRival ? 0.f : Layers.X * Base,
		bRival ? 0.f : Layers.Y * Base,
		bRival ? 0.f : Layers.Z * Base,
		bRival ? Base : 0.f
	};
	// Near death the music closes in: a low-pass from 20 kHz down to 900 Hz.
	const float Cutoff = FMath::Lerp(20000.f, 900.f, Muffle);
	for (int32 i = 0; i < 4; ++i)
	{
		if (UAudioComponent* Stem = MusicStems[i])
		{
			Stem->SetVolumeMultiplier(FMath::Max(0.001f, Volumes[i]));
			Stem->SetLowPassFilterEnabled(Muffle > 0.01f);
			Stem->SetLowPassFilterFrequency(Cutoff);
		}
	}
}

void UBabelAudioSubsystem::TickHeartbeat(float DeltaTime)
{
	const UWorld* World = GetWorld();
	const ABabelCharacter* Player = World ? Cast<ABabelCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
	if (!Player || Player->IsDead())
	{
		return;
	}
	const float Interval = BabelAudio::HeartbeatInterval(Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()));
	if (Interval <= 0.f)
	{
		NextHeartbeat = 0.f;
		return;
	}
	NextHeartbeat -= DeltaTime;
	if (NextHeartbeat <= 0.f)
	{
		PlayCue(EBabelSoundCue::Heartbeat, Player->GetActorLocation(), 1.f);
		NextHeartbeat = Interval;
	}
}
