#pragma once

#include "CoreMinimal.h"
#include "Data/BabelItemTypes.h"
#include "BabelAugmentTypes.generated.h"

/**
 * Every augment effect the game knows. Effects are code; augments are data that pick an effect,
 * a stat gate and a magnitude. Spell-only effects are listed so the catalog matches the design doc,
 * but they do nothing until spells exist (they are never offered in the melee demo).
 */
UENUM(BlueprintType)
enum class EBabelAugmentEffect : uint8
{
	// ---- Dice augments (design doc table) ----
	LoadedDie,          // every 6 on a weapon die adds +1
	SecondChance,       // reroll any 5 once
	WeightedDice,       // swingy weapons can't roll below half their max
	SixesExplode,       // a 6 rolls another die and adds it, can chain
	SnakeEyes,          // rolling a 1 refunds stamina
	HeavyHand,          // heavy attack dice can't roll below 3
	BrutalRolls,        // roll damage twice, keep the higher
	QuickHands,         // every 4th light attack adds 1d4
	PerfectRead,        // a perfect dodge makes the next hit roll max damage
	ArcaneDice,         // spells: dice step up (needs spells)
	EchoCast,           // spells: doubles cast again (needs spells)
	Spellblade,         // weapon hits add 1d6 mystical
	GamblersEdge,       // crits refund your dodge cost
	JuggernautsFortune, // killing blow on you rolls d20, 15+ leaves you at 1 HP
	TrickshotScholar,   // projectiles bounce (needs projectiles)
	TowersFavor,        // once per duel, your first hit sets every die to max

	// ---- Plain stat and combat augments, to fill choices ----
	StatBoost,          // +Magnitude to Stat
	KeenEdge,           // crit range widens by Magnitude (20 -> 19)
	IronSkin,           // +Magnitude armor
	StoneStance,        // +Magnitude poise rating
	RuneWard,           // +Magnitude ward
	SecondWind,         // +Magnitude% stamina regen
	Bloodthirst,        // heal Magnitude on a kill... in a duel, on a stagger
	Riposteur,          // riposte multiplier +Magnitude/100
	Unshakable,         // +Magnitude max poise
	Vigor,              // +Magnitude max HP

	// ---- Reading and answering telegraphs ----
	Slipstream,         // perfect dodge window +Magnitude seconds, perfect dodges refund more stamina
	Afterimage,         // perfect dodges leave an afterimage that bursts for 2d6 mystical
	MirrorWard,         // parried projectiles fly back at the shooter for double damage
	Foresight,          // enemy telegraphs last +Magnitude% longer
	Stonewall,          // you can block unblockable attacks, at triple stamina cost
	Punisher,           // hits on an enemy in its recovery add 1d6
	HazardWalker,       // immune to burning ground

	// ---- Statuses, combos and weapon arts ----
	Kindling,           // hits have a Magnitude% chance to burn
	Frostbite,          // hits have a Magnitude% chance to chill
	Hemorrhage,         // hits have a Magnitude% chance to add a bleed stack
	Shatter,            // heavy hits on a chilled target add 1d8 crushing and break the chill
	Executioner,        // hits on targets under 25% HP add 1d8
	Momentum,           // each hit of a light chain adds +1 more than the last (up to +3)
	ArtMastery,         // weapon art cooldown -Magnitude% (learned skills too)
	Opportunist,        // +1d4 per different status on the target

	// ---- Learned skills ----
	Bloodrush,          // each kill takes Magnitude seconds off every skill and art cooldown
	RuneResonance,      // runed skills deal +Magnitude
	EchoChamber,        // echoes hit for 80% instead of half
	FollowThrough,      // after a skill, your next 2 light attacks add 1d6
	QuickStudy,         // skill shrines offer one more choice
	Wellspring,         // skills cost Magnitude% less stamina
	KeenMind,           // skill hits crit Magnitude lower on the d20
	// ---- Talismans (bought from the Broker) ----
	Lifesteal,          // heal Magnitude% of the damage you deal
	Thorns,             // melee attackers take Magnitude damage when they hit you
	Bash,               // Magnitude% chance for a hit to stagger (not through hyper armor)
	Cleave,             // light and heavy hits splash Magnitude% of their base damage onto enemies near the target
	Swiftness,          // +Magnitude% move speed
	GoldFind,           // +Magnitude% gold from every source
	Bounty,             // +Magnitude gold per kill for each kill in your current streak (a hit taken resets it)
	WrathGain,          // Wrath (ultimate meter) fills Magnitude% faster

