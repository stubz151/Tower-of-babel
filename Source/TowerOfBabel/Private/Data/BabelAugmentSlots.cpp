#include "Data/BabelAugmentSlots.h"

#include "Data/BabelCatalog.h"

EBabelAugmentSlot BabelAugments::SlotFor(EBabelAugmentEffect Effect)
{
	using E = EBabelAugmentEffect;
	switch (Effect)
	{
	case E::QuickHands:
	case E::Momentum:
	case E::Arcwire:
		return EBabelAugmentSlot::Attack;
	case E::HeavyHand:
	case E::Shatter:
	case E::Reckoning:
	case E::Afterquake:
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
	case E::Undertow:
	case E::Unnerve:
		return EBabelAugmentSlot::Dash;
	case E::Retort:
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
	return Def.bStackable || IsConcord(Def) || Def.IsTrophy() ? EBabelAugmentSlot::None : SlotFor(Def.Effect);
}

bool BabelAugments::IsConcord(const FBabelAugmentDef& Def)
{
	return Def.SecondForce != EBabelForce::Neutral && Def.SecondForce != Def.Force;
}

int32 BabelAugments::CountForce(const TArray<FName>& Owned, EBabelForce Force)
{
	int32 N = 0;
	for (const FName& Id : Owned)
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
		N += Def && !IsConcord(*Def) && !Def->IsTrophy() && Def->Force == Force ? 1 : 0;
	}
	return N;
}

bool BabelAugments::IsConcordUnlocked(const FBabelAugmentDef& Concord, const TArray<FName>& Owned)
{
	return IsConcord(Concord) && CountForce(Owned, Concord.Force) >= ConcordForceNeed && CountForce(Owned, Concord.SecondForce) >= ConcordForceNeed;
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
