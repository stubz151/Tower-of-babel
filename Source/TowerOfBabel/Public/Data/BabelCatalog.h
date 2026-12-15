#pragma once

#include "CoreMinimal.h"
#include "Data/BabelAugmentTypes.h"
#include "Data/BabelItemTypes.h"

/**
 * The game's built-in content: every champion, item and augment from the design doc, defined in code so
 * the demo needs no data assets. Later this can be backed by a DataTable or Primary Data Assets with the
 * same structs.
 */
namespace BabelCatalog
{
	TOWEROFBABEL_API const TArray<FBabelChampionDef>& Champions();
	TOWEROFBABEL_API const TArray<FBabelItemDef>& Items();
	TOWEROFBABEL_API const TArray<FBabelAugmentDef>& Augments();

	TOWEROFBABEL_API const FBabelChampionDef* FindChampion(FName Id);
	TOWEROFBABEL_API const FBabelItemDef* FindItem(FName Id);
	TOWEROFBABEL_API const FBabelAugmentDef* FindAugment(FName Id);
	/** The trophies a floor guardian offers when it falls. */
	TOWEROFBABEL_API TArray<FName> TrophiesFor(FName GuardianId);

	/** Bonus text for a set at 2 and 4 pieces. */
	TOWEROFBABEL_API FString SetBonusText(EBabelSetId Set, int32 Pieces);
}
