#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "BabelSaveGame.generated.h"

/** One champion's history on the Tower. */
USTRUCT(BlueprintType)
struct FBabelChampionRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Babel") int32 Runs = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Babel") int32 Wins = 0;
	/** Highest floor reached, 1-based (0 = never climbed). */
	UPROPERTY(BlueprintReadOnly, Category = "Babel") int32 BestFloor = 0;
};

/**
 * What the Tower remembers between climbs: every champion's record, and who beat you last. The last
 * champion to beat you flies their culture's banner over your hall and waits for you at the Summit until
 * you take it back (design doc: home base).
 */
UCLASS()
class TOWEROFBABEL_API UBabelSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** Load the save, or a fresh one if there is none. Never null. */
	static UBabelSaveGame* LoadOrCreate();
	/** Write to disk. */
	bool Save();

	/**
	 * Record a finished climb. KilledBy is the rival champion who ended it (None for waves or hazards).
	 * Winning clears the conqueror; losing to a rival makes them the conqueror.
	 */
	void RecordRun(FName Champion, int32 FloorReached, bool bWon, FName KilledBy);

	const FBabelChampionRecord* FindRecord(FName Champion) const { return Records.Find(Champion); }
	FName GetConqueror() const { return Conqueror; }
	int32 GetTotalRuns() const { return TotalRuns; }
	int32 GetTotalWins() const { return TotalWins; }

	UPROPERTY()
	TMap<FName, FBabelChampionRecord> Records;

	/** The last rival to beat you. None once you win. */
	UPROPERTY()
	FName Conqueror;

	UPROPERTY()
	int32 TotalRuns = 0;

	UPROPERTY()
	int32 TotalWins = 0;
};
