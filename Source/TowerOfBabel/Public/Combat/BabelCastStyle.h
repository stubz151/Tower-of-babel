#pragma once

#include "CoreMinimal.h"
#include "BabelCastStyle.generated.h"

enum class EBabelArtKind : uint8;
enum class EBabelWeaponFamily : uint8;

/**
 * The body language of a cast. Every ability has one, so every ability reads differently even before
 * real montages exist: a slam coils low and drives down, a throw winds the arm back, a channel plants the
 * feet and raises both hands, a blink pulls the body small before it vanishes.
 *
 * The style picks (in order): a montage from the anim set's CastByStyle map, else a pose the anim
 * instance exposes as plain floats for the AnimBP to blend, else the procedural rig on greybox bodies.
 */
UENUM(BlueprintType)
enum class EBabelCastStyle : uint8
{
	Auto,       // derive from the move's kind and the weapon family
	Overhead,   // weapon high over the head, then a downward chop (leaps, executions)
	Slam,       // crouch, both hands drive into the floor (bursts, shockwaves)
	Sweep,      // twist the torso back, then a wide horizontal arc (spins, cleaves)
	Thrust,     // drop the hips and spear forward (lunges, lanes)
	Throw,      // arm cocks back over the shoulder and whips through (knives, dice, cards)
	Draw,       // bow drawn to the cheek, release (archery)
	Point,      // the focus hand extends and recoils (bolts, lances)
	Channel,    // feet planted, both hands rise, held (novas, zones, glyphs)
	Roar,       // chest out, arms wide, head back (war cries, buffs)
	Stomp,      // knee high, foot crashes down (tremors, rings at your feet)
	Vanish,     // body pulls in small and low before it disappears (blinks)
	Charge,     // shoulder down, lean hard into the run (dashes, stampedes)
	// ---- Spell bodies (see Magic/BabelSpells) ----
	Conjure,    // hands cup at the chest and gather, then shove the gathered word outward (novas, prisons)
	Utter,      // head back, chest fills, the word is flung from the mouth with a hand cast after it (lances, winds)
	Inscribe,   // drop to a knee, the hand writes across the floor and slaps the glyph down (glyphs, fields)
	Offering    // the off hand opens a cut, the arm lifts high, the blood is thrown down (Bloodcaller rites)
};

/** Where a cast is in its life, for the AnimBP's state machine. */
UENUM(BlueprintType)
enum class EBabelCastPhase : uint8
{
	None,
	Windup,   // anticipation: the pose builds
	Release,  // the hit: snap through
	Recover   // follow-through settles back
};

/**
 * A cast pose as a handful of normalised channels. The AnimBP blends additive poses by these; the
 * procedural rig turns them into tilt, crouch and stretch. All are roughly -1..1 (0 = neutral).
 */
USTRUCT(BlueprintType)
struct TOWEROFBABEL_API FBabelCastPose
{
	GENERATED_BODY()

	/** + lean forward over the hips, - lean back. */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float Lean = 0.f;
	/** + twist the chest to the weapon side (wind back), - twist through. */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float Twist = 0.f;
	/** 0..1 knees bent, hips low. */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float Crouch = 0.f;
	/** 0..1 lead arm raised (0 at the side, 1 straight up). */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float ArmRaise = 0.f;
	/** 0..1 lead arm extended toward the target. */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float Reach = 0.f;
	/** 0..1 both hands working (two-handed slams, channels, roars). */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float BothHands = 0.f;
	/** + body taller and stretched, - squashed. */
	UPROPERTY(BlueprintReadOnly, Category = "Cast") float Stretch = 0.f;

	FBabelCastPose Scaled(float S) const;
	static FBabelCastPose Lerp(const FBabelCastPose& A, const FBabelCastPose& B, float Alpha);
};

namespace BabelCast
{
	/** The style a move of this kind uses with this weapon family when it doesn't name one. */
	TOWEROFBABEL_API EBabelCastStyle DefaultStyle(EBabelArtKind Kind, EBabelWeaponFamily Family);

	/** Explicit beats Auto. */
	TOWEROFBABEL_API EBabelCastStyle Resolve(EBabelCastStyle Explicit, EBabelArtKind Kind, EBabelWeaponFamily Family);

	/** The fully wound-up pose (end of windup) and the fully released pose (the hit frame) for a style. */
	TOWEROFBABEL_API FBabelCastPose WindupPose(EBabelCastStyle Style);
	TOWEROFBABEL_API FBabelCastPose ReleasePose(EBabelCastStyle Style);

	/**
	 * The pose at a moment of the cast. Elapsed is seconds since the cast began; the windup builds with an
	 * ease-in (slow start, fast finish: anticipation), the release snaps through in ReleaseTime with an
	 * overshoot, and the recovery eases back to neutral.
	 */
	TOWEROFBABEL_API FBabelCastPose Evaluate(EBabelCastStyle Style, float Elapsed, float Windup, float Recovery, EBabelCastPhase& OutPhase);

	/** Seconds the release snap takes. */
	constexpr float ReleaseTime = 0.09f;

	TOWEROFBABEL_API FString StyleName(EBabelCastStyle Style);
}
