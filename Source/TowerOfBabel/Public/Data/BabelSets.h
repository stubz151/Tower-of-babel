#pragma once

#include "CoreMinimal.h"
#include "Data/BabelLootTypes.h"

/**
 * Item sets with data-driven bonuses. The four first sets (Seraph's Vigil, Infernal Contract, Ancestor's Breath,
 * Ziggurat Bronze) keep their hand-written bonuses in the build and the character; the sets here are just passives,
 * so every augment effect can be a set bonus. Each set asks for two stats on every piece: a set is a hybrid build.
 */
namespace BabelSets
{
	/** The data-driven bonuses, every set and tier. */
	TOWEROFBABEL_API const TArray<FBabelSetBonusDef>& Bonuses();

	/** Bonuses earned with this many pieces worn (2 and/or 4). */
	TOWEROFBABEL_API TArray<const FBabelSetBonusDef*> Earned(EBabelSetId Set, int32 Pieces);

	/** True for the sets whose bonuses live here. */
	TOWEROFBABEL_API bool IsDataDriven(EBabelSetId Set);

	/** "2: ..." / "4: ..." text for cards and the sheet. Empty if the set has no bonus at that count. */
	TOWEROFBABEL_API FString BonusText(EBabelSetId Set, int32 Pieces);

	/** Interest cap added by a set (Usurer's Finery 4). */
	TOWEROFBABEL_API int32 InterestCapBonus(EBabelSetId Set, int32 Pieces);

	/** The set pieces, appended to the catalog's items. */
	TOWEROFBABEL_API void AppendItems(TArray<FBabelItemDef>& Items);

	/** Every catalog item in a set, for the sheet ("2/4 worn: helm, mail"). */
	TOWEROFBABEL_API TArray<FName> Pieces(EBabelSetId Set);
}
