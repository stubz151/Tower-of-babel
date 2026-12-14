#include "Data/BabelAugmentSlots.h"

#include "Data/BabelCatalog.h"

EBabelAugmentSlot BabelAugments::SlotFor(EBabelAugmentEffect Effect)
{
	using E = EBabelAugmentEffect;
	switch (Effect)
	{
	case E::QuickHands:
	case E::Momentum:
		return EBabelAugmentSlot::Attack;
	case E::HeavyHand:
	case E::Shatter:
		return EBabelAugmentSlot::Heavy;
	case E::EchoChamber:
	case E::RuneResonance:
	case E::Wellspring:
	case E::KeenMind:
	case E::FollowThrough:
	case E::ArtMastery:
	case E::Bloodrush:
		return EBabelAugmentSlot::Skill;
	case E::Slipstream:
	case E::Afterimage:
	case E::PerfectRead:
		return EBabelAugmentSlot::Dash;
	case E::MirrorWard:
	case E::Riposteur:
	case E::Stonewall:
		return EBabelAugmentSlot::Parry;
	default:
		return EBabelAugmentSlot::None;
	}
}

EBabelAugmentSlot BabelAugments::SlotOf(const FBabelAugmentDef& Def)
{
	return Def.bStackable ? EBabelAugmentSlot::None : SlotFor(Def.Effect);
}

FString BabelAugments::SlotName(EBabelAugmentSlot Slot)
{
	switch (Slot)
	{
	case EBabelAugmentSlot::Attack: return TEXT("ATTACK");
	case EBabelAugmentSlot::Heavy: return TEXT("HEAVY");
	case EBabelAugmentSlot::Skill: return TEXT("SKILL");
	case EBabelAugmentSlot::Dash: return TEXT("DASH");
	case EBabelAugmentSlot::Parry: return TEXT("PARRY");
	default: return FString();
	}
}

bool BabelAugments::IsFiller(EBabelAugmentEffect Effect)
{
	using E = EBabelAugmentEffect;
	switch (Effect)
	{
	case E::StatBoost:
	case E::IronSkin:
	case E::StoneStance:
	case E::RuneWard:
	case E::SecondWind:
	case E::Unshakable:
	case E::Vigor:
	case E::KeenEdge:
		return true;
	default:
		return false;
	}
}

bool BabelAugments::IsDuo(const FBabelAugmentDef& Def)
{
	return Def.Requirement.NumStatsRequired() >= 2;
}

FName BabelAugments::FindSlotConflict(const TArray<FName>& Owned, FName NewId)
{
	const FBabelAugmentDef* New = BabelCatalog::FindAugment(NewId);
	const EBabelAugmentSlot Slot = New ? SlotOf(*New) : EBabelAugmentSlot::None;
	if (Slot == EBabelAugmentSlot::None)
	{
		return NAME_None;
	}
	for (const FName& Id : Owned)
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
		if (Id != NewId && Def && SlotOf(*Def) == Slot)
		{
			return Id;
		}
	}
	return NAME_None;
}
