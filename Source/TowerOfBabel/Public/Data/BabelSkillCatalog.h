#pragma once

#include "CoreMinimal.h"
#include "Data/BabelSkillTypes.h"

/**
 * Every learnable skill. Code-defined like the rest of the catalog so the demo runs with no assets;
 * move to a DataTable once designers want to tune in the editor.
 */
namespace BabelSkillCatalog
{
	TOWEROFBABEL_API const TArray<FBabelSkillDef>& Skills();
	TOWEROFBABEL_API const FBabelSkillDef* FindSkill(FName Id);
}
