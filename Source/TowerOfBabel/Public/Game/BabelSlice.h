// Tower of Babel combat demo.

#pragma once

#include "CoreMinimal.h"
#include "BabelSlice.generated.h"

enum class EBabelRewardKind : uint8;

/**
 * The vertical slice: the demo you show people. One champion (Brawn), one floor (the Kilns, with its fire pools),
 * four enemies that teach the combat (a brawler, a thrower, a heavy, a bomber), three hand-built waves, a shrine, and the Bard as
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
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice", meta = (ClampMin = "1", ClampMax = "4")) int32 Waves = 3;
	/** Hand-built waves that teach one thing each (see AuthoredWave). Off: random waves from the pool. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice") bool bAuthoredWaves = true;
	/** The rival is the slice's climax: it climbs this many extra levels, and takes this many skill picks and
	 *  augments, so it fights with a build of its own instead of the bare starting kit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice", meta = (ClampMin = "0", ClampMax = "4")) int32 RivalLevels = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice", meta = (ClampMin = "0", ClampMax = "4")) int32 RivalSkills = 1;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice", meta = (ClampMin = "0", ClampMax = "4")) int32 RivalAugments = 1;
	/** The rival AI's difficulty, 0-1 (the full climb ramps from 0 on the first floor to 1 at the Summit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Slice", meta = (ClampMin = "0", ClampMax = "1")) float RivalDifficulty = 0.35f;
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

	/**
	 * The demo's hand-built waves, one lesson each:
	 *   1. three Kiln Thralls: learn the swing, the dodge and the parry on enemies that forgive mistakes;
	 *   2. Thralls with two Brick Hurlers behind them: learn to close distance and read a lob;
	 *   3. a Kiln Brute, a Sapper, a Thrall and a Hurler: hyper armor, a bomb on the floor, and everything at once.
	 * Waves past the third repeat the third. Ids outside the pool are dropped. Empty when authored waves are off.
	 */
	TArray<FName> AuthoredWave(int32 WaveIndex) const;
};
