#include "Data/BabelItemTypes.h"

bool FBabelStatRequirement::IsMetBy(const FBabelStats& Stats) const
{
	return Stats.Strength >= Strength && Stats.Dexterity >= Dexterity && Stats.Intelligence >= Intelligence && Stats.Luck >= Luck;
}

FString FBabelStatRequirement::Describe() const
{
	TArray<FString> Parts;
	if (Strength > 0) Parts.Add(FString::Printf(TEXT("STR %d"), Strength));
	if (Dexterity > 0) Parts.Add(FString::Printf(TEXT("DEX %d"), Dexterity));
	if (Intelligence > 0) Parts.Add(FString::Printf(TEXT("INT %d"), Intelligence));
	if (Luck > 0) Parts.Add(FString::Printf(TEXT("LUCK %d"), Luck));
	return FString::Join(Parts, TEXT(", "));
}

FString FBabelStatRequirement::DescribeMissing(const FBabelStats& Stats) const
{
	TArray<FString> Parts;
	if (Stats.Strength < Strength) Parts.Add(FString::Printf(TEXT("STR %d (have %d)"), Strength, Stats.Strength));
	if (Stats.Dexterity < Dexterity) Parts.Add(FString::Printf(TEXT("DEX %d (have %d)"), Dexterity, Stats.Dexterity));
	if (Stats.Intelligence < Intelligence) Parts.Add(FString::Printf(TEXT("INT %d (have %d)"), Intelligence, Stats.Intelligence));
	if (Stats.Luck < Luck) Parts.Add(FString::Printf(TEXT("LUCK %d (have %d)"), Luck, Stats.Luck));
	return Parts.Num() ? TEXT("needs ") + FString::Join(Parts, TEXT(", ")) : FString();
}

int32 FBabelStatRequirement::NumStatsRequired() const
{
	return (Strength > 0) + (Dexterity > 0) + (Intelligence > 0) + (Luck > 0);
}

FBabelStatRequirement FBabelStatRequirement::Make(int32 Str, int32 Dex, int32 Int, int32 Lck)
{
	FBabelStatRequirement R;
	R.Strength = Str;
	R.Dexterity = Dex;
	R.Intelligence = Int;
	R.Luck = Lck;
	return R;
}

namespace BabelText
{
	FString StatShort(EBabelStat Stat)
	{
		switch (Stat)
		{
		case EBabelStat::Strength:     return TEXT("STR");
		case EBabelStat::Dexterity:    return TEXT("DEX");
		case EBabelStat::Intelligence: return TEXT("INT");
		case EBabelStat::Luck:         return TEXT("LUCK");
		}
		return TEXT("?");
	}

	FString SlotName(EBabelGearSlot Slot)
	{
		switch (Slot)
		{
		case EBabelGearSlot::MainHand: return TEXT("Main hand");
		case EBabelGearSlot::OffHand:  return TEXT("Off hand");
		case EBabelGearSlot::Head:     return TEXT("Head");
		case EBabelGearSlot::Chest:    return TEXT("Chest");
		case EBabelGearSlot::Hands:    return TEXT("Hands");
		case EBabelGearSlot::Feet:     return TEXT("Feet");
		case EBabelGearSlot::Relic:    return TEXT("Relic");
		case EBabelGearSlot::Trinket1: return TEXT("Trinket");
		case EBabelGearSlot::Trinket2: return TEXT("Trinket");
		}
		return TEXT("?");
	}

	FString FamilyName(EBabelWeaponFamily Family)
	{
		switch (Family)
		{
		case EBabelWeaponFamily::Blades:      return TEXT("Blades");
		case EBabelWeaponFamily::Blunt:       return TEXT("Blunt");
		case EBabelWeaponFamily::Polearms:    return TEXT("Polearms");
		case EBabelWeaponFamily::Bows:        return TEXT("Bows");
		case EBabelWeaponFamily::Thrown:      return TEXT("Thrown");
		case EBabelWeaponFamily::Focus:       return TEXT("Focus");
		case EBabelWeaponFamily::Instruments: return TEXT("Instruments");
		case EBabelWeaponFamily::Cards:       return TEXT("Cards");
		case EBabelWeaponFamily::Natural:     return TEXT("Natural");
		case EBabelWeaponFamily::None:        return TEXT("None");
		}
		return TEXT("?");
	}

	FString ProficiencyName(EBabelProficiency Rank)
	{
		switch (Rank)
		{
		case EBabelProficiency::Untrained: return TEXT("Untrained");
		case EBabelProficiency::Trained:   return TEXT("Trained");
		case EBabelProficiency::Expert:    return TEXT("Expert");
		case EBabelProficiency::Master:    return TEXT("Master");
		}
		return TEXT("?");
	}

	FString SetName(EBabelSetId Set)
	{
		switch (Set)
		{
		case EBabelSetId::SeraphsVigil:     return TEXT("Seraph's Vigil");
		case EBabelSetId::InfernalContract: return TEXT("Infernal Contract");
		case EBabelSetId::AncestorsBreath:  return TEXT("Ancestor's Breath");
		case EBabelSetId::ZigguratBronze:   return TEXT("Ziggurat Bronze");
		case EBabelSetId::KilnwrightRegalia: return TEXT("Kilnwright's Regalia");
		case EBabelSetId::LapisChoir:       return TEXT("Lapis Choir");
		case EBabelSetId::FoxgloveSilks:    return TEXT("Foxglove Silks");
		case EBabelSetId::UsurersFinery:    return TEXT("Usurer's Finery");
		default:                            return FString();
		}
	}

	FString ForceName(EBabelForce Force)
	{
		switch (Force)
		{
		case EBabelForce::Angelic: return TEXT("Angelic");
		case EBabelForce::Demonic: return TEXT("Demonic");
		case EBabelForce::Spirit:  return TEXT("Spirit");
		case EBabelForce::Culture: return TEXT("Culture");
		default:                   return TEXT("Neutral");
		}
	}
}
