#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelTelegraphShapes.h"
#include "Combat/BabelCastStyle.h"
#include "Combat/BabelComboFields.h"
#include "BabelWeaponArt.generated.h"

class UAnimMontage;

/** How a weapon art delivers its hit. Every kind reuses the telegraph or projectile systems enemies use. */
UENUM(BlueprintType)
enum class EBabelArtKind : uint8
{
	Burst,  // circle around you (greatsword spin, tail sweep)
	Wave,   // lane that races out ahead (maul shockwave)
	Thrust, // short lane with a lunge (spear skewer)
	Volley, // projectile fan (focus, cards, bows, thrown)
	Dash,   // you travel down a lane with i-frames, hitting everything on it (daggers, fists)
	Nova,   // ring around you with a safe hole (instruments)
	Leap,   // arc through the air (untouchable) and slam down where the gold circle showed
	Blink,  // vanish and reappear (behind the target, or ahead), with a burst on arrival
	Warcry, // buff yourself; with a shape and damage it also hits around you
	Zone    // leave ground that keeps hitting enemies inside it (LingerSeconds)
};

/** A timed buff a move puts on its user (war cries, smoke, fortune). Plain data; the character runs it. */
USTRUCT(BlueprintType)
struct FBabelMoveBuff
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") FText Label;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float Duration = 0.f;
	/** Added to every hit you land while it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") int32 FlatDamage = 0;
	/** Added to Armor, Poise and Ward. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float DefenseBonus = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float MoveSpeedScale = 1.f;
	/** Lowers the d20 needed to crit (3 means 17+ crits instead of 20). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") int32 CritThresholdDrop = 0;
	/** Can't be staggered while it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") bool bHyperArmor = false;
	/** Instant on cast. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float HealOnCast = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float StaminaOnCast = 0.f;
	/** A shield that soaks damage before health, for Duration (scaled by the school's stat). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float Shield = 0.f;
	/** Heal this % of the damage you deal while it lasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") float LifestealPct = 0.f;

	bool HasDuration() const { return Duration > 0.f; }
	bool IsSet() const { return HasDuration() || HealOnCast > 0.f || StaminaOnCast > 0.f || Shield > 0.f; }
};

/**
 * A special move: a big, committed, cooldown-gated answer to a situation (a crowd, a charger, a turtle).
 * The weapon's own art on Q / gamepad Y is built from the equipped weapon; learned skills on 1-4 are built
 * from the skill catalog with their rank and rune applied. Both run through the same ability and the same
 * release code, so a skill is nothing more than this struct with different numbers.
 */
USTRUCT(BlueprintType)
struct FBabelWeaponArt
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") EBabelArtKind Kind = EBabelArtKind::Burst;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") FBabelShapeParams Shape;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") FBabelAttack Hit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing") float Windup = 0.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing") float Recovery = 0.5f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing") float Cooldown = 8.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cost") float StaminaCost = 30.f;

	/** Volley: projectile count and fan spread (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley") int32 Count = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley") float Spread = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley") float ProjectileSpeed = 1500.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Volley") float HomingRate = 0.f;

	/** Dash: distance travelled. Thrust: lunge distance. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement") float TravelDistance = 0.f;

	/** Zone: seconds the ground keeps hitting (every half second). Any area move can leave burning ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Area") float LingerSeconds = 0.f;

	/** The combo field this move's lingering ground holds (None: worked out from the hit, or Light if it heals). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Area") EBabelComboField Field = EBabelComboField::None;

	/** Glyphs: seconds the area waits on the floor before it goes off by itself (0 = lands as normal). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Area") float ArmSeconds = 0.f;

	/** Leap: seconds in the air. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement") float AirTime = 0.45f;

	/** Leap, Zone: centre the area on the target (up to TravelDistance away) rather than on yourself. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Area") bool bPlaceAtTarget = false;

	/** Put on yourself when the move releases. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Buff") FBabelMoveBuff Buff;

	/** Area moves: rewards per enemy caught. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Per hit") float HealPerHit = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Per hit") float StaminaPerHit = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Per hit") float CooldownRefundPerHit = 0.f;

	/** The move goes off a second time, weaker, a moment later (aftershocks, echoes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Echo") bool bEcho = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Echo") float EchoDelay = 0.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Echo") float EchoDamageScale = 0.5f;

	// ---- MOBA verbs (Combat/BabelAbilityKit) ----
	/** Charges banked (2-4); 0 or 1 is a plain cooldown. Each charge recharges in Cooldown seconds, one at a time. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit", meta = (ClampMin = "0", ClampMax = "4")) int32 Charges = 0;
	/** Times the move can come out again after the first cast, within RecastWindow. The cooldown starts after the last. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit", meta = (ClampMin = "0", ClampMax = "3")) int32 Recasts = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit") float RecastWindow = 3.5f;
	/** The last recast stuns for this long (the payoff of a three-part move). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit") float FinalRecastStun = 0.f;
	/** The last recast hits this much harder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit") float FinalRecastScale = 1.f;

	/** Wind-up can't be interrupted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") bool bHyperArmor = false;

	/** The body language of the cast (Auto: picked from the kind and the weapon family). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") EBabelCastStyle CastStyle = EBabelCastStyle::Auto;

	/** Optional animation; assigned from the weapon's anim set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimMontage> Montage = nullptr;

	bool IsValid() const { return !Name.IsEmpty(); }

	/** True for kinds that put a telegraph area on the ground (and so can report how many they caught). */
	bool UsesArea() const { return Kind != EBabelArtKind::Volley && (Kind != EBabelArtKind::Warcry || Hit.BaseDamage > 0 || Hit.DiceCount > 0); }

	/** How far away this move can reach a target, for AI and aim assist. */
	float Reach() const;
};
