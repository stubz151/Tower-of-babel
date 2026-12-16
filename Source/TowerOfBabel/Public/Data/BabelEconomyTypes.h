#pragma once

#include "CoreMinimal.h"
#include "Data/BabelAugmentTypes.h"
#include "Combat/BabelWeaponArt.h"
#include "Data/BabelSkillTypes.h"
#include "BabelEconomyTypes.generated.h"

/** One effect a talisman carries. Same effects as augments, so every augment mechanic works on a talisman too. */
USTRUCT(BlueprintType)
struct FBabelPassive
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Passive") EBabelAugmentEffect Effect = EBabelAugmentEffect::StatBoost;
	/** For StatBoost. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Passive") EBabelStat Stat = EBabelStat::Strength;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Passive") float Magnitude = 0.f;

	static FBabelPassive Make(EBabelAugmentEffect InEffect, float InMagnitude, EBabelStat InStat = EBabelStat::Strength)
	{
		FBabelPassive P;
		P.Effect = InEffect;
		P.Magnitude = InMagnitude;
		P.Stat = InStat;
		return P;
	}
};

UENUM(BlueprintType)
enum class EBabelTalismanTier : uint8
{
	Component, // cheap, simple: a stat or a small effect
	Finished   // built from two components plus a recipe price; has a signature effect
};

/**
 * Talismans are the run's item build (the MOBA half of the game). You carry up to six. Cheap components
 * give small stats now; two of them plus a recipe price become a finished talisman with a signature effect.
 * Buying a finished one uses the components you already carry and only charges the difference.
 */
USTRUCT(BlueprintType)
struct FBabelTalismanDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") FText Description;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") EBabelTalismanTier Tier = EBabelTalismanTier::Component;
	/** Components: the price. Finished: the recipe price on top of the components. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") int32 Cost = 30;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") TArray<FName> Components;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") TArray<FBabelPassive> Passives;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Talisman") EBabelForce Force = EBabelForce::Neutral;
};

/** What the Broker sells besides talismans. */
UENUM(BlueprintType)
enum class EBabelShopKind : uint8
{
	Talisman,
	Draught,   // heal half your health now
	Tome,      // +1 stat point (price rises each time)
	Lesson,    // advance one of your skills
	Blessing,  // an augment you qualify for
	Ultimate,  // learn (or swap to) an ultimate
	Gear,      // a forged item on the arms rack (Data/BabelLoot)
	Supply,    // a consumable for the belt (Data/BabelConsumables)
	Relic,     // the vault's luxury shelf (Data/BabelVault)
	BlindLot,  // an unidentified item, paid for before you see it
	FateToken  // +1 reroll for the rest of the run (price climbs each time)
};

/**
 * Who's minding the Broker's table this visit. Each keeper stocks deep on one thing and thin on the rest, so no
 * visit has everything and the stairs you take toward a shop start to matter.
 */
UENUM(BlueprintType)
enum class EBabelBrokerTheme : uint8
{
	ArmsDealer,  // four forged pieces and the blind lot
	Apothecary,  // a full shelf of bottles
	Charmwright, // talismans: finishes what you carry
	Temple,      // blessings, one per tier
	Reliquary    // two vault relics, for whoever saved (floor 3 on)
};

/** Which shelf of the Broker an offer sits on (the shop screen draws one row per shelf). */
UENUM(BlueprintType)
enum class EBabelShelf : uint8
{
	Arms,      // forged gear and the blind lot
	Talismans,
	Supplies,  // draughts, elixirs, bombs
	Services,  // tomes, lessons, blessings, ultimates, the physician
	Vault      // one relic
};

USTRUCT(BlueprintType)
struct FBabelShopOffer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Shop") EBabelShopKind Kind = EBabelShopKind::Talisman;
	/** Talisman, skill, augment, ultimate, consumable or relic id; a forged item's Uid for gear and the blind lot. */
	UPROPERTY(BlueprintReadOnly, Category = "Shop") FName Id;
	UPROPERTY(BlueprintReadOnly, Category = "Shop") EBabelShelf Shelf = EBabelShelf::Talismans;
	UPROPERTY(BlueprintReadOnly, Category = "Shop") int32 Price = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Shop") bool bSold = false;
};

