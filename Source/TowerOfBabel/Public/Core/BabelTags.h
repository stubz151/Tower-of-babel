#pragma once

#include "NativeGameplayTags.h"

namespace BabelTags
{
	// Character states. Abilities add these while they run and check them to block each other.
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Staggered);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
}
