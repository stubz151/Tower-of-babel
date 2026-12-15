#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelCastStyle.h"

/**
 * Disciplines: the martial path a champion learns at the shrines, whatever weapon is in their hands. The fantasy is
 * the wandering fist-fighter of dark isometric ARPGs: every third blow of a chain is a signature strike, a breath
 * builds as you fight, and you spend it on techniques that move faster than the eye.
 *
 *  - Breath (0-100). Landed swings fill it, finishers fill it more, a perfect dodge or a parry fills it a lot.
 *    It drains when you stop fighting. It is the only thing techniques cost.
 *  - Form (one at a time, rank 1-3): rewrites the LAST hit of your light chain into a signature finisher.
 *  - Technique (one at a time, rank 1-3): spend Breath with LIGHT WHILE HOLDING BLOCK. "From guard, strike."
 *  - Vow (one at a time): a standing promise that changes how Breath plays.
 *
 * All names and designs are the Tower's own. Plain enums and functions so the rules test without a world.
 */
enum class EBabelForm : uint8
{
	None,
	Riverhand,   // the finisher flows on: it glides to the next enemy and strikes again
	Bellpalm,    // the finisher rings: a crushing wave rolls out from the one you hit
	KestrelKnee, // the finisher is a flying knee that closes the gap and hands a dash back
	Emberstep,   // the finisher sets them alight, and the fire jumps to whoever stands close
	Count
};

enum class EBabelTechnique : uint8
{
	None,
	HundredStrides, // blink between enemies, two strikes each, untouchable while you do
	TollingPalm,    // mark a body; it remembers the damage it takes and rings it back out
	StillMountain,  // a counter stance: the next blow is turned aside and answered
	FallingLantern, // leap and come down as a pillar of light
	Count
};

enum class EBabelVow : uint8
{
	None,
	LongRoad, // faster on your feet, faster still with breath in you
	Unmoved,  // take less damage, much less at full breath
	Coal,     // with half your breath or more, every light blow burns
	OpenEye,  // breath comes quicker and techniques cost less
	Count
};

struct FBabelFormDef
{
	EBabelForm Form = EBabelForm::None;
	FName Id;
	FText Name;
	/** {0}: a number that grows with rank (see FormValue). */
	FText Description;
	FLinearColor Color = FLinearColor::White;
};

struct FBabelTechniqueDef
{
	EBabelTechnique Technique = EBabelTechnique::None;
	FName Id;
	FText Name;
	FText Description;
	/** Breath it costs before Open Eye. */
	float Cost = 50.f;
	FLinearColor Color = FLinearColor::White;
};

struct FBabelVowDef
{
	EBabelVow Vow = EBabelVow::None;
	FName Id;
	FText Name;
	FText Description;
	FLinearColor Color = FLinearColor::White;
};

/** How a landed swing feeds breath. */
struct FBabelBreathGain
{
	int32 TargetsHit = 0;
	bool bFinisher = false;
	bool bHeavy = false;
	bool bKilled = false;
};

/** A discipline's learned state (what the shrines gave you). */
struct TOWEROFBABEL_API FBabelDisciplineLoadout
{
	EBabelForm Form = EBabelForm::None;
	int32 FormRank = 0;
	EBabelTechnique Technique = EBabelTechnique::None;
	int32 TechniqueRank = 0;
	EBabelVow Vow = EBabelVow::None;

	bool HasAny() const { return Form != EBabelForm::None || Technique != EBabelTechnique::None || Vow != EBabelVow::None; }

	/** Learn a form: rank it up if it's the one you have (max 3), else replace yours at rank 1. */
	void LearnForm(EBabelForm InForm);
	void LearnTechnique(EBabelTechnique InTechnique);
	void TakeVow(EBabelVow InVow) { Vow = InVow; }
};

