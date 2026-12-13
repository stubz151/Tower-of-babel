#pragma once

#include "CoreMinimal.h"
#include "Data/BabelEconomyTypes.h"

namespace BabelEconomyCatalog
{
	TOWEROFBABEL_API const TArray<FBabelTalismanDef>& Talismans();
	TOWEROFBABEL_API const FBabelTalismanDef* FindTalisman(FName Id);

	/** Finished talismans that use this component. */
	TOWEROFBABEL_API TArray<FName> BuildsInto(FName ComponentId);

	TOWEROFBABEL_API const TArray<FBabelUltimateDef>& Ultimates();
	TOWEROFBABEL_API const FBabelUltimateDef* FindUltimate(FName Id);

	/** One line for cards: "+1 STR, Armor 8, 15% bash". */
	TOWEROFBABEL_API FString DescribePassives(const TArray<FBabelPassive>& Passives);
}
