#include "Core/BabelTags.h"

namespace BabelTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attacking, "State.Attacking", "Committed to an attack animation");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodging, "State.Dodging", "Mid-dodge");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "Dodge i-frames: hits are ignored");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Staggered, "State.Staggered", "Hit hard enough to be interrupted");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Out of health");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Blocking, "State.Blocking", "Guard up: frontal hits are reduced and cost stamina");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Parrying, "State.Parrying", "First moments of a block: a frontal hit is parried");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_HyperArmor, "State.HyperArmor", "Cannot be staggered");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_Hit, "Event.Attack.Hit", "Montage notify: the swing connects now");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Event_Attack_ChainOpen, "Event.Attack.ChainOpen", "Montage notify: recovery can be cancelled into the next action");
}
