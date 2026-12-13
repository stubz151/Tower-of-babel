#include "Progression/BabelBuildComponent.h"

#include "Data/BabelCatalog.h"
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
	Augments.Reset();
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
	const FBabelItemDef* Item = BabelCatalog::FindItem(ItemId);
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
	if (!Item->Requirement.IsMetBy(FinalStats))
	{
		OutReason = Item->Requirement.DescribeMissing(FinalStats);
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
	const FBabelItemDef* Item = BabelCatalog::FindItem(ItemId);
	EBabelGearSlot Slot;
	SlotFor(*Item, Slot);

	if (const FName* Previous = Equipped.Find(Slot))
	{
		Bag.AddUnique(*Previous);
	}
	Equipped.Add(Slot, ItemId);
	Bag.Remove(ItemId);
	Recalculate();
	return true;
}

void UBabelBuildComponent::GiveItem(FName ItemId, bool bAutoEquip)
{
	const FBabelItemDef* Item = BabelCatalog::FindItem(ItemId);
	if (!Item)
	{
		return;
	}
	Bag.AddUnique(ItemId);

	if (bAutoEquip)
	{
		EBabelGearSlot Slot;
		SlotFor(*Item, Slot);
		FString Reason;
		if (CanEquip(ItemId, Reason))
		{
			Equip(ItemId);
			return;
		}
	}
	Recalculate();
}

const FBabelItemDef* UBabelBuildComponent::GetWeaponItem() const
{
	const FName* Id = Equipped.Find(EBabelGearSlot::MainHand);
	return Id ? BabelCatalog::FindItem(*Id) : nullptr;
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
		const FBabelItemDef* Item = BabelCatalog::FindItem(Pair.Value);
		Count += (Item && Item->Set == Set) ? 1 : 0;
	}
	return Count;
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
		const FBabelItemDef* Item = BabelCatalog::FindItem(Pair.Value);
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
	return Def && Def->Requirement.IsMetBy(FinalStats);
}

bool UBabelBuildComponent::AddAugment(FName AugmentId)
{
	const FBabelAugmentDef* Def = BabelCatalog::FindAugment(AugmentId);
	if (!Def || !Qualifies(AugmentId) || (!Def->bStackable && Augments.Contains(AugmentId)))
	{
		return false;
	}
	Augments.Add(AugmentId);
	Recalculate();
	return true;
}

bool UBabelBuildComponent::HasAugment(EBabelAugmentEffect Effect) const
{
	for (const FName& Id : Augments)
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
		if (Def && Def->Effect == Effect)
		{
			return true;
		}
	}
	return false;
}

float UBabelBuildComponent::SumAugment(EBabelAugmentEffect Effect) const
{
	float Sum = 0.f;
	for (const FName& Id : Augments)
	{
		const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Id);
		if (Def && Def->Effect == Effect)
		{
			Sum += Def->Magnitude;
		}
	}
	return Sum;
}

TArray<FName> UBabelBuildComponent::RollAugmentChoices(int32 Count, EBabelForce FloorForce, FRandomStream& Rng) const
{
	struct FCandidate { FName Id; float Weight; };
	TArray<FCandidate> Pool;
	for (const FBabelAugmentDef& Def : BabelCatalog::Augments())
	{
		if (Def.bNeedsSpells || !Def.Requirement.IsMetBy(FinalStats))
		{
			continue;
		}
		if (!Def.bStackable && Augments.Contains(Def.Id))
		{
			continue;
		}
		float Weight = Def.Force == FloorForce ? 3.f : (Def.Force == EBabelForce::Neutral ? 1.f : 0.5f);
		if (Def.Effect == EBabelAugmentEffect::StatBoost)
		{
			Weight *= 0.6f;
		}
		if (Def.Requirement.NumStatsRequired() >= 2)
		{
			Weight *= 1.5f; // build-defining picks should show up when you've earned them
		}
		Pool.Add({ Def.Id, Weight });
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
		const FBabelItemDef* Item = BabelCatalog::FindItem(Pair.Value);
		if (!Item)
		{
			continue;
		}
		const FString Name = Item->Name.ToString();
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
	for (const FName& Id : Augments)
	{
		const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Id);
		if (!Aug)
		{
			continue;
		}
		const FString Name = Aug->Name.ToString();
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
		default: break;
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
