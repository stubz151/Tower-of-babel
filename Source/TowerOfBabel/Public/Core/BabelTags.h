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
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Blocking);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Parrying);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_HyperArmor);

	// Sent by anim notifies in attack montages.
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_Hit);
	TOWEROFBABEL_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Event_Attack_ChainOpen);
}
