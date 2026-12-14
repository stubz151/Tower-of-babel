#include "Game/BabelPaths.h"

#define LOCTEXT_NAMESPACE "BabelPaths"

namespace
{
	TArray<FBabelPathDef> BuildPaths()
	{
		TArray<FBabelPathDef> Out;
		auto Add = [&Out](const TCHAR* Id, EBabelPath Path, const FText& Name, const FText& Desc, bool bNeedsWaves, int32 MinFloor, int32 Weight)
		{
			FBabelPathDef D;
			D.Id = FName(Id);
			D.Path = Path;
			D.Name = Name;
			D.Description = Desc;
			D.bNeedsWaves = bNeedsWaves;
			D.MinFloor = MinFloor;
			D.Weight = Weight;
			Out.Add(D);
		};
		Add(TEXT("Gauntlet"), EBabelPath::Gauntlet, LOCTEXT("Gauntlet", "The Gauntlet Stair"),
			LOCTEXT("GauntletD", "Next floor: one more wave and half again the gold. Beat the rival and choose a second augment."), true, 1, 10);
		Add(TEXT("Quiet"), EBabelPath::Quiet, LOCTEXT("Quiet", "The Quiet Stair"),
			LOCTEXT("QuietD", "Next floor: one wave fewer. Fewer fights, less gold, less risk."), true, 1, 8);
		Add(TEXT("TrainingYard"), EBabelPath::TrainingYard, LOCTEXT("Yard", "The Training Yard"),
			LOCTEXT("YardD", "Drill with your weapon: its training rises one step. Better arts, steadier hits."), false, 1, 9);
		Add(TEXT("DiceAltar"), EBabelPath::DiceAltar, LOCTEXT("Altar", "The Dice Altar"),
			LOCTEXT("AltarD", "Roll a d20. 1-5: start the next floor hurt. 6-14: gold. 15-19: an augment. 20: both. Luck helps."), false, 1, 9);
		Add(TEXT("Library"), EBabelPath::Library, LOCTEXT("Library", "The Scribes' Library"),
			LOCTEXT("LibraryD", "Learn a new skill or deepen one you know."), false, 1, 10);
		Add(TEXT("Pact"), EBabelPath::Pact, LOCTEXT("Pact", "The Pact Stair"),
			LOCTEXT("PactD", "Choose an augment now. The next rival hears of it and comes a level stronger."), false, 2, 8);
		Add(TEXT("CountingHouse"), EBabelPath::CountingHouse, LOCTEXT("Counting", "The Counting House"),
			LOCTEXT("CountingD", "Take a purse for the Broker. Grows with the floor."), false, 1, 7);
		return Out;
	}
}

const TArray<FBabelPathDef>& BabelPaths::All()
{
	static const TArray<FBabelPathDef> Paths = BuildPaths();
	return Paths;
}

const FBabelPathDef* BabelPaths::Find(FName Id)
{
	return All().FindByPredicate([Id](const FBabelPathDef& D) { return D.Id == Id; });
}

void BabelPaths::Roll(int32 NextFloor, bool bNextIsSummit, int32 Count, FRandomStream& Rng, TArray<FName>& Out)
{
	Out.Reset();
	TArray<const FBabelPathDef*> Pool;
	for (const FBabelPathDef& D : All())
	{
		if (NextFloor >= D.MinFloor && !(bNextIsSummit && D.bNeedsWaves) && D.Weight > 0)
		{
			Pool.Add(&D);
		}
	}
	while (Out.Num() < Count && Pool.Num() > 0)
	{
		int32 Total = 0;
		for (const FBabelPathDef* D : Pool)
		{
			Total += D->Weight;
		}
		int32 Pick = Rng.RandRange(0, Total - 1);
		int32 Chosen = Pool.Num() - 1;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			Pick -= Pool[i]->Weight;
			if (Pick < 0)
			{
				Chosen = i;
				break;
			}
		}
		Out.Add(Pool[Chosen]->Id);
		Pool.RemoveAt(Chosen);
	}
}

int32 BabelPaths::AltarRoll(int32 RawD20, int32 LuckModifier)
{
	return FMath::Clamp(RawD20 + FMath::Max(0, LuckModifier) / 2, 1, 20);
}

EBabelAltarOutcome BabelPaths::AltarOutcome(int32 Roll)
{
	if (Roll >= 20) return EBabelAltarOutcome::Jackpot;
	if (Roll >= 15) return EBabelAltarOutcome::Blessing;
	if (Roll >= 6) return EBabelAltarOutcome::Coin;
	return EBabelAltarOutcome::Cursed;
}

int32 BabelPaths::CountingHouseGold(int32 NextFloor)
{
	return 30 + 10 * FMath::Max(0, NextFloor);
}

int32 BabelPaths::AltarGold(int32 NextFloor)
{
	return 20 + 6 * FMath::Max(0, NextFloor);
}

FBabelFloorMods BabelPaths::ModsFor(EBabelPath Path)
{
	FBabelFloorMods M;
	switch (Path)
	{
	case EBabelPath::Gauntlet:
		M.ExtraWaves = 1;
		M.GoldScale = 1.5f;
		M.bBonusAugment = true;
		break;
	case EBabelPath::Quiet:
		M.ExtraWaves = -1;
		break;
	case EBabelPath::Pact:
		M.RivalLevels = 1;
		break;
	default:
		break;
	}
	return M;
}

#undef LOCTEXT_NAMESPACE