namespace BabelDiscipline
{
	constexpr float MaxBreath = 100.f;
	constexpr int32 MaxRank = 3;
	/** Seconds without landing or taking a blow before breath starts to drain. */
	constexpr float CalmDelay = 4.f;
	constexpr float CalmDrainPerSecond = 8.f;
	constexpr float PerfectDodgeBreath = 25.f;
	constexpr float ParryBreath = 30.f;
	/** The breath at which Long Road, Unmoved and Coal wake up. */
	constexpr float VowThreshold = 50.f;

	TOWEROFBABEL_API const TArray<FBabelFormDef>& Forms();
	TOWEROFBABEL_API const TArray<FBabelTechniqueDef>& Techniques();
	TOWEROFBABEL_API const TArray<FBabelVowDef>& Vows();

	TOWEROFBABEL_API const FBabelFormDef* Find(EBabelForm Form);
	TOWEROFBABEL_API const FBabelTechniqueDef* Find(EBabelTechnique Technique);
	TOWEROFBABEL_API const FBabelVowDef* Find(EBabelVow Vow);

	/** Breath a landed swing gives (before the vow): 6 a swing, +2 per extra body (up to 4), finisher x2, heavy +2, kill +5. */
	TOWEROFBABEL_API float BreathFor(const FBabelBreathGain& Gain);
	/** Open Eye: x1.5 breath. */
	TOWEROFBABEL_API float BreathScale(EBabelVow Vow);
	/** Open Eye: techniques cost 10 less. */
	TOWEROFBABEL_API float TechniqueCost(EBabelTechnique Technique, EBabelVow Vow);

	/** Long Road: +10% walk speed, +20% at half breath or more. */
	TOWEROFBABEL_API float WalkScale(EBabelVow Vow, float Breath);
	/** Unmoved: x0.88 incoming damage, x0.75 at full breath. */
	TOWEROFBABEL_API float IncomingScale(EBabelVow Vow, float Breath);
	/** Coal: light blows apply this many Burn stacks (0 below half breath). */
	TOWEROFBABEL_API int32 CoalStacks(EBabelVow Vow, float Breath, bool bLightSwing);

	// ---- Form numbers by rank ----
	/** Riverhand: extra bodies the finisher flows to. 1 / 2 / 3. */
	TOWEROFBABEL_API int32 RiverhandJumps(int32 Rank);
	/** Bellpalm: wave radius. 260 / 300 / 340 cm. */
	TOWEROFBABEL_API float BellpalmRadius(int32 Rank);
	/** Bellpalm: wave damage as a share of the finisher. 50% / 65% / 80%. */
	TOWEROFBABEL_API float BellpalmShare(int32 Rank);
	/** Kestrel Knee: how far the knee carries. 320 / 380 / 440 cm. */
	TOWEROFBABEL_API float KestrelReach(int32 Rank);
	/** Kestrel Knee: dashes handed back on a hit. 1 / 1 / 2. */
	TOWEROFBABEL_API int32 KestrelDashRefund(int32 Rank);
	/** Emberstep: burn stacks on the finisher. 2 / 3 / 4. */
	TOWEROFBABEL_API int32 EmberstepStacks(int32 Rank);
	/** Emberstep: radius the fire jumps. 220 / 260 / 300 cm. */
	TOWEROFBABEL_API float EmberstepSpread(int32 Rank);

	/** The one number a form's description shows at a rank. */
	TOWEROFBABEL_API FString FormValue(EBabelForm Form, int32 Rank);
	TOWEROFBABEL_API FString TechniqueValue(EBabelTechnique Technique, int32 Rank);
	TOWEROFBABEL_API FString DescribeForm(EBabelForm Form, int32 Rank);
	TOWEROFBABEL_API FString DescribeTechnique(EBabelTechnique Technique, int32 Rank);

