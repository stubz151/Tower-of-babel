#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelTelegraphShapes.h"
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
	Nova    // ring around you with a safe hole (instruments)
};

/**
 * A weapon's special move on Q / gamepad Y: a big, committed, cooldown-gated answer to a situation
 * (a crowd, a charger, a turtle). Built from the equipped weapon by the build component.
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

	/** Wind-up can't be interrupted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Art") bool bHyperArmor = false;

	/** Optional animation; assigned from the weapon's anim set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animation") TObjectPtr<UAnimMontage> Montage = nullptr;

	bool IsValid() const { return !Name.IsEmpty(); }
};
