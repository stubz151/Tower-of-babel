#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelTelegraphShapes.h"
#include "Data/BabelItemTypes.h"
#include "BabelEnemyTypes.generated.h"

/**
 * How an enemy attack moves the enemy and where its telegraph goes. Every move is readable first
 * (ground shape + wind-up pose + flash), then lands hard, then leaves a punish window.
 */
UENUM(BlueprintType)
enum class EBabelEnemyMove : uint8
{
	Strike,     // shape at the enemy's feet, facing the target (swipes, cleaves, stomps)
	Charge,     // lane telegraph, then the enemy runs down it, hitting everything it passes
	Leap,       // circle telegraph on the target's spot, the enemy jumps in and slams
	Barrage,    // several circles rain around and on the target, staggered in time
	Nova,       // ring or circle centred on the enemy (step into the hole or out of the edge)
	Projectile, // fires projectiles: a fan, or slow homing orbs
	Blink       // vanishes, reappears behind the target, then a fast cone
};

/** One attack in an enemy's kit. */
USTRUCT(BlueprintType)
struct FBabelEnemyAttackDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack") EBabelEnemyMove Move = EBabelEnemyMove::Strike;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack") FBabelShapeParams Shape;

	/** Seconds the telegraph shows before it lands. The core of fairness: never below 0.45 s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0.3")) float Telegraph = 0.8f;

	/** The enemy keeps turning to track you for this fraction of the telegraph, then commits. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0", ClampMax = "1")) float TrackFraction = 0.5f;

	/** Seconds after the hit before the enemy can act: the punish window. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0")) float Recovery = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Timing", meta = (ClampMin = "0")) float Cooldown = 3.f;

	/** Picked only when the target is between these distances. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI") float MinRange = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI") float MaxRange = 300.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI", meta = (ClampMin = "0")) float Weight = 1.f;

	/** Damage, type, poise, knockback, unblockable... reuses the champion attack struct. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit") FBabelAttack Hit;

	/** Barrage: number of circles. Projectile: number of projectiles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern", meta = (ClampMin = "1")) int32 Count = 1;

	/** Barrage: radius around the target they land in. Projectile: fan spread in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern") float Spread = 0.f;

	/** Barrage: seconds between each circle landing (so you weave through them). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern") float Stagger = 0.15f;

	/** Charge speed or projectile speed, cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern") float Speed = 1600.f;

	/** Projectile: degrees per second it turns toward the target. 0 = straight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern") float HomingRate = 0.f;

	/** Projectile radius, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern") float ProjectileRadius = 22.f;

	/** Can't be interrupted by poise damage while winding up (gold rim on the telegraph). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit") bool bHyperArmor = false;

	/** Leaves a lingering hazard (fire pool) of the same shape for this long. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pattern") float LingerSeconds = 0.f;
};

/** Silhouette parts for the greybox body, so every enemy reads at a glance before art exists. */
UENUM(BlueprintType)
enum class EBabelEnemyBody : uint8
{
	Humanoid, // capsule body + head
	Brute,    // wide box torso, small head
	Floater,  // sphere hovering above the ground with a halo
	Beast,    // long low body
	Totem     // tall cylinder
};

USTRUCT(BlueprintType)
struct FBabelEnemyDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") FText Lore;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") EBabelForce Force = EBabelForce::Neutral;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") FBabelStats Stats;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals") float MaxHealth = 40.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals") float MaxPoise = 30.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals") float Armor = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals") float PoiseDefense = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vitals") float Ward = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement") float MoveSpeed = 330.f;

	/** Preferred distance to the target. Ranged enemies kite to keep it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Movement") float PreferredRange = 220.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") EBabelEnemyBody Body = EBabelEnemyBody::Humanoid;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") float Scale = 1.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Look") FLinearColor Color = FLinearColor(0.4f, 0.3f, 0.25f);

	/** Elites take a wave slot of 2, have a name plate and hyper armor on big moves. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") bool bElite = false;

	/** Wave budget cost. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") int32 Threat = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy") TArray<FBabelEnemyAttackDef> Attacks;
};