	// ---- Omens: what a hit does, not how big it is (Combat/BabelOmens) ----
	Arcwire,            // light blows jump to 2 more enemies for 1d4 + Magnitude mystical
	Reckoning,          // heavies plant a seal; your hits feed it; it bursts 1.1 s later for 1d6 + Magnitude per stack
	Afterquake,         // heavies leave a ring that bursts again 0.55 s later for half the heavy's base + 2d6 crushing
	Undertow,           // dash strikes drag enemies near the one you hit into it
	Unnerve,            // dash strikes and finishers make the enemy deal Magnitude% less for 4 s
	Retort,             // a parry answers with a crushing shockwave in front of you
	LaidBare,           // heavies and finishers expose: +Magnitude% damage from everything for 3 s
	Overwhelm,          // every 10th landed swing overwhelms: 6% of your max HP + Magnitude crushing, staggers
	Overkill,           // a killing blow's spare damage carries to the nearest enemy
	Grudge              // Magnitude% of what you take comes back on your next landed hit (within 3 s)
};

/** A second (or third) effect an augment carries. Concords use these to fuse two forces' effects into one pick. */
USTRUCT(BlueprintType)
struct FBabelAugmentRider
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment") EBabelAugmentEffect Effect = EBabelAugmentEffect::StatBoost;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment") float Magnitude = 0.f;

	static FBabelAugmentRider Make(EBabelAugmentEffect InEffect, float InMagnitude = 0.f)
	{
		FBabelAugmentRider R;
		R.Effect = InEffect;
		R.Magnitude = InMagnitude;
		return R;
	}
};

USTRUCT(BlueprintType)
struct FBabelAugmentDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	FText Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	EBabelAugmentEffect Effect = EBabelAugmentEffect::StatBoost;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	FBabelStatRequirement Requirement;

	/** Which floor force offers it. Neutral augments appear everywhere. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	EBabelForce Force = EBabelForce::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	EBabelRarity Rarity = EBabelRarity::Common;

	/** For StatBoost. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	EBabelStat Stat = EBabelStat::Strength;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	float Magnitude = 0.f;

	/** Can be taken more than once (stat boosts). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	bool bStackable = false;

	/** Needs spells or projectiles, which the melee demo doesn't have yet. Never offered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	bool bNeedsSpells = false;

	/**
	 * Concords only: the second force. A Concord is offered once you hold two augments of each of its forces, and
	 * fuses an effect from each (Effect plus Riders), like two gods agreeing on one gift.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	EBabelForce SecondForce = EBabelForce::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	TArray<FBabelAugmentRider> Riders;

	/** Trophies: only ever offered by the floor guardian named here, when it falls. Never in normal offers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Augment")
	FName TrophyFrom;

	bool IsTrophy() const { return !TrophyFrom.IsNone(); }

	/** Effect and riders: the magnitude it adds for Query (summed), and whether it carries Query at all. */
	float MagnitudeOf(EBabelAugmentEffect Query, bool* bOutCarries = nullptr) const
	{
		float Sum = 0.f;
		bool bCarries = false;
		if (Effect == Query)
		{
			Sum += Magnitude;
			bCarries = true;
		}
		for (const FBabelAugmentRider& R : Riders)
		{
			if (R.Effect == Query)
			{
				Sum += R.Magnitude;
				bCarries = true;
			}
		}
		if (bOutCarries)
		{
			*bOutCarries = bCarries;
		}
		return Sum;
	}

	bool Carries(EBabelAugmentEffect Query) const
	{
		bool bCarries = false;
		MagnitudeOf(Query, &bCarries);
		return bCarries;
	}
};
