#include "Game/BabelSaveGame.h"

#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* const SlotName = TEXT("BabelTower");
}

UBabelSaveGame* UBabelSaveGame::LoadOrCreate()
{
	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		if (UBabelSaveGame* Loaded = Cast<UBabelSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0)))
		{
			return Loaded;
		}
	}
	return Cast<UBabelSaveGame>(UGameplayStatics::CreateSaveGameObject(UBabelSaveGame::StaticClass()));
}

bool UBabelSaveGame::Save()
{
	return UGameplayStatics::SaveGameToSlot(this, SlotName, 0);
}

void UBabelSaveGame::RecordRun(FName Champion, int32 FloorReached, bool bWon, FName KilledBy)
{
	FBabelChampionRecord& R = Records.FindOrAdd(Champion);
	++R.Runs;
	++TotalRuns;
	R.BestFloor = FMath::Max(R.BestFloor, FloorReached);
	if (bWon)
	{
		++R.Wins;
		++TotalWins;
		Conqueror = NAME_None; // the hall is yours again
	}
	else if (!KilledBy.IsNone() && KilledBy != Champion)
	{
		Conqueror = KilledBy;
	}
}
