#pragma once

#include "CoreMinimal.h"
#include "Combat/BabelCombatTypes.h"

/**
 * Every enemy has one signature rule, the way every foe in a good action roguelite asks one question of you: the
 * Brute's front plate says "get behind me", the Halo Warden says "kill me first", the Shade says "wait for my
 * solid beat", the Slag Golem says "bring a hammer". Traits are about how you approach a body, never about more
 * things on screen: no trait fires projectiles, and the two death effects are single telegraphed shapes.
 *
 * The damage rules are pure (DamageTakenScale), so they're tested; the enemy character runs the timers.
 */
enum class EBabelEnemyTrait : uint8
{
	None,
	Packbound,      // Kiln Thrall: tougher next to other thralls. Split the pack.
	Skittish,       // Brick Hurler: hops back when hit. Corner it.
	FrontPlate,     // Kiln Brute: half damage from the front, more from behind. Get around it.
	Retaliate,      // Choir Lancer: three hits fast and it answers with hyper armor and a ready attack. Hit and step out.
	AegisHalo,      // Halo Warden: enemies near it take less damage. Kill it first.
	FragileUpClose, // Seraph Archer: takes much more damage up close. Close the gap.
	Volatile,       // Ember Imp: bursts where it dies after a beat. Kill it away from you.
	Armored,        // Brimstone Hulk: reduced damage until its poise breaks once, then cracked for good. Break it.
	Bloodlust,      // Chain Fiend: heals when it lands a hit. Don't trade.
	Incorporeal,    // Ancestor Shade: drifts in and out of phase; phased, it barely takes damage. Wait for the beat.
	WispShield,     // Wisp Mother: the first hit every few seconds is absorbed. Pop it, then commit.
	DeepRoots,      // Root Totem: never moves when hit, and regrows if left alone. Keep pressure on.
	SlagSkin,       // Slag Golem: shrugs off cuts, cracks under crushing. Bring a hammer.
	Taskmaster,     // Kiln Overseer: its death staggers the crew around it. Kill it in the middle of them.
	Censer,         // Censer Bearer: heals allies near it. Priority target.
	Momentum,       // Throne Wheel: hard to hurt while it rolls, soft while it recovers. Punish the stop.
	Enrage,         // Hellhound: faster and glowing below 40% HP. Finish it fast or play safe.
	BlinkAway,      // Pit Summoner: blinks away if you stand on it. Bait it, then catch it.
	HexOnDeath,     // Mire Hag: leaves a chilling hex where it falls. Don't finish it in a corridor.
	StoneShell,     // Stone Guardian: each quarter of HP lost, it hardens for a moment. Time your burst.
	Brander,        // Ashen Brander: its hits brand you, and branded you take more from everything. Don't get touched.
	Echoing,        // Echo Wraith: its strikes and rings land again a beat later in the same place. Wait out the echo.
	Fuse,           // Kiln Sapper: below half health it lights up and runs at you, then bursts. Kill it fast or bait it.
	Martyr,         // Penitent: its death heals and hardens the enemies around it. Kill it last, or alone.
	Count
};

struct FBabelEnemyTraitDef
{
	EBabelEnemyTrait Trait = EBabelEnemyTrait::None;
	FText Name;
	/** One line of how it plays, for the bestiary and tests. */
	FText Description;
	/** Short counter hint under the enemy bar. */
	FText Hint;
};

/** Everything the damage rule needs to know about this hit and this body. */
struct FBabelTraitContext
{
	EBabelDamageType DamageType = EBabelDamageType::Physical;
	bool bFrontal = true;
	float AttackerDistance = 200.f;
	/** Same-kind allies close by (Packbound). */
	int32 PackmatesNear = 0;
	/** Halo Wardens close by (protects every enemy, whatever its trait). */
	int32 WardensNear = 0;
	bool bArmorCracked = false;
	bool bPhased = false;
	bool bShieldUp = false;
	bool bRolling = false;
	bool bRecovering = false;
	bool bHardened = false;
};

namespace BabelEnemyTraits
{
	constexpr float PackRadius = 450.f;
	constexpr float HaloRadius = 520.f;
	constexpr float HaloScale = 0.75f;
	constexpr float FragileRange = 230.f;
	constexpr float PhaseCycle = 6.f;   // seconds per in-and-out cycle; phased for the second half
	constexpr float ShieldRecharge = 5.f;
	constexpr float RetaliateWindow = 2.5f;
	constexpr int32 RetaliateHits = 3;
	constexpr float RetaliateArmor = 2.5f;
	constexpr float EnrageAt = 0.4f;
	constexpr float EnrageSpeed = 1.3f;
	constexpr float SkittishHop = 240.f;
	constexpr float SkittishCooldown = 4.f;
	constexpr float BlinkRange = 190.f;
	constexpr float BlinkAfter = 1.2f;
	constexpr float BlinkCooldown = 6.f;
	constexpr float BlinkDistance = 520.f;
	constexpr float CenserRadius = 360.f;
	constexpr float CenserHealPerSecond = 3.f;
	constexpr float RootsDelay = 3.f;
	constexpr float RootsRegenPerSecond = 0.02f; // of max HP
	constexpr float BloodlustHeal = 0.1f;        // of max HP
	constexpr float TaskmasterRadius = 600.f;
	constexpr float TaskmasterStagger = 1.2f;
	constexpr float HardenDuration = 2.f;
	constexpr float BrandSeconds = 4.f;
	constexpr float BrandPct = 25.f;
	constexpr float EchoDelay = 0.8f;
	constexpr float EchoDamageScale = 0.75f;
	constexpr float FuseAt = 0.5f;
	constexpr float FuseSeconds = 2.5f;
	constexpr float FuseRadius = 230.f;
	constexpr float FuseSpeed = 1.6f;
	constexpr float FuseBlastTelegraph = 0.6f;
	constexpr float MartyrRadius = 520.f;
	constexpr float MartyrHeal = 0.25f;  // of each ally's max HP
	constexpr float MartyrArmor = 3.f;

	TOWEROFBABEL_API EBabelEnemyTrait TraitOf(FName EnemyId);
	TOWEROFBABEL_API const FBabelEnemyTraitDef& Def(EBabelEnemyTrait Trait);

	/** Multiplier on a hit's damage for this body. Halo protection stacks on top of the body's own trait. */
	TOWEROFBABEL_API float DamageTakenScale(EBabelEnemyTrait Trait, const FBabelTraitContext& Context);

	/** Incorporeal: phased at this time? Offset keeps a crowd of shades out of sync. */
	TOWEROFBABEL_API bool IsPhased(float Time, float Offset);

	/** Stone Shell: how many quarter-HP thresholds this health fraction has crossed (0..3). */
	TOWEROFBABEL_API int32 ShellSteps(float HealthFraction);

	/** Fuse: does this health light it? */
	TOWEROFBABEL_API bool FuseLights(float HealthFraction);

	/** Martyr: what the penitent's death gives back to an ally of this max HP. */
	TOWEROFBABEL_API float MartyrHealFor(float AllyMaxHealth);

	/** Echoing: the echo's hit, from the original. Weaker, and named so you know which one got you. */
	TOWEROFBABEL_API FBabelAttack MakeEcho(const FBabelAttack& Original);
}
