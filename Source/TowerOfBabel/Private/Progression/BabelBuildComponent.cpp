#include "Progression/BabelBuildComponent.h"

#include "Data/BabelAugmentSlots.h"
#include "Data/BabelAugmentTree.h"
#include "Data/BabelAttunement.h"
#include "Data/BabelSpellcraft.h"
#include "Data/BabelMasteries.h"
#include "Progression/BabelStatBreakpoints.h"
#include "Progression/BabelCrossroads.h"
#include "Progression/BabelIntrinsics.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelSkillCatalog.h"
#include "Data/BabelEconomyCatalog.h"
#include "Data/BabelLoot.h"
#include "Data/BabelSets.h"
#include "Data/BabelConsumables.h"
#include "Data/BabelVault.h"
#include "TowerOfBabel.h"

UBabelBuildComponent::UBabelBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

const FBabelChampionDef* UBabelBuildComponent::GetChampion() const
{
	return BabelCatalog::FindChampion(ChampionId);
}

void UBabelBuildComponent::InitFromChampion(FName InChampionId)
{
	const FBabelChampionDef* Def = BabelCatalog::FindChampion(InChampionId);
	if (!Def)
	{
		UE_LOG(LogBabel, Error, TEXT("Unknown champion %s"), *InChampionId.ToString());
		return;
	}

	ChampionId = InChampionId;
	BaseStats = Def->Stats;
	Level = 1;
	UnspentStatPoints = 0;
	Equipped.Reset();
	Bag.Reset();
	Forged.Reset();
	Belt.Reset();
	Relics.Reset();
	SelectedBeltSlot = 0;
	DraughtsBought = 0;
	LastOverflowNote.Reset();
	Augments.Reset();
	Crossroads.Reset();
	SkillLinks.Reset();
	Keystones.Reset();
	Skills.Reset();
	WeaponTraining = Def->WeaponTraining;
	ArmorWeightTrained = Def->ArmorWeightTrained;

	// Starting kit goes straight on, ignoring requirements: it's the champion's own gear.
	for (const FName& ItemId : Def->StartingGear)
	{
		if (const FBabelItemDef* Item = BabelCatalog::FindItem(ItemId))
		{
			EBabelGearSlot Slot;
			if (SlotFor(*Item, Slot))
			{
				Equipped.Add(Slot, ItemId);
			}
		}
	}
	// Every climber starts with one cheap draught on the belt: enough to learn what H does.
	AddConsumable(TEXT("ClayDraught"), 1);
	// One weapon, one skill: the rest of the moveset is earned on the climb.
	if (!Def->StartingSkill.IsNone())
	{
		LearnSkill(Def->StartingSkill, /*bIgnoreRequirement*/ true);
	}
	Recalculate();
}

// ---------------------------------------------------------------------------------------------------------------------
// Levels

void UBabelBuildComponent::GainLevel()
{
	++Level;
	const FBabelChampionDef* Def = GetChampion();
	if (Level % 2 == 0 && Def)
	{
		switch (Def->PrimaryStat)
		{
		case EBabelStat::Strength:     ++BaseStats.Strength; break;
		case EBabelStat::Dexterity:    ++BaseStats.Dexterity; break;
		case EBabelStat::Intelligence: ++BaseStats.Intelligence; break;
		case EBabelStat::Luck:         ++BaseStats.Luck; break;
		}
	}
	else
	{
		++UnspentStatPoints;
	}
	Recalculate();
}

bool UBabelBuildComponent::SpendStatPoint(EBabelStat Stat)
{
	if (UnspentStatPoints <= 0)
	{
		return false;
	}
	int32* Target = nullptr;
	switch (Stat)
	{
	case EBabelStat::Strength:     Target = &BaseStats.Strength; break;
	case EBabelStat::Dexterity:    Target = &BaseStats.Dexterity; break;
	case EBabelStat::Intelligence: Target = &BaseStats.Intelligence; break;
	case EBabelStat::Luck:         Target = &BaseStats.Luck; break;
	}
	if (!Target || *Target >= 20)
	{
		return false; // scores run 8 to 20 before gear and augments
	}
	++(*Target);
	--UnspentStatPoints;
	Recalculate();
	return true;
}

