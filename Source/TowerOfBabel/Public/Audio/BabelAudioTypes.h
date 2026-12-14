#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelAudioTypes.generated.h"

class USoundBase;

/**
 * Every sound the game makes, by meaning rather than by file. Code asks for a cue; the sound set decides
 * what plays. Without a sound set the built-in synth (BabelSynth) plays a placeholder, so the demo is
 * never silent and every cue is audible while real assets are made.
 */
UENUM(BlueprintType)
enum class EBabelSoundCue : uint8
{
	// Movement
	Footstep,
	FootstepHeavy,   // brutes, golems, armored champions
	Land,
	DodgeRoll,
	DodgeStep,       // sidestep / backstep: lighter cloth swish
	SprintStart,

	// Swings and casts
	SwingLight,
	SwingHeavy,
	WindupHeavy,     // a creak and breath as a heavy coils: it's a cue to dodge or punish
	SkillCast,
	BuffCast,
	ProjectileFire,

	// Impacts (picked by damage type)
	HitPhysical,
	HitCrushing,
	HitMystical,
	CritSting,       // layered on top of the impact
	Block,
	Parry,
	GuardBreak,
	Stagger,
	PerfectDodge,
	PlayerHurt,      // layered when the player is hit
	EnemyDeath,
	Explosion,

	// Telegraphs: each danger level sounds different, so you can hear what you can't see
	TelegraphDanger,
	TelegraphUnblockable,
	SpawnRise,

	// Run and UI
	WaveStart,
	WaveClear,
	RewardPick,
	DiceRoll,
	Heartbeat,       // low health
	// Enemy attacks: every move has a voice, so you can hear what's coming from off screen
	EnemyGrowl,      // a wind-up starts: throat and chest, pitched by body size
	TelegraphNow,    // the last fifth of a wind-up: "it goes now"
	ChargeRumble,    // a charge sets off down its lane
	LeapWhoosh,      // a leap leaves the ground
	GroundSlam,      // a leap lands, a nova or cross bursts
	VortexPull,      // the pull of a vortex: rising suction
	BlinkOut,        // vanishing
	BlinkIn,         // reappearing behind you
	SummonChant,     // calling help out of the floor
	ExhaustedBreath, // a heavy recovery: the punish window has a sound
	// Bosses
	BossDescend,
	BossRoar,        // a phase change
	// Floors and the run
	DecreeToll,      // the Architect speaks a decree
	EmberIgnite,     // a fire pool rises
	BeamCharge,      // a light beam fills
	RootsCreak,      // vines about to root you
	GoldCoins,
	LevelUp,
	ShopBuy,
	StairStep,       // taking a stair between floors
	VoiceMurmur,     // under a champion's line, until voice acting exists
	MenuMove,
	Count UMETA(Hidden)
};

/** How one cue plays: variations, randomisation and how much of it may stack. */
USTRUCT(BlueprintType)
struct FBabelSoundCueDef
{
	GENERATED_BODY()

	/** Played at random, never the same one twice in a row. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TArray<TObjectPtr<USoundBase>> Variations;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float Volume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	float PitchMin = 0.94f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	float PitchMax = 1.06f;

	/** The same cue can't retrigger faster than this (ten footsteps in one frame are one footstep). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float MinInterval = 0.03f;

	/** At most this many of the cue in flight within VoiceWindow seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "1"))
	int32 MaxVoices = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0"))
	float VoiceWindow = 0.25f;

	/** 2D (UI, stingers) instead of placed in the world. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	bool b2D = false;

	/** Ducks the music by this much (0..1) for a moment: big impacts, parries, perfect dodges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0", ClampMax = "1"))
	float DuckMusic = 0.f;
};

/** Looping music stems, all the same length and tempo, played in sync and mixed by combat intensity. */
USTRUCT(BlueprintType)
struct FBabelMusicLayers
{
	GENERATED_BODY()

	/** Ambient bed between fights: kiln roar, distant chant. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music") TObjectPtr<USoundBase> Calm;
	/** Drums and low strings: any fight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music") TObjectPtr<USoundBase> Combat;
	/** Brass and choir on top: a full field or low health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music") TObjectPtr<USoundBase> Danger;
	/** The rival's theme replaces the rest during a duel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music") TObjectPtr<USoundBase> Rival;
};

/** The game's sound palette. Make one data asset of this, fill what you have; empty cues fall back to the synth. */
UCLASS(BlueprintType)
class TOWEROFBABEL_API UBabelSoundSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UBabelSoundSet();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues")
	TMap<EBabelSoundCue, FBabelSoundCueDef> Cues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Music")
	FBabelMusicLayers Music;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix", meta = (ClampMin = "0"))
	float MusicVolume = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix", meta = (ClampMin = "0"))
	float EffectsVolume = 1.f;

	/** Play the synth for cues with no assets. Turn off when the set is complete. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	bool bSynthFallback = true;

	/** Optional attenuation for world sounds. Without one, a default isometric falloff is used. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<class USoundAttenuation> Attenuation;
};

/** Pure audio rules, testable without an audio device. */
namespace BabelAudio
{
	/** Default tuning for a cue when the set doesn't override it (volumes, voice limits, ducking). */
	TOWEROFBABEL_API FBabelSoundCueDef DefaultCueDef(EBabelSoundCue Cue);

	TOWEROFBABEL_API FString CueName(EBabelSoundCue Cue);

	/** The impact cue for a damage type. */
	TOWEROFBABEL_API EBabelSoundCue ImpactCue(EBabelDamageType Type);

	/** A variation index in [0, Count) that isn't LastIndex (when Count > 1). */
	TOWEROFBABEL_API int32 PickVariation(int32 Count, int32 LastIndex, FRandomStream& Rng);

	/** True if a cue may play now, given its recent play times (seconds, oldest first). */
	TOWEROFBABEL_API bool CanPlay(const FBabelSoundCueDef& Def, const TArray<float>& RecentTimes, float Now);

	/**
	 * 0..1 combat intensity for the music. Encounter: field threat against the cap, plus danger from low health.
	 * Duel: high and steady. Nothing going on: 0.
	 */
	TOWEROFBABEL_API float CombatIntensity(bool bInEncounter, bool bInDuel, int32 FieldThreat, int32 FieldCap, float PlayerHealthFraction);

	/** Volumes for the Calm, Combat and Danger stems at an intensity (X, Y, Z). Equal-power so the sum never dips. */
	TOWEROFBABEL_API FVector LayerVolumes(float Intensity);

	/** Loudness of an impact by how hard it was: heavier and bigger hits are louder and lower. Returns (volume, pitch). */
	TOWEROFBABEL_API FVector2D ImpactShape(float Damage, bool bHeavy, bool bCrit);

	/** Seconds between heartbeats at a health fraction; 0 = no heartbeat (above 30%). Faster as it drops. */
	TOWEROFBABEL_API float HeartbeatInterval(float HealthFraction);

	/** Stride length, cm, at a ground speed: footsteps per distance, so they match the legs at any speed. */
	TOWEROFBABEL_API float StrideLength(float Speed, float BodyScale);
}
