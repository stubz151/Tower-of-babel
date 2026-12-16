// Tower of Babel combat demo.

#include "Game/BabelSlice.h"

#include "Game/BabelGameMode.h"

FBabelSliceConfig::FBabelSliceConfig()
{
	// A brawler to learn the swing, a thrower to learn to close, a heavy to learn hyper armor, a bomber to learn
	// to read the floor.
	Enemies = { TEXT("KilnThrall"), TEXT("BrickHurler"), TEXT("KilnBrute"), TEXT("KilnSapper") };
}

bool FBabelSliceConfig::Allows(EBabelRewardKind Kind) const
{
	if (!bEnabled)
	{
		return true;
	}
	switch (Kind)
	{
	case EBabelRewardKind::Skill:
	case EBabelRewardKind::Rune:
	case EBabelRewardKind::Mastery:
		return bSkills;
	case EBabelRewardKind::Augment:
	case EBabelRewardKind::Trophy:
		return bAugments;
	case EBabelRewardKind::Shop:
		return bShop;
	case EBabelRewardKind::SpellSchool:
	case EBabelRewardKind::Spell:
		return bMagic;
	case EBabelRewardKind::Discipline:
		return bDisciplines;
	case EBabelRewardKind::Spellcraft:
		return bSpellcraft;
	case EBabelRewardKind::Crossroad:
		return bCrossroads;
	case EBabelRewardKind::Path:
		return false; // one floor: no stairs
	default:
		return true; // stat points, gear, ultimates
	}
}

bool FBabelSliceConfig::AllowsEnemy(FName EnemyId) const
{
	return !bEnabled || Enemies.Num() == 0 || Enemies.Contains(EnemyId);
}

void FBabelSliceConfig::FilterWave(TArray<FName>& Wave, FRandomStream& Rng) const
{
	if (!bEnabled || Enemies.Num() == 0)
	{
		return;
	}
	for (FName& Id : Wave)
	{
		if (!Enemies.Contains(Id))
		{
			Id = Enemies[Rng.RandRange(0, Enemies.Num() - 1)];
		}
	}
}

TArray<FName> FBabelSliceConfig::AuthoredWave(int32 WaveIndex) const
{
	TArray<FName> Wave;
	if (!bEnabled || !bAuthoredWaves)
	{
		return Wave;
	}
	switch (FMath::Clamp(WaveIndex, 0, 2))
	{
	case 0:
		Wave = { TEXT("KilnThrall"), TEXT("KilnThrall"), TEXT("KilnThrall") };
		break;
	case 1:
		Wave = { TEXT("KilnThrall"), TEXT("KilnThrall"), TEXT("BrickHurler"), TEXT("BrickHurler") };
		break;
	default:
		Wave = { TEXT("KilnBrute"), TEXT("KilnThrall"), TEXT("KilnSapper"), TEXT("BrickHurler") };
		break;
	}
	Wave.RemoveAll([this](const FName& Id) { return !AllowsEnemy(Id); });
	return Wave;
}