/**
 * Ultimates: one big move per run, on its own button (F / left trigger). It doesn't run on a cooldown:
 * it charges from Wrath, which you build by dealing and taking damage (like a Hades call). Unlocked at level 4.
 */
USTRUCT(BlueprintType)
struct FBabelUltimateDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ultimate") FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ultimate") EBabelSkillSchool School = EBabelSkillSchool::Might;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ultimate") FBabelStatRequirement Requirement;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ultimate") EBabelForce Force = EBabelForce::Neutral;
	/** Cooldown is ignored: Wrath gates it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ultimate") FBabelWeaponArt Move;

	const FText& GetName() const { return Move.Name; }
};

namespace BabelEconomy
{
	/** Wrath needed for an ultimate. */
	constexpr float MaxWrath = 100.f;
	/** Talismans carried at once. */
	constexpr int32 MaxTalismans = 6;
	/** Level at which the ultimate choice appears. */
	constexpr int32 UltimateLevel = 4;

	/** Gold for a kill: 3 per threat, +12 for an elite, + the streak bounty, then gold find. Summons pay 1. */
	TOWEROFBABEL_API int32 KillBounty(int32 Threat, bool bElite, bool bSummoned, int32 Streak, float BountyPerStreak, float GoldFindPct);
	TOWEROFBABEL_API int32 WaveBounty(int32 FloorIndex, float GoldFindPct);
	TOWEROFBABEL_API int32 RivalBounty(int32 FloorIndex, float GoldFindPct);

	/** Interest when you reach the Broker: 1 per 10 gold held, at most Cap (8, raised by relics and sets). Saving is a choice. */
	TOWEROFBABEL_API int32 Interest(int32 Gold, int32 Cap = 8);

	/** Full price of a talisman from nothing (components + recipe). */
	TOWEROFBABEL_API int32 TotalCost(FName TalismanId);

	/** What you pay with what you carry: owned components are used up and their price is taken off. */
	TOWEROFBABEL_API int32 BuildPrice(FName TalismanId, const TArray<FName>& Carried, TArray<int32>* OutUsedIndices = nullptr);

	/** Half the full price back. */
	TOWEROFBABEL_API int32 SellPrice(FName TalismanId);

	TOWEROFBABEL_API int32 DraughtPrice(int32 FloorIndex);
	TOWEROFBABEL_API int32 TomePrice(int32 TomesBought);
	TOWEROFBABEL_API int32 LessonPrice(int32 FloorIndex);
	TOWEROFBABEL_API int32 BlessingPrice(int32 FloorIndex);
	/** A Temple blessing by tier (0 Common .. 3 Legendary): 60 / 110 / 180 / 280, +10 a floor. */
	TOWEROFBABEL_API int32 BlessingPriceForTier(int32 TierIndex, int32 FloorIndex);
	/** A fate token (+1 reroll): 45, then +15 for each one bought this run. */
	TOWEROFBABEL_API int32 FateTokenPrice(int32 TokensBought);
	/** LUCK's gold find: +3% per point over 10, at most +30%. */
	TOWEROFBABEL_API float LuckGoldFindPct(int32 Luck);
	/** Pick this visit's keeper. Reliquary opens on floor index 2; LUCK leans toward Temple and Reliquary. */
	TOWEROFBABEL_API EBabelBrokerTheme RollBrokerTheme(int32 FloorIndex, int32 Luck, EBabelBrokerTheme Last, FRandomStream& Rng);
	TOWEROFBABEL_API FString BrokerThemeName(EBabelBrokerTheme Theme);
	/** One line of flavour under the title, saying what's deep this visit. */
	TOWEROFBABEL_API FString BrokerThemeLine(EBabelBrokerTheme Theme);
	/** Rerolling the Broker's table: 8, then +6 each time this visit. */
	TOWEROFBABEL_API int32 ShopRerollPrice(int32 RerollsThisVisit);

	/** Wrath from dealing Damage (and from taking it, which fills faster: comebacks). */
	TOWEROFBABEL_API float WrathFromDealing(float Damage, float WrathGainPct);
	TOWEROFBABEL_API float WrathFromTaking(float Damage, float WrathGainPct);
}
