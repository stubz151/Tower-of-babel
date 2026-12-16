// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "BabelSlice.generated.h"

enum class EBabelRewardKind : uint8;

/**
 * The vertical slice: the demo you show people. One champion (Brawn), one floor (the Kilns, with its fire pools),
 * four enemies that teach the combat (a brawler, a thrower, a heavy, a bomber), two waves, a shrine, and the Bard as
 * the rival duel. Everything else in the codebase still exists and still runs its tests, but is switched off here
 * so the slice is small enough to polish until it shines.
 *
 * On by default. "?Full=1" on the map URL plays the whole eight-floor climb; "?Slice=1" forces the slice.
 * Every system that's off has its own flag, so turning one back on to test it is one tick in the editor.
 */
USTRUCT(BlueprintType)
struct TOWEROFBABEL_API FBabelSliceConfig
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice") bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice") FName Champion = TEXT("Brawn");
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice") FName Rival = TEXT("Bard");
	/** Index into the full climb's floors (1 = the Kilns). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice") int32 FloorIndex = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice", meta = (ClampMin = "1", ClampMax = "4")) int32 Waves = 2;
	/** Only these enemies appear. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice") TArray<FName> Enemies;

	// ---- Systems, each switchable ----
	/** The shrine's skill pick (on: the slice still teaches you a second skill). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bSkills = true;
	/** One augment pick at the shrine. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bAugments = true;
	/** The Broker before the duel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bShop = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bMagic = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bDisciplines = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bSpellcraft = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bCrossroads = false;
	/** The floor's rule (the Kilns' fire pools, which are combo fields anyone can use). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bFloorRule = true;
	/** The Architect after the duel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bBoss = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice|Systems") bool bCoach = true;

	FBabelSliceConfig();

	/** May this reward screen appear in the slice? (Runes and masteries ride on skills.) */
	bool Allows(EBabelRewardKind Kind) const;

	/** Is this enemy in the slice's pool? (Everything is, when the slice is off or the pool is empty.) */
	bool AllowsEnemy(FName EnemyId) const;

	/** Swap anything outside the pool for a pool enemy, keeping the wave's size. */
	void FilterWave(TArray<FName>& Wave, FRandomStream& Rng) const;
};