void UBabelBuildComponent::AutoSpendStatPoints()
{
	const FBabelChampionDef* Def = GetChampion();
	const EBabelStat Primary = Def ? Def->PrimaryStat : EBabelStat::Strength;
	while (UnspentStatPoints > 0)
	{
		if (!SpendStatPoint(Primary) && !SpendStatPoint(EBabelStat::Dexterity) && !SpendStatPoint(EBabelStat::Luck))
		{
			break;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Gear

bool UBabelBuildComponent::SlotFor(const FBabelItemDef& Item, EBabelGearSlot& OutSlot) const
{
	OutSlot = Item.Slot;
	if (Item.Slot == EBabelGearSlot::Trinket1 || Item.Slot == EBabelGearSlot::Trinket2)
	{
		OutSlot = !Equipped.Contains(EBabelGearSlot::Trinket1) ? EBabelGearSlot::Trinket1
			: (!Equipped.Contains(EBabelGearSlot::Trinket2) ? EBabelGearSlot::Trinket2 : EBabelGearSlot::Trinket1);
	}
	return true;
}

bool UBabelBuildComponent::CanEquip(FName ItemId, FString& OutReason) const
{
	const FBabelItemDef* Item = ResolveItem(ItemId);
	if (!Item)
	{
		OutReason = TEXT("unknown item");
		return false;
	}
	if (Item->bIsWeapon)
	{
		const FBabelItemDef* Current = GetWeaponItem();
		if (Current && Current->Weapon.Family == EBabelWeaponFamily::Natural && Item->Id != Current->Id)
		{
			OutReason = TEXT("claws can't be swapped");
			return false;
		}
	}
	const FBabelStatRequirement Requirement = GetItemRequirement(ItemId);
	if (!Requirement.IsMetBy(FinalStats))
	{
		OutReason = Requirement.DescribeMissing(FinalStats);
		return false;
	}
	OutReason.Reset();
	return true;
}

bool UBabelBuildComponent::Equip(FName ItemId)
{
	FString Reason;
	if (!CanEquip(ItemId, Reason))
	{
		UE_LOG(LogBabel, Log, TEXT("Can't equip %s: %s"), *ItemId.ToString(), *Reason);
		return false;
	}
	const FBabelItemDef* Item = ResolveItem(ItemId);
	EBabelGearSlot Slot;
	SlotFor(*Item, Slot);

	// Out of the pack first: that frees the room the replaced piece goes into.
	Bag.Remove(ItemId);
	LastOverflowNote.Reset();
	if (const FName* Previous = Equipped.Find(Slot))
	{
		const FName Old = *Previous;
		if (HasBackpackRoom())
		{
			Bag.AddUnique(Old);
		}
		else
		{
			OverflowSell(Old);
		}
	}
	Equipped.Add(Slot, ItemId);
	Recalculate();
	return true;
}

bool UBabelBuildComponent::GiveItem(FName ItemId, bool bAutoEquip)
{
	const FBabelItemDef* Item = ResolveItem(ItemId);
	if (!Item)
	{
		return false;
	}
	Identify(ItemId);
	if (bAutoEquip)
	{
		FString Reason;
		if (CanEquip(ItemId, Reason))
		{
			return Equip(ItemId);
		}
	}
	LastOverflowNote.Reset();
	if (!HasBackpackRoom())
	{
		OverflowSell(ItemId);
		Recalculate();
		return false;
	}
	Bag.AddUnique(ItemId);
	Recalculate();
	return true;
}

const FBabelItemDef* UBabelBuildComponent::GetWeaponItem() const
{
	const FName* Id = Equipped.Find(EBabelGearSlot::MainHand);
	return Id ? ResolveItem(*Id) : nullptr;
}

const FBabelWeaponProfile* UBabelBuildComponent::GetWeapon() const
{
	const FBabelItemDef* Item = GetWeaponItem();
	return Item && Item->bIsWeapon ? &Item->Weapon : nullptr;
}

int32 UBabelBuildComponent::CountSetPieces(EBabelSetId Set) const
{
	if (Set == EBabelSetId::None)
	{
		return 0;
	}
	int32 Count = 0;
	for (const TPair<EBabelGearSlot, FName>& Pair : Equipped)
	{
		const FBabelItemDef* Item = ResolveItem(Pair.Value);
		Count += (Item && Item->Set == Set) ? 1 : 0;
	}
	return Count;
}

// ---------------------------------------------------------------------------------------------------------------------
// Loot: forged items and the backpack

const FBabelItemDef* UBabelBuildComponent::ResolveItem(FName ItemId) const
{
	if (const FBabelForgedItem* Item = Forged.Find(ItemId))
	{
		return BabelCatalog::FindItem(Item->BaseId);
	}
	return BabelCatalog::FindItem(ItemId);
}

FName UBabelBuildComponent::RegisterForged(FBabelForgedItem Item)
{
	if (!Item.IsValid())
	{
		return NAME_None;
	}
	Item.Uid = FName(*FString::Printf(TEXT("Forged_%d"), NextForgedUid++));
	const FName Uid = Item.Uid;
	Forged.Add(Uid, MoveTemp(Item));
	return Uid;
}

FName UBabelBuildComponent::ForgeDrop(int32 FloorIndex, float RarityBias, FRandomStream& Rng, int32 SetChancePct)
{
	TArray<EBabelGearSlot> Empty;
	for (uint8 i = 0; i <= uint8(EBabelGearSlot::Trinket2); ++i)
	{
		const EBabelGearSlot Slot = static_cast<EBabelGearSlot>(i);
		if (!Equipped.Contains(Slot))
		{
			Empty.Add(Slot);
		}
	}
	const FName Base = BabelLoot::PickBase(FinalStats, Empty, Rng, SetChancePct);
	if (Base.IsNone())
	{
		return NAME_None;
	}
	const EBabelRarity Rarity = BabelLoot::RollRarity(FloorIndex, FinalStats.Luck, RarityBias, Rng);
	return RegisterForged(BabelLoot::Forge(Base, Rarity, FloorIndex + 1, Rng));
}

void UBabelBuildComponent::PruneForged(const TArray<FName>& Keep)
{
	for (auto It = Forged.CreateIterator(); It; ++It)
	{
		const FName Uid = It.Key();
		bool bWorn = false;
		for (const TPair<EBabelGearSlot, FName>& Pair : Equipped)
		{
			bWorn |= Pair.Value == Uid;
		}
		if (!bWorn && !Bag.Contains(Uid) && !Keep.Contains(Uid))
		{
			It.RemoveCurrent();
		}
	}
}

void UBabelBuildComponent::Identify(FName ItemId, bool bKnown)
{
	if (FBabelForgedItem* Item = Forged.Find(ItemId))
	{
		Item->bUnidentified = !bKnown;
	}
}

FString UBabelBuildComponent::GetItemName(FName ItemId) const
{
	const FBabelItemDef* Base = ResolveItem(ItemId);
	if (!Base)
	{
		return ItemId.ToString();
	}
	const FBabelForgedItem* Item = Forged.Find(ItemId);
	return Item ? BabelLoot::DisplayName(*Base, *Item) : Base->Name.ToString();
}

FBabelStatRequirement UBabelBuildComponent::GetItemRequirement(FName ItemId) const
{
	if (const FBabelForgedItem* Item = Forged.Find(ItemId))
	{
		return Item->Requirement;
	}
	const FBabelItemDef* Base = BabelCatalog::FindItem(ItemId);
	return Base ? Base->Requirement : FBabelStatRequirement();
}

EBabelRarity UBabelBuildComponent::GetItemRarity(FName ItemId) const
{
	if (const FBabelForgedItem* Item = Forged.Find(ItemId))
	{
		return Item->Rarity;
	}
	const FBabelItemDef* Base = BabelCatalog::FindItem(ItemId);
	return Base ? Base->Rarity : EBabelRarity::Common;
}

FString UBabelBuildComponent::DescribeItemRolls(FName ItemId) const
{
	const FBabelForgedItem* Item = Forged.Find(ItemId);
	return Item ? BabelLoot::DescribeRolls(*Item) : FString();
}

int32 UBabelBuildComponent::GetItemSellPrice(FName ItemId) const
{
	const FBabelItemDef* Base = ResolveItem(ItemId);
	return Base ? BabelLoot::SellPrice(*Base, Forged.Find(ItemId)) : 0;
}

FName UBabelBuildComponent::GetEquippedFor(FName ItemId) const
{
	const FBabelItemDef* Base = ResolveItem(ItemId);
	if (!Base)
	{
		return NAME_None;
	}
	EBabelGearSlot Slot;
	SlotFor(*Base, Slot);
	const FName* Worn = Equipped.Find(Slot);
	return Worn ? *Worn : NAME_None;
}

int32 UBabelBuildComponent::GetBackpackCapacity() const
{
	return BabelLoot::BackpackCapacity(FinalStats.Strength);
}

int32 UBabelBuildComponent::SellBagItem(int32 BagIndex)
{
	if (!Bag.IsValidIndex(BagIndex))
	{
		return 0;
	}
	const FName Id = Bag[BagIndex];
	const int32 Gold0 = GetItemSellPrice(Id);
	Bag.RemoveAt(BagIndex);
	Forged.Remove(Id);
	Gold += Gold0;
	Recalculate();
	return Gold0;
}

bool UBabelBuildComponent::EquipFromBag(int32 BagIndex)
{
	return Bag.IsValidIndex(BagIndex) && Equip(Bag[BagIndex]);
}

void UBabelBuildComponent::OverflowSell(FName ItemId)
{
	const int32 Paid = GetItemSellPrice(ItemId);
	LastOverflowNote = FString::Printf(TEXT("Pack full: sold %s for %d gold."), *GetItemName(ItemId), Paid);
	Forged.Remove(ItemId);
	Gold += Paid;
}

void UBabelBuildComponent::GatherGearPassives(TArray<TPair<FString, FBabelPassive>>& Out) const
{
	TArray<EBabelSetId> Sets;
	for (const TPair<EBabelGearSlot, FName>& Pair : Equipped)
	{
		if (const FBabelForgedItem* Item = Forged.Find(Pair.Value))
		{
			if (!Item->bUnidentified)
			{
				TArray<FBabelPassive> Rolls;
				BabelLoot::Passives(*Item, Rolls);
				const FString Name = GetItemName(Pair.Value);
				for (const FBabelPassive& P : Rolls)
				{
					Out.Add(TPair<FString, FBabelPassive>(Name, P));
				}
			}
		}
		if (const FBabelItemDef* Base = ResolveItem(Pair.Value))
		{
			if (BabelSets::IsDataDriven(Base->Set))
			{
				Sets.AddUnique(Base->Set);
			}
		}
	}
	for (const EBabelSetId Set : Sets)
	{
		const int32 Pieces = CountSetPieces(Set);
		for (const FBabelSetBonusDef* Bonus : BabelSets::Earned(Set, Pieces))
		{
			const FString Source = FString::Printf(TEXT("%s (%d)"), *BabelText::SetName(Set), Bonus->Pieces);
			for (const FBabelPassive& P : Bonus->Passives)
			{
				Out.Add(TPair<FString, FBabelPassive>(Source, P));
			}
		}
	}
	for (const FName& Id : Relics)
	{
		if (const FBabelRelicDef* Relic = BabelVault::Find(Id))
		{
			for (const FBabelPassive& P : Relic->Passives)
			{
				Out.Add(TPair<FString, FBabelPassive>(Relic->Name.ToString(), P));
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Belt

int32 UBabelBuildComponent::GetBeltCapacity() const
{
	return BabelConsumables::BeltSlots(FinalStats.Dexterity);
}

bool UBabelBuildComponent::CanCarry(FName ConsumableId) const
{
	const FBabelConsumableDef* Def = BabelConsumables::Find(ConsumableId);
	if (!Def)
	{
		return false;
	}
	for (const FBabelBeltSlot& Slot : Belt)
	{
		if (Slot.Id == ConsumableId)
		{
			return Slot.Count < Def->MaxStack;
		}
	}
	return Belt.Num() < GetBeltCapacity();
}

bool UBabelBuildComponent::AddConsumable(FName ConsumableId, int32 Count)
{
	const FBabelConsumableDef* Def = BabelConsumables::Find(ConsumableId);
	if (!Def || Count <= 0)
	{
		return false;
	}
	for (FBabelBeltSlot& Slot : Belt)
	{
		if (Slot.Id == ConsumableId)
		{
			if (Slot.Count >= Def->MaxStack)
			{
				return false;
			}
			Slot.Count = FMath::Min(Def->MaxStack, Slot.Count + Count);
			OnBuildChanged.Broadcast();
			return true;
		}
	}
	if (Belt.Num() >= GetBeltCapacity())
	{
		return false;
	}
	FBabelBeltSlot& Slot = Belt.AddDefaulted_GetRef();
	Slot.Id = ConsumableId;
	Slot.Count = FMath::Min(Def->MaxStack, Count);
	OnBuildChanged.Broadcast();
	return true;
}

bool UBabelBuildComponent::TakeConsumable(FName ConsumableId)
{
	for (int32 i = 0; i < Belt.Num(); ++i)
	{
		if (Belt[i].Id == ConsumableId && Belt[i].Count > 0)
		{
			if (--Belt[i].Count <= 0)
			{
				Belt.RemoveAt(i);
				if (SelectedBeltSlot > i || SelectedBeltSlot >= Belt.Num())
				{
					SelectedBeltSlot = FMath::Max(0, SelectedBeltSlot - 1);
				}
			}
			OnBuildChanged.Broadcast();
			return true;
		}
	}
	return false;
}

int32 UBabelBuildComponent::CountConsumable(FName ConsumableId) const
{
	for (const FBabelBeltSlot& Slot : Belt)
	{
		if (Slot.Id == ConsumableId)
		{
			return Slot.Count;
		}
	}
	return 0;
}

FName UBabelBuildComponent::GetBestDraught() const
{
	FName Best;
	float BestHeal = 0.f;
	for (const FBabelBeltSlot& Slot : Belt)
	{
		const FBabelConsumableDef* Def = BabelConsumables::Find(Slot.Id);
		if (Def && Def->IsHealing() && Slot.Count > 0 && Def->Magnitude > BestHeal)
		{
			Best = Slot.Id;
			BestHeal = Def->Magnitude;
		}
	}
	return Best;
}

// ---------------------------------------------------------------------------------------------------------------------
// Vault relics and the Broker's terms

bool UBabelBuildComponent::QualifiesForRelic(FName RelicId) const
{
	const FBabelRelicDef* Def = BabelVault::Find(RelicId);
	return Def && Def->Requirement.IsMetBy(FinalStats);
}

bool UBabelBuildComponent::BuyRelic(FName RelicId, int32 Price)
{
	if (Relics.Contains(RelicId) || !QualifiesForRelic(RelicId) || Gold < Price)
	{
		return false;
	}
	Gold -= Price;
	Relics.Add(RelicId);
	Recalculate();
	return true;
}

int32 UBabelBuildComponent::GetInterestCap() const
{
	int32 Cap = 8;
	for (const FName& Id : Relics)
	{
		if (const FBabelRelicDef* Def = BabelVault::Find(Id))
		{
			Cap += Def->InterestCapBonus;
		}
	}
	Cap += BabelSets::InterestCapBonus(EBabelSetId::UsurersFinery, CountSetPieces(EBabelSetId::UsurersFinery));
	return Cap;
}

float UBabelBuildComponent::GetShopPriceScale() const
{
	int32 Discount = 0;
	for (const FName& Id : Relics)
	{
		if (const FBabelRelicDef* Def = BabelVault::Find(Id))
		{
			Discount += Def->DiscountPct;
		}
	}
	return FMath::Max(0.7f, 1.f - Discount / 100.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Training

EBabelProficiency UBabelBuildComponent::GetWeaponProficiency(EBabelWeaponFamily Family) const
{
	const EBabelProficiency* Rank = WeaponTraining.Find(Family);
	return Rank ? *Rank : EBabelProficiency::Untrained;
}

int32 UBabelBuildComponent::ProficiencyBonus(EBabelProficiency Rank)
{
	switch (Rank)
	{
	case EBabelProficiency::Untrained: return -2;
	case EBabelProficiency::Trained:   return 0;
	case EBabelProficiency::Expert:    return 1;
	case EBabelProficiency::Master:    return 2;
	}
	return 0;
}

void UBabelBuildComponent::TrainWeapon(EBabelWeaponFamily Family)
{
	const EBabelProficiency Current = GetWeaponProficiency(Family);
	if (Current != EBabelProficiency::Master)
	{
		WeaponTraining.Add(Family, static_cast<EBabelProficiency>(static_cast<uint8>(Current) + 1));
		Recalculate();
	}
}

bool UBabelBuildComponent::HasArmorPenalty() const
{
	if (HasSetBonus(EBabelSetId::ZigguratBronze, 4))
	{
		return false;
	}
	for (const TPair<EBabelGearSlot, FName>& Pair : Equipped)
	{
		const FBabelItemDef* Item = ResolveItem(Pair.Value);
		if (Item && static_cast<uint8>(Item->ArmorWeight) > static_cast<uint8>(ArmorWeightTrained))
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Augments

bool UBabelBuildComponent::Qualifies(FName AugmentId) const
{
	const FBabelAugmentDef* Def = BabelCatalog::FindAugment(AugmentId);
	return Def && Def->Requirement.IsMetBy(FinalStats) && BabelAugmentTree::PrerequisitesMet(AugmentId, Augments);
}

bool UBabelBuildComponent::ApplySpellcraftOption(FName Option)
{
	FName Link, Skill, Key;
	if (!BabelSpellcraft::ParseOption(Option, Link, Skill, Key))
	{
		return false;
	}
	if (!Key.IsNone())
	{
		if (!BabelSpellcraft::CanTakeKeystone(Key, Keystones))
		{
			return false;
		}
		Keystones.Add(Key);
		Recalculate();
		return true;
	}
	const FBabelLearnedSkill* Known = FindLearnedSkill(Skill);
	const FBabelLinkDef* Def = BabelSpellcraft::FindLink(Link);
	FBabelWeaponArt Move;
	if (!Known || !Def || !BabelSkills::BuildMove(*Known, Move) || (Def->Fits && !Def->Fits(Move)))
	{
		return false;
	}
	SkillLinks.Add(Skill, Link); // one link per skill: a new one replaces the old
	Recalculate();
	return true;
}

TArray<FName> UBabelBuildComponent::RollSpellcraftOptions(int32 Count, FRandomStream& Rng) const
{
	return BabelSpellcraft::RollOptions(Skills, SkillLinks, Keystones, Count, Rng);
}

void UBabelBuildComponent::AutoSpellcraft(int32 Picks, FRandomStream& Rng)
{
	for (int32 i = 0; i < Picks; ++i)
	{
		const TArray<FName> Options = RollSpellcraftOptions(3, Rng);
		if (Options.Num() == 0)
		{
			return;
		}
		ApplySpellcraftOption(Options[Rng.RandRange(0, Options.Num() - 1)]);
	}
}

int32 UBabelBuildComponent::GetPendingCrossroad() const
{
	return BabelCrossroads::PendingTier(BabelIntrinsics::ForChampion(ChampionId), Level, Crossroads);
}

bool UBabelBuildComponent::TakeCrossroad(FName Road)
{
	if (!BabelCrossroads::CanTake(Road, BabelIntrinsics::ForChampion(ChampionId), Level, Crossroads))
	{
		return false;
	}
	Crossroads.Add(Road);
	Recalculate();
	return true;
}

void UBabelBuildComponent::AutoTakeCrossroads(FRandomStream& Rng)
{
	const EBabelIntrinsic Intrinsic = BabelIntrinsics::ForChampion(ChampionId);
	for (int32 Guard = 0; Guard < BabelCrossroads::NumTiers; ++Guard)
	{
		const int32 Tier = GetPendingCrossroad();
		const TArray<FName> Roads = BabelCrossroads::RoadsAt(Intrinsic, Tier);
		if (Tier == INDEX_NONE || Roads.Num() == 0 || !TakeCrossroad(Roads[Rng.RandRange(0, Roads.Num() - 1)]))
		{
			return;
		}
	}
}

bool UBabelBuildComponent::AddAugment(FName AugmentId)
{
	const FBabelAugmentDef* Def = BabelCatalog::FindAugment(AugmentId);
	if (!Def || !Qualifies(AugmentId) || (!Def->bStackable && Augments.Contains(AugmentId)))
	{
		return false;
	}
	// One augment per action slot: the new one replaces the old, Hades style.
	LastReplacedAugment = BabelAugments::FindSlotConflict(Augments, AugmentId);
	if (!LastReplacedAugment.IsNone())
	{
		Augments.Remove(LastReplacedAugment);
	}
	Augments.Add(AugmentId);
	Recalculate();
	return true;
}

bool UBabelBuildComponent::BreakpointsCarry(EBabelAugmentEffect Effect) const
{
	const TArray<FBabelStatBreakpoint>& All = BabelStatBreakpoints::All();
	for (const int32 Index : ActiveBreakpoints)
	{
		if (All.IsValidIndex(Index) && All[Index].Effects.ContainsByPredicate([Effect](const FBabelAugmentRider& R) { return R.Effect == Effect; }))
		{
			return true;
		}
	}
	return false;
}

bool UBabelBuildComponent::HasAugment(EBabelAugmentEffect Effect) const
{
	if (BreakpointsCarry(Effect))
	{
		return true; // a stat build earns effects too
	}
	for (const FName& Id : Augments)
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
		if (Def && Def->Carries(Effect))
		{
			return true; // a Concord's riders count too
		}
	}
	// Talismans carry the same effects.
	for (const FName& Id : Talismans)
	{
		if (const FBabelTalismanDef* T = BabelEconomyCatalog::FindTalisman(Id))
		{
			for (const FBabelPassive& P : T->Passives)
			{
				if (P.Effect == Effect)
				{
					return true;
				}
			}
		}
	}
	// So does gear: affixes, legendary powers, set bonuses and vault relics.
	TArray<TPair<FString, FBabelPassive>> Gear;
	GatherGearPassives(Gear);
	for (const TPair<FString, FBabelPassive>& Entry : Gear)
	{
		if (Entry.Value.Effect == Effect)
		{
			return true;
		}
	}
	return false;
}

float UBabelBuildComponent::SumAugment(EBabelAugmentEffect Effect) const
{
	float Sum = 0.f;
	const TArray<FBabelStatBreakpoint>& All = BabelStatBreakpoints::All();
	for (const int32 Index : ActiveBreakpoints)
	{
		if (All.IsValidIndex(Index))
		{
			for (const FBabelAugmentRider& R : All[Index].Effects)
			{
				Sum += R.Effect == Effect ? R.Magnitude : 0.f;
			}
		}
	}
	for (const FName& Id : Augments)
	{
		if (const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id))
		{
			Sum += Def->MagnitudeOf(Effect);
		}
	}
	for (const FName& Id : Talismans)
	{
		if (const FBabelTalismanDef* T = BabelEconomyCatalog::FindTalisman(Id))
		{
			for (const FBabelPassive& P : T->Passives)
			{
				if (P.Effect == Effect)
				{
					Sum += P.Magnitude;
				}
			}
		}
	}
	TArray<TPair<FString, FBabelPassive>> Gear;
	GatherGearPassives(Gear);
	for (const TPair<FString, FBabelPassive>& Entry : Gear)
	{
		Sum += Entry.Value.Effect == Effect ? Entry.Value.Magnitude : 0.f;
	}
	return Sum;
}

void UBabelBuildComponent::GatherPassives(TArray<TPair<FString, FBabelPassive>>& Out, bool bWithBreakpoints) const
{
	if (bWithBreakpoints)
	{
		const TArray<FBabelStatBreakpoint>& All = BabelStatBreakpoints::All();
		for (const int32 Index : ActiveBreakpoints)
		{
			if (All.IsValidIndex(Index))
			{
				for (const FBabelAugmentRider& R : All[Index].Effects)
				{
					Out.Add(TPair<FString, FBabelPassive>(All[Index].Name.ToString(), FBabelPassive::Make(R.Effect, R.Magnitude)));
				}
			}
		}
	}
	for (const FName& Id : Augments)
	{
		if (const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Id))
		{
			Out.Add(TPair<FString, FBabelPassive>(Aug->Name.ToString(), FBabelPassive::Make(Aug->Effect, Aug->Magnitude, Aug->Stat)));
			for (const FBabelAugmentRider& R : Aug->Riders)
			{
				Out.Add(TPair<FString, FBabelPassive>(Aug->Name.ToString(), FBabelPassive::Make(R.Effect, R.Magnitude)));
			}
		}
	}
	for (const FName& Id : Talismans)
	{
		if (const FBabelTalismanDef* T = BabelEconomyCatalog::FindTalisman(Id))
		{
			for (const FBabelPassive& P : T->Passives)
			{
				Out.Add(TPair<FString, FBabelPassive>(T->Name.ToString(), P));
			}
		}
	}
	GatherGearPassives(Out);
}

// ---------------------------------------------------------------------------------------------------------------------
// Economy

void UBabelBuildComponent::AddGold(int32 Amount)
{
	Gold = FMath::Max(0, Gold + Amount);
	OnBuildChanged.Broadcast();
}

bool UBabelBuildComponent::SpendGold(int32 Amount)
{
	if (Amount < 0 || Gold < Amount)
	{
		return false;
	}
	Gold -= Amount;
	OnBuildChanged.Broadcast();
	return true;
}

int32 UBabelBuildComponent::GetTalismanPrice(FName TalismanId) const
{
	return BabelEconomy::BuildPrice(TalismanId, Talismans);
}

bool UBabelBuildComponent::BuyTalisman(FName TalismanId)
{
	const FBabelTalismanDef* Def = BabelEconomyCatalog::FindTalisman(TalismanId);
	if (!Def)
	{
		return false;
	}
	TArray<int32> Used;
	const int32 Price = BabelEconomy::BuildPrice(TalismanId, Talismans, &Used);
	// Room after the components are used up.
	if (Talismans.Num() - Used.Num() >= BabelEconomy::MaxTalismans || Gold < Price)
	{
		return false;
	}
	Gold -= Price;
	Used.Sort([](int32 A, int32 B) { return A > B; });
	for (int32 Index : Used)
	{
		Talismans.RemoveAt(Index);
	}
	Talismans.Add(TalismanId);
	Recalculate();
	return true;
}

int32 UBabelBuildComponent::SellTalisman(int32 Index)
{
	if (!Talismans.IsValidIndex(Index))
	{
		return 0;
	}
	const int32 Refund = BabelEconomy::SellPrice(Talismans[Index]);
	Talismans.RemoveAt(Index);
	Gold += Refund;
	Recalculate();
	return Refund;
}

void UBabelBuildComponent::AutoBuyTalismans(int32 Budget, FRandomStream& Rng)
{
	Gold += Budget;
	// A rival builds like a player would: finish what it started, otherwise start something new.
	for (int32 Guard = 0; Guard < 8; ++Guard)
	{
		TArray<FName> Affordable;
		for (const FBabelTalismanDef& T : BabelEconomyCatalog::Talismans())
		{
			if (T.Tier == EBabelTalismanTier::Finished && GetTalismanPrice(T.Id) <= Gold && !Talismans.Contains(T.Id))
			{
				Affordable.Add(T.Id);
			}
		}
		if (Affordable.Num() == 0 || !BuyTalisman(Affordable[Rng.RandRange(0, Affordable.Num() - 1)]))
		{
			break;
		}
	}
	Gold = 0;
}

bool UBabelBuildComponent::QualifiesForUltimate(FName UltimateId) const
{
	const FBabelUltimateDef* Def = BabelEconomyCatalog::FindUltimate(UltimateId);
	return Def && Def->Requirement.IsMetBy(FinalStats);
}

void UBabelBuildComponent::SetUltimate(FName UltimateId)
{
	if (BabelEconomyCatalog::FindUltimate(UltimateId))
	{
		Ultimate = UltimateId;
		Recalculate();
	}
}

TArray<FName> UBabelBuildComponent::RollUltimateChoices(int32 Count, FRandomStream& Rng) const
{
	TArray<FName> Qualified, Rest;
	for (const FBabelUltimateDef& U : BabelEconomyCatalog::Ultimates())
	{
		if (U.Id == Ultimate)
		{
			continue;
		}
		(U.Requirement.IsMetBy(FinalStats) ? Qualified : Rest).Add(U.Id);
	}
	// Shuffle each pool, qualified first; nobody is left without a choice.
	for (TArray<FName>* Pool : { &Qualified, &Rest })
	{
		for (int32 i = Pool->Num() - 1; i > 0; --i)
		{
			Pool->Swap(i, Rng.RandRange(0, i));
		}
	}
	TArray<FName> Out = Qualified;
	if (Out.Num() < Count)
	{
		Out.Append(Rest);
	}
	if (Out.Num() > Count)
	{
		Out.SetNum(Count);
	}
	return Out;
}

TArray<FName> UBabelBuildComponent::RollAugmentChoices(int32 Count, EBabelForce FloorForce, FRandomStream& Rng, int32 FloorIndex) const
{
	struct FCandidate { FName Id; float Weight; };
	TArray<FCandidate> Pool;
	for (const FBabelAugmentDef& Def : BabelCatalog::Augments())
	{
		if (Def.bNeedsSpells || Def.IsTrophy() || !Def.Requirement.IsMetBy(FinalStats))
		{
			continue; // trophies only come from the guardian that guards them
		}
		if (!BabelAugmentTree::PrerequisitesMet(Def.Id, Augments))
		{
			continue; // the tree: plant the seed first
		}
		// Rarity tier: rarer augments open on later floors, and LUCK leans the offer toward them.
		float TierScale = 1.f;
		if (FloorIndex >= 0)
		{
			TierScale = BabelAugmentTree::TierWeight(BabelAugmentTree::Tier(Def), FloorIndex, FinalStats.Luck);
			if (TierScale <= 0.f)
			{
				continue;
			}
		}
		if (!Def.bStackable && Augments.Contains(Def.Id))
		{
			continue;
		}
		if (FMath::IsNearlyZero(Def.Magnitude) && Def.Riders.Num() == 0 && BreakpointsCarry(Def.Effect))
		{
			continue; // your stats already do this
		}
		if (BabelAugments::IsConcord(Def))
		{
			// Concords only show up once you've leaned into both forces, and then they show up a lot: they're the
			// payoff for mixing, so they shouldn't hide behind the floor's force.
			if (BabelAugments::IsConcordUnlocked(Def, Augments))
			{
				Pool.Add({ Def.Id, 2.5f * TierScale });
			}
			continue;
		}
		float Weight = Def.Force == FloorForce ? 3.f : (Def.Force == EBabelForce::Neutral ? 1.f : 0.5f);
		if (BabelAugments::IsFiller(Def.Effect))
		{
			Weight *= 0.5f; // numbers are fine, but how you fight comes first
		}
		else if (BabelAugments::SlotOf(Def) != EBabelAugmentSlot::None)
		{
			Weight *= 1.3f;
		}
		if (Def.Requirement.NumStatsRequired() >= 2)
		{
			Weight *= 1.5f; // build-defining picks should show up when you've earned them
		}
		if (BabelAugmentTree::Prerequisites(Def.Id).Num() > 0)
		{
			Weight *= 1.6f; // you planted the seed: the branch it opened should show up soon
		}
		Pool.Add({ Def.Id, Weight * TierScale });
	}

	TArray<FName> Picks;
	bool bHasFiller = false;
	bool bHasConcord = false;
	while (Picks.Num() < Count && Pool.Num() > 0)
	{
		if (bHasConcord)
		{
			// One Concord per offer: it should feel like an event, not a menu.
			Pool.RemoveAll([](const FCandidate& C)
			{
				const FBabelAugmentDef* D = BabelCatalog::FindAugment(C.Id);
				return D && BabelAugments::IsConcord(*D);
			});
			if (Pool.Num() == 0)
			{
				break;
			}
		}
		if (bHasFiller)
		{
			// Never two plain stat bumps in one offer.
			Pool.RemoveAll([](const FCandidate& C)
			{
				const FBabelAugmentDef* D = BabelCatalog::FindAugment(C.Id);
				return D && BabelAugments::IsFiller(D->Effect);
			});
			if (Pool.Num() == 0)
			{
				break;
			}
		}
		float Total = 0.f;
		for (const FCandidate& C : Pool) { Total += C.Weight; }
		float Roll = Rng.FRandRange(0.f, Total);
		int32 Chosen = Pool.Num() - 1;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			Roll -= Pool[i].Weight;
			if (Roll <= 0.f)
			{
				Chosen = i;
				break;
			}
		}
		Picks.Add(Pool[Chosen].Id);
		if (const FBabelAugmentDef* Picked = BabelCatalog::FindAugment(Pool[Chosen].Id))
		{
			bHasFiller |= BabelAugments::IsFiller(Picked->Effect);
			bHasConcord |= BabelAugments::IsConcord(*Picked);
		}
		Pool.RemoveAtSwap(Chosen);
	}
	return Picks;
}

FName UBabelBuildComponent::RollAugmentOfTier(EBabelRarity Tier, EBabelForce FloorForce, FRandomStream& Rng) const
{
	TArray<FName> Ids;
	TArray<float> Weights;
	float Total = 0.f;
	for (const FBabelAugmentDef& Def : BabelCatalog::Augments())
	{
		if (Def.bNeedsSpells || Def.IsTrophy() || BabelAugmentTree::Tier(Def) != Tier || !Qualifies(Def.Id))
		{
			continue;
		}
		if (!Def.bStackable && Augments.Contains(Def.Id))
		{
			continue;
		}
		if (BabelAugments::IsConcord(Def) && !BabelAugments::IsConcordUnlocked(Def, Augments))
		{
			continue;
		}
		const float W = Def.Force == FloorForce ? 2.f : 1.f;
		Ids.Add(Def.Id);
		Weights.Add(W);
		Total += W;
	}
	float Roll = Rng.FRandRange(0.f, Total);
	for (int32 i = 0; i < Ids.Num(); ++i)
	{
		Roll -= Weights[i];
		if (Roll <= 0.f)
		{
			return Ids[i];
		}
	}
	return Ids.Num() ? Ids.Last() : NAME_None;
}

float UBabelBuildComponent::GetGoldFindPct() const
{
	return SumAugment(EBabelAugmentEffect::GoldFind) + BabelEconomy::LuckGoldFindPct(FinalStats.Luck);
}

TArray<FName> UBabelBuildComponent::RollGearChoices(int32 Count, FRandomStream& Rng) const
{
	struct FCandidate { FName Id; float Weight; };
	TArray<FCandidate> Pool;
	for (const FBabelItemDef& Item : BabelCatalog::Items())
	{
		if (Item.Id == TEXT("ClawsAndBite") || Bag.Contains(Item.Id))
		{
			continue;
		}
		bool bEquipped = false;
		for (const TPair<EBabelGearSlot, FName>& Pair : Equipped)
		{
			bEquipped |= Pair.Value == Item.Id;
		}
		if (bEquipped)
		{
			continue;
		}
		FString Reason;
		const float Weight = CanEquip(Item.Id, Reason) ? 3.f : 1.f;
		Pool.Add({ Item.Id, Weight * (Item.Rarity == EBabelRarity::Epic ? 0.5f : 1.f) });
	}

	TArray<FName> Picks;
	while (Picks.Num() < Count && Pool.Num() > 0)
	{
		float Total = 0.f;
		for (const FCandidate& C : Pool) { Total += C.Weight; }
		float Roll = Rng.FRandRange(0.f, Total);
		int32 Chosen = Pool.Num() - 1;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			Roll -= Pool[i].Weight;
			if (Roll <= 0.f)
			{
				Chosen = i;
				break;
			}
		}
		Picks.Add(Pool[Chosen].Id);
		Pool.RemoveAtSwap(Chosen);
	}
	return Picks;
}

// ---------------------------------------------------------------------------------------------------------------------
// Derived numbers

float UBabelBuildComponent::GetDefenseRating(EBabelDamageType Type) const
{
	switch (Type)
	{
	case EBabelDamageType::Physical: return Armor;
	case EBabelDamageType::Crushing: return PoiseDefense;
	case EBabelDamageType::Mystical: return Ward;
	}
	return 0.f;
}

void UBabelBuildComponent::AddLine(const FString& Source, const FString& What, float Value)
{
	FBabelModifierLine Line;
	Line.Source = Source;
	Line.What = What;
	Line.Value = Value;
	Modifiers.Add(Line);
}

void UBabelBuildComponent::AddStatModifier(const FString& Source, EBabelStat Stat, int32 Amount)
{
	switch (Stat)
	{
	case EBabelStat::Strength:     FinalStats.Strength += Amount; break;
	case EBabelStat::Dexterity:    FinalStats.Dexterity += Amount; break;
	case EBabelStat::Intelligence: FinalStats.Intelligence += Amount; break;
	case EBabelStat::Luck:         FinalStats.Luck += Amount; break;
	}
	AddLine(Source, BabelText::StatShort(Stat), Amount);
}

void UBabelBuildComponent::Recalculate()
{
	Modifiers.Reset();
	FinalStats = BaseStats;
	Armor = 0.f;
	PoiseDefense = 0.f;
	Ward = 0.f;

	const FBabelChampionDef* Def = GetChampion();

	// 1. Gear: stat bonuses and defense ratings.
	for (const TPair<EBabelGearSlot, FName>& Pair : Equipped)
	{
		const FBabelItemDef* Item = ResolveItem(Pair.Value);
		if (!Item)
		{
			continue;
		}
		const FString Name = GetItemName(Pair.Value);
		for (const FBabelStatBonus& Bonus : Item->StatBonuses)
		{
			AddStatModifier(Name, Bonus.Stat, Bonus.Amount);
		}
		if (Item->Armor)        { Armor += Item->Armor;              AddLine(Name, TEXT("Armor"), Item->Armor); }
		if (Item->PoiseRating)  { PoiseDefense += Item->PoiseRating; AddLine(Name, TEXT("Poise"), Item->PoiseRating); }
		if (Item->Ward)         { Ward += Item->Ward;                AddLine(Name, TEXT("Ward"), Item->Ward); }
	}

	// 2. Set bonuses (2-piece).
	if (HasSetBonus(EBabelSetId::ZigguratBronze, 2))  { AddStatModifier(TEXT("Ziggurat Bronze (2)"), EBabelStat::Strength, 1); }
	if (HasSetBonus(EBabelSetId::AncestorsBreath, 2)) { AddStatModifier(TEXT("Ancestor's Breath (2)"), EBabelStat::Luck, 1); }
	if (HasSetBonus(EBabelSetId::SeraphsVigil, 2))    { Armor += 15.f; AddLine(TEXT("Seraph's Vigil (2)"), TEXT("Armor"), 15.f); }

	// 3. Augments.
	float BonusHealth = 0.f;
	float BonusPoise = 0.f;
	float RegenBonus = 0.f;
	int32 KeenEdge = 0;
	RiposteMultiplier = 1.5f;
	TArray<TPair<FString, FBabelPassive>> Passives;
	GatherPassives(Passives, false); // breakpoints come after, once the stats are final
	auto ApplyPassive = [&](const FString& Name, const FBabelPassive* Aug)
	{
		switch (Aug->Effect)
		{
		case EBabelAugmentEffect::StatBoost:   AddStatModifier(Name, Aug->Stat, FMath::RoundToInt(Aug->Magnitude)); break;
		case EBabelAugmentEffect::IronSkin:    Armor += Aug->Magnitude; AddLine(Name, TEXT("Armor"), Aug->Magnitude); break;
		case EBabelAugmentEffect::StoneStance: PoiseDefense += Aug->Magnitude; AddLine(Name, TEXT("Poise"), Aug->Magnitude); break;
		case EBabelAugmentEffect::RuneWard:    Ward += Aug->Magnitude; AddLine(Name, TEXT("Ward"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Vigor:       BonusHealth += Aug->Magnitude; AddLine(Name, TEXT("Max HP"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Unshakable:  BonusPoise += Aug->Magnitude; AddLine(Name, TEXT("Max poise"), Aug->Magnitude); break;
		case EBabelAugmentEffect::SecondWind:  RegenBonus += Aug->Magnitude; AddLine(Name, TEXT("Stamina regen %"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Riposteur:   RiposteMultiplier += Aug->Magnitude / 100.f; AddLine(Name, TEXT("Riposte x"), Aug->Magnitude / 100.f); break;
		case EBabelAugmentEffect::KeenEdge:    KeenEdge += FMath::RoundToInt(Aug->Magnitude); AddLine(Name, TEXT("Crit range"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Lifesteal:   AddLine(Name, TEXT("Lifesteal %"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Thorns:      AddLine(Name, TEXT("Thorns"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Bash:        AddLine(Name, TEXT("Bash %"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Cleave:      AddLine(Name, TEXT("Cleave %"), Aug->Magnitude); break;
		case EBabelAugmentEffect::Swiftness:   AddLine(Name, TEXT("Move speed %"), Aug->Magnitude); break;
		case EBabelAugmentEffect::GoldFind:    AddLine(Name, TEXT("Gold find %"), Aug->Magnitude); break;
		case EBabelAugmentEffect::WrathGain:   AddLine(Name, TEXT("Wrath gain %"), Aug->Magnitude); break;
		default: break;
		}
	};
	for (const TPair<FString, FBabelPassive>& Entry : Passives)
	{
		ApplyPassive(Entry.Key, &Entry.Value);
	}

	// 3b. Stat breakpoints: what these stats have earned (Diablo-style stat builds). They never grant stats.
	ActiveBreakpoints = BabelStatBreakpoints::ActiveFor(FinalStats);
	for (const int32 Index : ActiveBreakpoints)
	{
		const FBabelStatBreakpoint& B = BabelStatBreakpoints::All()[Index];
		for (const FBabelAugmentRider& R : B.Effects)
		{
			const FBabelPassive P = FBabelPassive::Make(R.Effect, R.Magnitude);
			ApplyPassive(B.Name.ToString(), &P);
		}
	}

	// 4. Stats feed defense: STR hardens poise, INT strengthens ward (design doc: Poise from heavy armor and STR, Ward from trinkets and INT).
	const int32 StrMod = FBabelStats::Modifier(FinalStats.Strength);
	const int32 DexMod = FBabelStats::Modifier(FinalStats.Dexterity);
	const int32 IntMod = FBabelStats::Modifier(FinalStats.Intelligence);
	const int32 LuckMod = FBabelStats::Modifier(FinalStats.Luck);
	if (StrMod > 0) { PoiseDefense += StrMod * 5.f; AddLine(TEXT("STR"), TEXT("Poise"), StrMod * 5.f); }
	if (IntMod > 0) { Ward += IntMod * 5.f;         AddLine(TEXT("INT"), TEXT("Ward"), IntMod * 5.f); }

	// 5. Vitals. HP grows per level with STR (design doc: 10 + STR mod per level, on the demo's x5 HP scale).
	const float BaseHp = Def ? Def->BaseHealth : 90.f;
	MaxHealth = BaseHp + StrMod * 6.f + (Level - 1) * (10.f + StrMod * 2.f) + BonusHealth;
	MaxStamina = 70.f + FinalStats.Dexterity * 3.f;
	MaxPoise = 30.f + FinalStats.Strength * 2.f + BonusPoise;
	StaminaRegenScale = 1.f + RegenBonus / 100.f + DexMod * 0.03f;
	if (HasArmorPenalty())
	{
		StaminaRegenScale *= 0.75f;
		AddLine(TEXT("Untrained armor"), TEXT("Stamina regen %"), -25.f);
	}

	// 6. Crit range: natural 20, widened by LUCK 16+ and Keen Edge, never wider than 17-20.
	CritThreshold = FMath::Clamp(20 - (FinalStats.Luck >= 16 ? 1 : 0) - KeenEdge, 17, 20);
	if (FinalStats.Luck >= 16) { AddLine(TEXT("LUCK 16+"), TEXT("Crit range"), 1.f); }

	(void)LuckMod;
	OnBuildChanged.Broadcast();
}

void UBabelBuildComponent::BuildAttacks(TArray<FBabelAttack>& OutLightCombo, FBabelAttack& OutHeavy) const
{
	FBabelWeaponProfile W;
	FText WeaponName = NSLOCTEXT("Babel", "Fists", "fists");
	if (const FBabelItemDef* Item = GetWeaponItem())
	{
		W = Item->Weapon;
		WeaponName = Item->Name;
	}

	const EBabelProficiency Rank = GetWeaponProficiency(W.Family);
	float Speed = 1.f;
	switch (Rank)
	{
	case EBabelProficiency::Untrained: Speed = 1.2f; break;
	case EBabelProficiency::Trained:   Speed = 1.f; break;
	case EBabelProficiency::Expert:    Speed = 0.95f; break;
	case EBabelProficiency::Master:    Speed = 0.9f; break;
	}

	// Expert and above: one die step up (d4 -> d6 -> d8 -> d10 -> d12).
	int32 Sides = W.DiceSides;
	if (static_cast<uint8>(Rank) >= static_cast<uint8>(EBabelProficiency::Expert) && Sides < 12)
	{
		Sides += 2;
	}

	const bool bRanged = W.ArcDegrees < 20.f;
	OutLightCombo.Reset();
	for (int32 i = 0; i < W.ComboLength; ++i)
	{
		const bool bFinisher = W.ComboLength > 1 && i == W.ComboLength - 1;
		FBabelAttack A;
		A.DisplayName = WeaponName;
		A.BaseDamage = W.BaseDamage;
		A.DiceCount = W.DiceCount;
		A.DiceSides = Sides;
		A.DamageType = W.DamageType;
		A.ScalingStat = W.ScalingStat;
		A.StaminaCost = W.StaminaPerSwing * (bFinisher ? 1.2f : 1.f);
		A.Windup = W.SwingTime * 0.4f * Speed * (bFinisher ? 1.25f : (i == 1 ? 0.85f : 1.f));
		A.Recovery = W.SwingTime * 0.6f * Speed * (bFinisher ? 1.3f : 1.f);
		A.ChainWindow = bFinisher ? 0.15f : 0.2f;
		A.Range = W.Range;
		A.ArcDegrees = W.ArcDegrees * (i == 1 ? 1.1f : 1.f);
		A.LungeDistance = bRanged ? 0.f : (bFinisher ? 90.f : 45.f);
		A.PoiseDamage = W.PoiseDamage * (bFinisher ? 1.6f : 1.f);
		A.Knockback = bFinisher ? 260.f : 120.f;
		A.HitsPerSwing = W.HitsPerSwing;
		A.OnHitStatus = W.OnHitStatus;
		OutLightCombo.Add(A);
	}

	OutHeavy = FBabelAttack();
	OutHeavy.DisplayName = WeaponName;
	OutHeavy.BaseDamage = W.BaseDamage + 2;
	OutHeavy.DiceCount = W.DiceCount;
	OutHeavy.DiceSides = Sides;
	OutHeavy.DamageType = W.HeavyDamageType;
	OutHeavy.ScalingStat = W.ScalingStat;
	OutHeavy.StaminaCost = W.StaminaPerSwing * 1.8f;
	OutHeavy.Windup = W.SwingTime * 0.95f * Speed;
	OutHeavy.Recovery = W.SwingTime * 0.95f * Speed;
	OutHeavy.ChainWindow = 0.15f;
	OutHeavy.Range = W.Range * (bRanged ? 1.f : 1.05f);
	OutHeavy.ArcDegrees = W.ArcDegrees * 0.85f;
	OutHeavy.LungeDistance = bRanged ? 0.f : 80.f;
	OutHeavy.PoiseDamage = W.PoiseDamage * 2.8f;
	OutHeavy.Knockback = 380.f;
	OutHeavy.GuardDamage = 1.6f;
	OutHeavy.bHyperArmor = true;
	OutHeavy.bIsHeavy = true;
	OutHeavy.HitsPerSwing = 1;
	// Heavies always land their weapon's status if it has one, at least half the time.
	OutHeavy.OnHitStatus = W.OnHitStatus;
	if (OutHeavy.OnHitStatus.IsSet())
	{
		OutHeavy.OnHitStatus.Chance = FMath::Max(0.5f, OutHeavy.OnHitStatus.Chance);
	}
}

void UBabelBuildComponent::BuildWeaponArt(FBabelWeaponArt& Out) const
{
	Out = FBabelWeaponArt();

	FBabelWeaponProfile W;
	if (const FBabelItemDef* Item = GetWeaponItem())
	{
		W = Item->Weapon;
	}
	else
	{
		W.Family = EBabelWeaponFamily::None;
		W.BaseDamage = 2;
		W.DiceSides = 4;
	}
	const EBabelProficiency Rank = GetWeaponProficiency(W.Family);
	if (Rank == EBabelProficiency::Untrained && W.Family != EBabelWeaponFamily::None)
	{
		return; // the design doc's untrained rule: basic attack only
	}

	// The art hits like a strong heavy of the same weapon, then each kind tunes it.
	FBabelAttack Hit;
	Hit.BaseDamage = W.BaseDamage + 3;
	Hit.DiceCount = FMath::Max(1, W.DiceCount);
	Hit.DiceSides = W.DiceSides;
	Hit.DamageType = W.HeavyDamageType;
	Hit.ScalingStat = W.ScalingStat;
	Hit.PoiseDamage = W.PoiseDamage * 3.f;
	Hit.Knockback = 450.f;
	Hit.bIsHeavy = true;
	Hit.bUnparryable = true;
	Hit.OnHitStatus = W.OnHitStatus;
	if (Hit.OnHitStatus.IsSet())
	{
		Hit.OnHitStatus.Chance = 1.f; // arts always land the weapon's status
	}

	auto Shape = [](EBabelTelegraphShape S, float Radius, float Length = 0.f, float Width = 0.f, float Inner = 0.f, float Cone = 45.f)
	{
		FBabelShapeParams P;
		P.Shape = S;
		P.Radius = Radius;
		P.Length = Length;
		P.Width = Width;
		P.InnerRadius = Inner;
		P.ConeHalfAngle = Cone;
		return P;
	};

	switch (W.Family)
	{
	case EBabelWeaponFamily::Blades:
		if (W.Shape == EBabelWeaponShape::Quick)
		{
			Out.Name = NSLOCTEXT("Babel", "ShadowStep", "Shadow Step");
			Out.Description = NSLOCTEXT("Babel", "ShadowStepD", "Dash through enemies with i-frames, cutting everything you pass.");
			Out.Kind = EBabelArtKind::Dash;
			Out.Shape = Shape(EBabelTelegraphShape::Line, 0.f, 480.f, 150.f);
			Out.TravelDistance = 480.f;
			Out.Windup = 0.1f;
			Out.Recovery = 0.3f;
			Out.Cooldown = 6.f;
			Out.StaminaCost = 24.f;
			Hit.DiceCount += 1;
			Hit.DamageType = W.DamageType;
		}
		else
		{
			Out.Name = NSLOCTEXT("Babel", "KilnCleave", "Kiln Cleave");
			Out.Description = NSLOCTEXT("Babel", "KilnCleaveD", "Wind up, then a full spin that hits everything around you. Hyper armor.");
			Out.Kind = EBabelArtKind::Burst;
			Out.Shape = Shape(EBabelTelegraphShape::Circle, 290.f);
			Out.Windup = 0.55f;
			Out.Recovery = 0.65f;
			Out.Cooldown = 8.f;
			Out.StaminaCost = 34.f;
			Out.bHyperArmor = true;
			Hit.DiceCount += 1;
			Hit.DamageType = W.DamageType;
		}
		break;

	case EBabelWeaponFamily::Blunt:
		Out.Name = NSLOCTEXT("Babel", "Earthsplitter", "Earthsplitter");
		Out.Description = NSLOCTEXT("Babel", "EarthsplitterD", "Slam the ground: a crushing shockwave races ahead in a line.");
		Out.Kind = EBabelArtKind::Wave;
		Out.Shape = Shape(EBabelTelegraphShape::Line, 0.f, 780.f, 170.f);
		Out.Windup = 0.6f;
		Out.Recovery = 0.7f;
		Out.Cooldown = 9.f;
		Out.StaminaCost = 36.f;
		Out.bHyperArmor = true;
		Hit.BaseDamage += 1;
		Hit.DamageType = EBabelDamageType::Crushing;
		Hit.PoiseDamage *= 1.3f;
		break;

	case EBabelWeaponFamily::Polearms:
		Out.Name = NSLOCTEXT("Babel", "Skewer", "Skewer");
		Out.Description = NSLOCTEXT("Babel", "SkewerD", "Lunge with a long thrust that pierces a line and sunders armor.");
		Out.Kind = EBabelArtKind::Thrust;
		Out.Shape = Shape(EBabelTelegraphShape::Line, 0.f, 460.f, 100.f);
		Out.TravelDistance = 220.f;
		Out.Windup = 0.35f;
		Out.Recovery = 0.55f;
		Out.Cooldown = 6.f;
		Out.StaminaCost = 26.f;
		Hit.BaseDamage += 2;
		Hit.DamageType = EBabelDamageType::Physical;
		Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
		break;

	case EBabelWeaponFamily::Focus:
		Out.Name = NSLOCTEXT("Babel", "ArcaneVolley", "Arcane Volley");
		Out.Description = NSLOCTEXT("Babel", "ArcaneVolleyD", "Three seeking bolts of mystical force.");
		Out.Kind = EBabelArtKind::Volley;
		Out.Count = 3;
		Out.Spread = 26.f;
		Out.ProjectileSpeed = 1500.f;
		Out.HomingRate = 120.f;
		Out.Windup = 0.3f;
		Out.Recovery = 0.4f;
		Out.Cooldown = 6.f;
		Out.StaminaCost = 26.f;
		Hit.BaseDamage = W.BaseDamage;
		Hit.DamageType = EBabelDamageType::Mystical;
		Hit.PoiseDamage = 15.f;
		Hit.Knockback = 150.f;
		break;

	case EBabelWeaponFamily::Cards:
		Out.Name = NSLOCTEXT("Babel", "FiftyTwoPickup", "Fifty-Two Pickup");
		Out.Description = NSLOCTEXT("Babel", "FiftyTwoPickupD", "Fling five cards in a fan. Each rolls its own dice.");
		Out.Kind = EBabelArtKind::Volley;
		Out.Count = 5;
		Out.Spread = 50.f;
		Out.ProjectileSpeed = 1700.f;
		Out.Windup = 0.25f;
		Out.Recovery = 0.45f;
		Out.Cooldown = 7.f;
		Out.StaminaCost = 28.f;
		Hit.BaseDamage = W.BaseDamage;
		Hit.DamageType = EBabelDamageType::Mystical;
		Hit.PoiseDamage = 10.f;
		Hit.Knockback = 100.f;
		break;

	case EBabelWeaponFamily::Bows:
	case EBabelWeaponFamily::Thrown:
		Out.Name = NSLOCTEXT("Babel", "Barrage", "Barrage");
		Out.Description = NSLOCTEXT("Babel", "BarrageD", "Four quick shots in a tight spread.");
		Out.Kind = EBabelArtKind::Volley;
		Out.Count = 4;
		Out.Spread = 16.f;
		Out.ProjectileSpeed = 2000.f;
		Out.Windup = 0.25f;
		Out.Recovery = 0.4f;
		Out.Cooldown = 7.f;
		Out.StaminaCost = 26.f;
		Hit.BaseDamage = W.BaseDamage;
		Hit.DamageType = W.DamageType;
		Hit.PoiseDamage = 12.f;
		Hit.Knockback = 120.f;
		break;

	case EBabelWeaponFamily::Instruments:
		Out.Name = NSLOCTEXT("Babel", "Discord", "Discord");
		Out.Description = NSLOCTEXT("Babel", "DiscordD", "A ring of clashing tongues around you that chills everything it touches.");
		Out.Kind = EBabelArtKind::Nova;
		Out.Shape = Shape(EBabelTelegraphShape::Ring, 480.f, 0.f, 0.f, 110.f);
		Out.Windup = 0.45f;
		Out.Recovery = 0.5f;
		Out.Cooldown = 9.f;
		Out.StaminaCost = 30.f;
		Hit.DamageType = EBabelDamageType::Mystical;
		Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
		break;

	case EBabelWeaponFamily::Natural:
		Out.Name = NSLOCTEXT("Babel", "TailSweep", "Tail Sweep");
		Out.Description = NSLOCTEXT("Babel", "TailSweepD", "A heavy sweep that hurls everything around you away.");
		Out.Kind = EBabelArtKind::Burst;
		Out.Shape = Shape(EBabelTelegraphShape::Circle, 250.f);
		Out.Windup = 0.4f;
		Out.Recovery = 0.5f;
		Out.Cooldown = 6.f;
		Out.StaminaCost = 26.f;
		Out.bHyperArmor = true;
		Hit.DamageType = EBabelDamageType::Crushing;
		Hit.Knockback = 800.f;
		break;

	case EBabelWeaponFamily::None:
	default:
		Out.Name = NSLOCTEXT("Babel", "ShoulderCharge", "Shoulder Charge");
		Out.Description = NSLOCTEXT("Babel", "ShoulderChargeD", "Barrel forward through anything in the way.");
		Out.Kind = EBabelArtKind::Dash;
		Out.Shape = Shape(EBabelTelegraphShape::Line, 0.f, 320.f, 160.f);
		Out.TravelDistance = 320.f;
		Out.Windup = 0.15f;
		Out.Recovery = 0.4f;
		Out.Cooldown = 6.f;
		Out.StaminaCost = 22.f;
		Hit.DamageType = EBabelDamageType::Crushing;
		break;
	}

	Hit.DisplayName = Out.Name;
	Out.Hit = Hit;

	// Training sharpens the art; Art Mastery stacks on top.
	float CooldownScale = 1.f;
	if (Rank == EBabelProficiency::Expert)
	{
		CooldownScale = 0.85f;
	}
	else if (Rank == EBabelProficiency::Master)
	{
		CooldownScale = 0.75f;
	}
	CooldownScale *= FMath::Max(0.25f, 1.f - SumAugment(EBabelAugmentEffect::ArtMastery) / 100.f);
	Out.Cooldown *= CooldownScale;
}

FBabelRollContext UBabelBuildComponent::MakeRollContext(const FBabelAttack& Attack) const
{
	FBabelRollContext Ctx;
	const FBabelWeaponProfile* W = GetWeapon();

	Ctx.bHeavyAttack = Attack.bIsHeavy;
	Ctx.bSwingyWeapon = W && W->Shape == EBabelWeaponShape::Swingy;
	Ctx.bLoadedDie = HasAugment(EBabelAugmentEffect::LoadedDie);
	Ctx.bSecondChance = HasAugment(EBabelAugmentEffect::SecondChance);
	Ctx.bWeightedDice = HasAugment(EBabelAugmentEffect::WeightedDice);
	Ctx.bSixesExplode = HasAugment(EBabelAugmentEffect::SixesExplode);
	Ctx.bHeavyHand = HasAugment(EBabelAugmentEffect::HeavyHand);
	Ctx.bBrutalRolls = HasAugment(EBabelAugmentEffect::BrutalRolls);
	Ctx.ProficiencyBonus = ProficiencyBonus(GetWeaponProficiency(W ? W->Family : EBabelWeaponFamily::None));
	Ctx.FlatBonus = W ? W->FlatBonusDamage : 0;
	Ctx.CritThreshold = CritThreshold;
	if (Attack.bIsSkill)
	{
		Ctx.CritThreshold = FMath::Max(2, Ctx.CritThreshold - FMath::RoundToInt(SumAugment(EBabelAugmentEffect::KeenMind)));
	}

	if (HasAugment(EBabelAugmentEffect::Spellblade))
	{
		Ctx.ExtraDiceSides.Add(6);
		Ctx.ExtraDiceLabels.Add(TEXT("spellblade"));
	}
	if (Attack.bIsHeavy && HasSetBonus(EBabelSetId::InfernalContract, 2))
	{
		Ctx.ExtraDiceSides.Add(6);
		Ctx.ExtraDiceLabels.Add(TEXT("infernal"));
	}
	return Ctx;
}

float UBabelBuildComponent::AverageHit(const FBabelAttack& Attack) const
{
	const FBabelRollContext Ctx = MakeRollContext(Attack);
	float Extra = 0.f;
	for (const int32 Sides : Ctx.ExtraDiceSides)
	{
		Extra += (Sides + 1) * 0.5f;
	}
	return BabelDice::AverageHit(Attack, FinalStats, Ctx.ProficiencyBonus, Ctx.FlatBonus, BabelDice::CritChance(CritThreshold)) + Extra;
}

// ---------------------------------------------------------------------------------------------------------------------
// Skills

const FBabelLearnedSkill* UBabelBuildComponent::FindLearnedSkill(FName SkillId) const
{
	return Skills.FindByPredicate([SkillId](const FBabelLearnedSkill& S) { return S.Id == SkillId; });
}

bool UBabelBuildComponent::QualifiesForSkill(FName SkillId) const
{
	const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(SkillId);
	return Def && Def->Requirement.IsMetBy(FinalStats);
}

bool UBabelBuildComponent::LearnSkill(FName SkillId, bool bIgnoreRequirement)
{
	if (!BabelSkillCatalog::FindSkill(SkillId) || FindLearnedSkill(SkillId) || !HasFreeSkillSlot())
	{
		return false;
	}
	if (!bIgnoreRequirement && !QualifiesForSkill(SkillId))
	{
		return false;
	}
	FBabelLearnedSkill& New = Skills.AddDefaulted_GetRef();
	New.Id = SkillId;
	Recalculate();
	return true;
}

bool UBabelBuildComponent::RankUpSkill(FName SkillId)
{
	FBabelLearnedSkill* Learned = Skills.FindByPredicate([SkillId](const FBabelLearnedSkill& S) { return S.Id == SkillId; });
	if (!Learned || Learned->Rank >= BabelSkills::MaxRank || BabelSkills::NeedsRune(*Learned))
	{
		return false;
	}
	++Learned->Rank;
	Recalculate();
	return true;
}

bool UBabelBuildComponent::AdvanceSkill(FName SkillId)
{
	return FindLearnedSkill(SkillId) ? RankUpSkill(SkillId) : LearnSkill(SkillId);
}

bool UBabelBuildComponent::ChooseRune(FName SkillId, int32 RuneIndex)
{
	FBabelLearnedSkill* Learned = Skills.FindByPredicate([SkillId](const FBabelLearnedSkill& S) { return S.Id == SkillId; });
	const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(SkillId);
	if (!Learned || !Def || !BabelSkills::NeedsRune(*Learned) || !Def->Runes.IsValidIndex(RuneIndex))
	{
		return false;
	}
	Learned->Rune = RuneIndex;
	Recalculate();
	return true;
}

bool UBabelBuildComponent::ChooseMastery(FName SkillId, FName MasteryId)
{
	FBabelLearnedSkill* Learned = Skills.FindByPredicate([SkillId](const FBabelLearnedSkill& S) { return S.Id == SkillId; });
	if (!Learned || !BabelMasteries::NeedsMastery(*Learned) || !BabelMasteries::OptionsFor(*Learned).Contains(MasteryId))
	{
		return false;
	}
	Learned->Mastery = MasteryId;
	Recalculate();
	return true;
}

FName UBabelBuildComponent::GetSkillAwaitingMastery() const
{
	for (const FBabelLearnedSkill& S : Skills)
	{
		if (BabelMasteries::NeedsMastery(S))
		{
			return S.Id;
		}
	}
	return NAME_None;
}

FName UBabelBuildComponent::GetSkillAwaitingRune() const
{
	for (const FBabelLearnedSkill& S : Skills)
	{
		if (BabelSkills::NeedsRune(S))
		{
			return S.Id;
		}
	}
	return NAME_None;
}

TArray<FName> UBabelBuildComponent::RollSkillChoices(int32 Count, EBabelForce FloorForce, FRandomStream& Rng) const
{
	struct FCandidate { FName Id; float Weight; };
	TArray<FCandidate> NewPool;
	TArray<FCandidate> RankPool;

	const FBabelChampionDef* Champ = GetChampion();
	// The roles your bar already covers: new skills that fill a gap are offered more (a bar of four nukes and no
	// way out is a trap the offers should steer you away from, not into).
	TSet<EBabelSkillRole> HaveRoles;
	for (const FBabelLearnedSkill& L : Skills)
	{
		FBabelWeaponArt Built;
		if (BabelSkills::BuildMove(L, Built))
		{
			HaveRoles.Add(BabelSkills::RoleOf(Built));
		}
	}
	for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
	{
		if (const FBabelLearnedSkill* Learned = FindLearnedSkill(Def.Id))
		{
			if (Learned->Rank < BabelSkills::MaxRank && !BabelSkills::NeedsRune(*Learned))
			{
				// Your first skill grows a little more often: it's the run's signature.
				RankPool.Add({ Def.Id, Learned == &Skills[0] ? 1.4f : 1.f });
			}
			continue;
		}
		if (!HasFreeSkillSlot() || !Def.Requirement.IsMetBy(FinalStats))
		{
			continue;
		}
		float Weight = Def.Force == FloorForce ? 2.5f : (Def.Force == EBabelForce::Neutral ? 1.f : 0.6f);
		if (Champ && BabelSkills::SchoolStat(Def.School) == Champ->PrimaryStat)
		{
			Weight *= 1.5f;
		}
		if (Def.Requirement.NumStatsRequired() >= 2)
		{
			Weight *= 1.3f; // cross-school skills reward a split build
		}
		if (!HaveRoles.Contains(BabelSkills::RoleOf(Def.Move)))
		{
			Weight *= 1.8f;
		}
		NewPool.Add({ Def.Id, Weight });
	}

	auto Draw = [&Rng](TArray<FCandidate>& Pool) -> FName
	{
		float Total = 0.f;
		for (const FCandidate& C : Pool) { Total += C.Weight; }
		float Roll = Rng.FRandRange(0.f, Total);
		int32 Chosen = Pool.Num() - 1;
		for (int32 i = 0; i < Pool.Num(); ++i)
		{
			Roll -= Pool[i].Weight;
			if (Roll <= 0.f)
			{
				Chosen = i;
				break;
			}
		}
		const FName Id = Pool[Chosen].Id;
		Pool.RemoveAtSwap(Chosen);
		return Id;
	};

	TArray<FName> Picks;
	// While there's room on the bar, always offer at least one new move.
	if (Count > 0 && NewPool.Num() > 0)
	{
		Picks.Add(Draw(NewPool));
	}
	// And once you have skills, always one chance to deepen what you have (Dota's level-up choice).
	if (Picks.Num() < Count && Count >= 3 && RankPool.Num() > 0)
	{
		Picks.Add(Draw(RankPool));
	}
	TArray<FCandidate> Rest = MoveTemp(NewPool);
	Rest.Append(RankPool);
	while (Picks.Num() < Count && Rest.Num() > 0)
	{
		Picks.Add(Draw(Rest));
	}
	return Picks;
}

bool UBabelBuildComponent::BuildSkillMove(int32 Slot, FBabelWeaponArt& OutMove) const
{
	if (!Skills.IsValidIndex(Slot) || !BabelSkills::BuildMove(Skills[Slot], OutMove))
	{
		OutMove = FBabelWeaponArt();
		return false;
	}
	// Attunement: two or four of a school on the bar bend every skill of that school.
	if (const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Skills[Slot].Id))
	{
		BabelAttunement::Apply(Def->School, BabelAttunement::CountOnBar(Skills, Def->School), OutMove);
		// Spellcraft: this skill's link, then its school's keystones.
		BabelSpellcraft::ApplyAll(Def->Id, Def->School, SkillLinks.FindRef(Def->Id), Keystones, OutMove);
	}
	// Art Mastery shortens every special move, learned ones included.
	const float Mastery = SumAugment(EBabelAugmentEffect::ArtMastery);
	if (Mastery > 0.f)
	{
		OutMove.Cooldown *= FMath::Max(0.25f, 1.f - Mastery / 100.f);
	}
	if (Skills[Slot].Rune != INDEX_NONE && (OutMove.Hit.BaseDamage > 0 || OutMove.Hit.DiceCount > 0))
	{
		OutMove.Hit.BaseDamage += FMath::RoundToInt(SumAugment(EBabelAugmentEffect::RuneResonance));
	}
	if (HasAugment(EBabelAugmentEffect::EchoChamber))
	{
		OutMove.EchoDamageScale = 0.8f;
	}
	const float Wellspring = SumAugment(EBabelAugmentEffect::Wellspring);
	if (Wellspring > 0.f)
	{
		OutMove.StaminaCost *= FMath::Clamp(1.f - Wellspring / 100.f, 0.2f, 1.f);
	}
	return true;
}

void UBabelBuildComponent::AutoAdvanceSkills(int32 Picks, EBabelForce FloorForce, FRandomStream& Rng)
{
	for (int32 i = 0; i < Picks; ++i)
	{
		const FName Pending = GetSkillAwaitingRune();
		if (!Pending.IsNone())
		{
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Pending);
			ChooseRune(Pending, Def ? Rng.RandRange(0, Def->Runes.Num() - 1) : 0);
		}
		const TArray<FName> Choices = RollSkillChoices(1, FloorForce, Rng);
		if (Choices.Num() == 0 || !AdvanceSkill(Choices[0]))
		{
			break;
		}
	}
	for (int32 Guard = 0; Guard < BabelSkills::MaxSlots; ++Guard)
	{
		const FName Pending = GetSkillAwaitingRune();
		const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Pending);
		if (!Def || !ChooseRune(Pending, Rng.RandRange(0, Def->Runes.Num() - 1)))
		{
			break;
		}
	}
}