	// ---- Technique numbers by rank ----
	/** Hundred Strides: bodies visited. 4 / 5 / 6. */
	TOWEROFBABEL_API int32 StridesTargets(int32 Rank);
	/** Hundred Strides: each strike as a share of your first light hit. 60% / 70% / 80%. */
	TOWEROFBABEL_API float StridesShare(int32 Rank);
	/** Tolling Palm: share of the damage the mark stores. 30% / 40% / 50%. */
	TOWEROFBABEL_API float TollShare(int32 Rank);
	constexpr float TollSeconds = 4.f;
	constexpr float TollKillBreath = 30.f;
	/** Still Mountain: how long the stance holds. 0.9 / 1.0 / 1.1 s. */
	TOWEROFBABEL_API float StillSeconds(int32 Rank);
	/** Still Mountain at rank 3 turns even area slams aside. */
	TOWEROFBABEL_API bool StillTurnsSlams(int32 Rank);
	/** Falling Lantern: pillar radius. 260 / 300 / 340 cm. */
	TOWEROFBABEL_API float LanternRadius(int32 Rank);
	constexpr float LanternFlightSeconds = 0.45f;
	constexpr float LanternMaxReach = 600.f;
	constexpr float StridesStepSeconds = 0.11f;
	constexpr float StridesReach = 700.f;

	/**
	 * Rewrite a light swing into this form's finisher. Every form keeps the weapon's dice and stat so the finisher
	 * grows with the build; each changes the shape:
	 *  Riverhand: three quick strikes in one swing, each a little lighter.
	 *  Bellpalm: crushing, a heavier stagger.
	 *  Kestrel Knee: a long magnetised lunge, a big poise hit.
	 *  Emberstep: sure burn.
	 */
	TOWEROFBABEL_API void ShapeFinisher(FBabelAttack& Attack, EBabelForm Form, int32 Rank);

	/** The hits techniques and forms throw, built from the champion's first light swing so they scale with the weapon. */
	TOWEROFBABEL_API FBabelAttack MakeStrideStrike(const FBabelAttack& Base, int32 Rank);
	TOWEROFBABEL_API FBabelAttack MakePalm(const FBabelAttack& Base);
	TOWEROFBABEL_API FBabelAttack MakeToll(int32 Stored);
	TOWEROFBABEL_API FBabelAttack MakeCounter(const FBabelAttack& Base);
	TOWEROFBABEL_API FBabelAttack MakeLantern(const FBabelAttack& Base, int32 Rank);
	TOWEROFBABEL_API FBabelAttack MakeBellWave(const FBabelAttack& Finisher, int32 Rank);
	TOWEROFBABEL_API FBabelAttack MakeRiverStrike(const FBabelAttack& Base);

	/** The body while a technique runs (Alpha 0..1 through it): a low open-palm guard, a tucked leap, a long reach. */
	TOWEROFBABEL_API FBabelCastPose TechniquePose(EBabelTechnique Technique, float Alpha);

	// ---- Shrine options: "Form.Riverhand", "Tech.HundredStrides", "Vow.LongRoad" ----
	TOWEROFBABEL_API FName FormOption(EBabelForm Form);
	TOWEROFBABEL_API FName TechniqueOption(EBabelTechnique Technique);
	TOWEROFBABEL_API FName VowOption(EBabelVow Vow);
	/** True if the option is a discipline option; fills whichever of the three it names. */
	TOWEROFBABEL_API bool ParseOption(FName Option, EBabelForm& OutForm, EBabelTechnique& OutTechnique, EBabelVow& OutVow);
	/** Apply a shrine option to a loadout. False if it isn't one. */
	TOWEROFBABEL_API bool ApplyOption(FBabelDisciplineLoadout& Loadout, FName Option);

	/**
	 * What a shrine offers. First visit (nothing learned): two forms and two techniques, so the first pick is
	 * already a build. After that: a rank for what you have (if below 3), a vow if you have none (or a different
	 * one), and different forms or techniques to swap to, shuffled, Count in all, never the same option twice.
	 */
	TOWEROFBABEL_API TArray<FName> RollOptions(const FBabelDisciplineLoadout& Loadout, int32 Count, FRandomStream& Rng);
}
