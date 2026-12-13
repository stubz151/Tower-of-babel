#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Audio/BabelAudioTypes.h"
#include "BabelAudioSubsystem.generated.h"

class UAudioComponent;
class USoundAttenuation;

/**
 * One place every sound goes through. It turns cues into sounds (from the sound set, or the synth),
 * randomises pitch and variation, limits voices so twenty footsteps don't become a roar, ducks the music
 * under big moments, mixes the music stems by combat intensity, muffles the mix when you're nearly dead,
 * and plays the low-health heartbeat.
 */
UCLASS()
class TOWEROFBABEL_API UBabelAudioSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	void SetSoundSet(UBabelSoundSet* InSet);

	/**
	 * Play a cue at a world location (ignored for 2D cues). Intensity scales volume (and lowers pitch a touch
	 * when above 1: bigger is deeper). Returns false if voice limiting skipped it.
	 */
	bool PlayCue(EBabelSoundCue Cue, const FVector& Location, float Intensity = 1.f, float PitchScale = 1.f);

	/** Convenience: finds the world's subsystem. Safe to call with anything that has a world. */
	static bool Play(const UObject* WorldContext, EBabelSoundCue Cue, const FVector& Location, float Intensity = 1.f, float PitchScale = 1.f);

	/** Dip the music by Amount (0..1), recovering over Recover seconds. Stacks by taking the deeper duck. */
	void DuckMusic(float Amount, float Recover = 0.6f);

	/** Muffle everything (low-pass on music) by 0..1. Driven by health automatically; exposed for cutscenes. */
	void SetMuffle(float Amount) { MuffleOverride = Amount; }

	float GetIntensity() const { return Intensity; }

	UPROPERTY(EditAnywhere, Category = "Babel|Audio")
	float MasterVolume = 1.f;

private:
	const FBabelSoundCueDef& GetDef(EBabelSoundCue Cue);
	USoundBase* MakeSynthSound(EBabelSoundCue Cue);
	USoundAttenuation* GetAttenuation();
	void StartMusic();
	void TickMusic(float DeltaTime);
	void TickHeartbeat(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<UBabelSoundSet> SoundSet;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> DefaultAttenuation;

	/** Calm, Combat, Danger, Rival. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> MusicStems;

	/** Merged tuning per cue: the set's def if it has one, else the default. */
	TMap<EBabelSoundCue, FBabelSoundCueDef> ResolvedDefs;
	/** Recent play times per cue (for voice limiting). */
	TMap<EBabelSoundCue, TArray<float>> RecentPlays;
	TMap<EBabelSoundCue, int32> LastVariation;
	/** Rendered synth PCM per cue, a few variations each. */
	TMap<int32, TArray<int16>> SynthCache;

	FRandomStream Rng;
	float Intensity = 0.f;
	float Duck = 0.f;
	float DuckRecoverRate = 1.f;
	float MuffleOverride = -1.f;
	float Muffle = 0.f;
	float NextHeartbeat = 0.f;
	bool bMusicStarted = false;
};
