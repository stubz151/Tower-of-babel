// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "BabelComboFields.generated.h"

class ABabelTelegraphActor;
class UWorld;
struct FBabelWeaponArt;
enum class EBabelArtKind : uint8;

/**
 * Combo fields: ground that changes the next spell cast through it.
 *
 * Any lingering area (a burning patch, a frost glyph, a storm zone, a healing circle) is a field with an element.
 * A move fired from inside a field (or landing in one) is a finisher, and the pair makes something new: a leap into
 * fire comes down as a comet, a volley through frost throws hail, a burst inside a healing circle becomes a
 * sanctuary. Fields are laid by one move and cashed by another, so a two-skill bar already has a rotation in it,
 * and two builds that share a field element play nothing alike.
 *
 * Enemies use the same rules: their lingering ground is a field, and an enemy attacking out of its own team's field
 * picks up its element. A player Burst finisher inside an enemy field unmakes it.
 *
 * Original design. The table lives in Resolve so it is unit tested without a world.
 */
UENUM(BlueprintType)
enum class EBabelComboField : uint8
{
	None,
	Fire,   // burn, ash words
	Frost,  // chill, hush words
	Storm,  // gale words, mystical damage
	Shadow, // sunder
	Light,  // healing ground
	Venom   // bleed
};

UENUM(BlueprintType)
enum class EBabelComboFinisher : uint8
{
	None,
	Burst,      // bursts, novas, war cries with an area: fire from the middle of the field
	Leap,       // leaps, blinks, dashes, thrusts: arrive in (or pass out of) the field
	Projectile, // volleys: shoot through the field
	Sweep       // waves: a lane that starts in the field
};

/** What a finisher becomes in a field. Plain data; the character applies it. */
struct TOWEROFBABEL_API FBabelComboResult
{
	FString Name;
	EBabelComboField Field = EBabelComboField::None;
	EBabelComboFinisher Finisher = EBabelComboFinisher::None;

	/** Added to the move's hit (replaces a weaker status on it). */
	FBabelStatusApplication AddStatus;
	float DamageScale = 1.f;
	float KnockbackScale = 1.f;
	/** A second circle at the landing point, this wide, for half damage (0 = none). */
	float ExtraBurstRadius = 0.f;

	/** On the caster. */
	float BuffDuration = 0.f;
	int32 BuffFlatDamage = 0;
	float BuffDefense = 0.f;
	float BuffMoveSpeed = 1.f;
	int32 BuffCritDrop = 0;
	float BuffShield = 0.f;
	float BuffLifestealPct = 0.f;
	/** Healed now, as a fraction of max health. */
	float HealFraction = 0.f;

	bool IsValid() const { return Field != EBabelComboField::None && Finisher != EBabelComboFinisher::None; }
	bool HasBuff() const { return BuffDuration > 0.f || BuffShield > 0.f; }
};

namespace BabelCombo
{
	/** Seconds between two combos from the same character (one field can't be cashed by a flurry). */
	constexpr float Cooldown = 0.4f;

	/** The finisher a move kind is. Zones, warcries without an area and others are None. */
	TOWEROFBABEL_API EBabelComboFinisher FinisherFor(EBabelArtKind Kind, bool bHasArea);

	/** The field a lingering hit leaves: its status, else its spell element, else mystical damage. bHealing wins. */
	TOWEROFBABEL_API EBabelComboField FieldFromHit(const FBabelAttack& Hit, bool bHealing = false);

	/** The 6 x 4 table. Always valid for a real field and finisher. */
	TOWEROFBABEL_API FBabelComboResult Resolve(EBabelComboField Field, EBabelComboFinisher Finisher);

	/** The field a move's lingering ground holds (None if it doesn't linger): the move's own Field, else Light for
	 *  ground that heals, else what the hit says. FireMoveHit and the cards use the same rule. */
	TOWEROFBABEL_API EBabelComboField FieldForMove(const FBabelWeaponArt& Move);

	/** The finisher a move is (None for zones and plain war cries). */
	TOWEROFBABEL_API EBabelComboFinisher FinisherForMove(const FBabelWeaponArt& Move);

	/** "lays a fire field", "leap finisher", "lays frost, burst finisher", or empty. */
	TOWEROFBABEL_API FString DescribeMoveRole(const FBabelWeaponArt& Move);

	/** The combo two moves make together, either way round ("Comet"), or empty if they don't pair. */
	TOWEROFBABEL_API FString PairName(const FBabelWeaponArt& A, const FBabelWeaponArt& B);

	/** A dash out of your own field: a short step named for its element (buff only, no hit). */
	TOWEROFBABEL_API FBabelComboResult ResolveStep(EBabelComboField Field);
	/** Seconds between two element steps. */
	constexpr float StepCooldown = 2.f;

	/** What an enemy picks up by attacking from inside its own team's field: the field's status. */
	TOWEROFBABEL_API FBabelStatusApplication EnemyInfusion(EBabelComboField Field);

	TOWEROFBABEL_API FString FieldName(EBabelComboField Field);
	TOWEROFBABEL_API FLinearColor FieldColor(EBabelComboField Field);

	/**
	 * The lingering field under Location, if any. bOwnTeam: only fields laid by Team (or by the floor itself);
	 * otherwise only fields laid by anyone else. Newest field wins where two overlap.
	 */
	TOWEROFBABEL_API ABabelTelegraphActor* FindField(const UWorld* World, const FVector& Location, int32 Team, bool bOwnTeam);
}
