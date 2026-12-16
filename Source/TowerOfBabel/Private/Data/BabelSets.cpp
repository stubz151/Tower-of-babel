#include "Data/BabelSets.h"
#include "Data/BabelCatalog.h"

#define LOCTEXT_NAMESPACE "BabelSets"

namespace
{
	using E = EBabelAugmentEffect;
	using Set = EBabelSetId;

	FBabelPassive SetP(E Effect, float Magnitude, EBabelStat Stat = EBabelStat::Strength) { return FBabelPassive::Make(Effect, Magnitude, Stat); }

	void SetBonus(TArray<FBabelSetBonusDef>& L, Set InSet, int32 Pieces, const FText& Text, std::initializer_list<FBabelPassive> Passives)
	{
		FBabelSetBonusDef& B = L.AddDefaulted_GetRef();
		B.Set = InSet;
		B.Pieces = Pieces;
		B.Text = Text;
		B.Passives = TArray<FBabelPassive>(Passives);
	}

	TArray<FBabelSetBonusDef> BuildSetBonuses()
	{
		TArray<FBabelSetBonusDef> L;
		SetBonus(L, Set::KilnwrightRegalia, 2, LOCTEXT("Kiln2", "20% burn chance, +10 armor"),
			{ SetP(E::Kindling, 20.f), SetP(E::IronSkin, 10.f) });
		SetBonus(L, Set::KilnwrightRegalia, 4, LOCTEXT("Kiln4", "heavies quake a second time, heavies on chilled foes shatter, burning ground can't hurt you"),
			{ SetP(E::Afterquake, 1.f), SetP(E::Shatter, 1.f), SetP(E::HazardWalker, 1.f) });

		SetBonus(L, Set::LapisChoir, 2, LOCTEXT("Choir2", "skills come back 12% faster, +12 ward"),
			{ SetP(E::ArtMastery, 12.f), SetP(E::RuneWard, 12.f) });
		SetBonus(L, Set::LapisChoir, 4, LOCTEXT("Choir4", "echoes hit for 80%, runed skills +3, skills cost 15% less stamina"),
			{ SetP(E::EchoChamber, 1.f), SetP(E::RuneResonance, 3.f), SetP(E::Wellspring, 15.f) });

		SetBonus(L, Set::FoxgloveSilks, 2, LOCTEXT("Fox2", "+8% speed, wider perfect dodge"),
			{ SetP(E::Swiftness, 8.f), SetP(E::Slipstream, 0.08f) });
		SetBonus(L, Set::FoxgloveSilks, 4, LOCTEXT("Fox4", "light blows arc to 2 foes, 20% bleed, perfect dodges leave a bursting afterimage"),
			{ SetP(E::Arcwire, 2.f), SetP(E::Hemorrhage, 20.f), SetP(E::Afterimage, 1.f) });

		SetBonus(L, Set::UsurersFinery, 2, LOCTEXT("Usurer2", "+25% gold, +2 gold per kill in your streak"),
			{ SetP(E::GoldFind, 25.f), SetP(E::Bounty, 2.f) });
		SetBonus(L, Set::UsurersFinery, 4, LOCTEXT("Usurer4", "crit range +1, crits refund your dodge, first hit of a duel rolls max, interest cap +5"),
			{ SetP(E::KeenEdge, 1.f), SetP(E::GamblersEdge, 1.f), SetP(E::TowersFavor, 1.f) });
		return L;
	}

	FBabelItemDef SetPiece(FName Id, const FText& Name, EBabelGearSlot Slot, EBabelArmorWeight Weight, int32 Armor, int32 Poise, int32 Ward,
		const FBabelStatRequirement& Req, Set InSet, EBabelForce Force, EBabelStat BonusStat = EBabelStat::Strength, int32 BonusAmount = 0)
	{
		FBabelItemDef I;
		I.Id = Id;
		I.Name = Name;
		I.Slot = Slot;
		I.ArmorWeight = Weight;
		I.Armor = Armor;
		I.PoiseRating = Poise;
		I.Ward = Ward;
		I.Requirement = Req;
		I.Set = InSet;
		I.Force = Force;
		I.Rarity = EBabelRarity::Rare;
		if (BonusAmount != 0)
		{
			FBabelStatBonus B;
			B.Stat = BonusStat;
			B.Amount = BonusAmount;
			I.StatBonuses.Add(B);
		}
		return I;
	}
}

namespace BabelSets
{
	const TArray<FBabelSetBonusDef>& Bonuses()
	{
		static const TArray<FBabelSetBonusDef> List = BuildSetBonuses();
		return List;
	}

	TArray<const FBabelSetBonusDef*> Earned(EBabelSetId InSet, int32 Pieces)
	{
		TArray<const FBabelSetBonusDef*> Out;
		for (const FBabelSetBonusDef& B : Bonuses())
		{
			if (B.Set == InSet && Pieces >= B.Pieces)
			{
				Out.Add(&B);
			}
		}
		return Out;
	}

	bool IsDataDriven(EBabelSetId InSet)
	{
		return uint8(InSet) >= uint8(EBabelSetId::KilnwrightRegalia);
	}

	FString BonusText(EBabelSetId InSet, int32 Pieces)
	{
		for (const FBabelSetBonusDef& B : Bonuses())
		{
			if (B.Set == InSet && B.Pieces == (Pieces >= 4 ? 4 : 2))
			{
				return FString::Printf(TEXT("%d: %s"), B.Pieces, *B.Text.ToString());
			}
		}
		return FString();
	}

	int32 InterestCapBonus(EBabelSetId InSet, int32 Pieces)
	{
		return InSet == EBabelSetId::UsurersFinery && Pieces >= 4 ? 5 : 0;
	}

	void AppendItems(TArray<FBabelItemDef>& L)
	{
		using G = EBabelGearSlot;
		using W = EBabelArmorWeight;
		using Fo = EBabelForce;
		using S = EBabelStat;
		using Req = FBabelStatRequirement;

		// Kilnwright's Regalia: STR + INT. The kiln-keepers who fired the Tower's bricks.
		L.Add(SetPiece("KilnwrightVisor", LOCTEXT("KilnwrightVisor", "Kilnwright's visor"), G::Head, W::Medium, 14, 8, 8, Req::Make(13, 0, 12), Set::KilnwrightRegalia, Fo::Demonic));
		L.Add(SetPiece("KilnwrightApron", LOCTEXT("KilnwrightApron", "Kilnwright's apron"), G::Chest, W::Heavy, 32, 18, 10, Req::Make(14, 0, 12), Set::KilnwrightRegalia, Fo::Demonic));
		L.Add(SetPiece("KilnwrightTongs", LOCTEXT("KilnwrightTongs", "Kilnwright's tongs"), G::Hands, W::Medium, 10, 6, 6, Req::Make(12, 0, 13), Set::KilnwrightRegalia, Fo::Demonic));
		L.Add(SetPiece("KilnwrightClogs", LOCTEXT("KilnwrightClogs", "Kilnwright's clogs"), G::Feet, W::Medium, 10, 8, 6, Req::Make(13, 0, 12), Set::KilnwrightRegalia, Fo::Demonic));

		// Lapis Choir: INT + LUCK. The singers who kept the old words in tune.
		L.Add(SetPiece("ChoirCirclet", LOCTEXT("ChoirCirclet", "Choir circlet"), G::Head, W::Light, 6, 2, 16, Req::Make(0, 0, 13, 11), Set::LapisChoir, Fo::Angelic));
		L.Add(SetPiece("ChoirVestments", LOCTEXT("ChoirVestments", "Choir vestments"), G::Chest, W::Light, 12, 4, 22, Req::Make(0, 0, 13, 12), Set::LapisChoir, Fo::Angelic));
		L.Add(SetPiece("ChoirBell", LOCTEXT("ChoirBell", "Choir bell"), G::OffHand, W::None, 0, 0, 18, Req::Make(0, 0, 12, 13), Set::LapisChoir, Fo::Angelic));
		L.Add(SetPiece("ChoirSignet", LOCTEXT("ChoirSignet", "Choir signet"), G::Trinket1, W::None, 0, 0, 8, Req::Make(0, 0, 12, 12), Set::LapisChoir, Fo::Angelic, S::Intelligence, 1));

		// Foxglove Silks: DEX + LUCK. Couriers who ran messages between the floors.
		L.Add(SetPiece("FoxgloveHood", LOCTEXT("FoxgloveHood", "Foxglove hood"), G::Head, W::Light, 6, 2, 8, Req::Make(0, 13, 0, 11), Set::FoxgloveSilks, Fo::Spirit));
		L.Add(SetPiece("FoxgloveJerkin", LOCTEXT("FoxgloveJerkin", "Foxglove jerkin"), G::Chest, W::Light, 12, 4, 10, Req::Make(0, 13, 0, 12), Set::FoxgloveSilks, Fo::Spirit));
		L.Add(SetPiece("FoxgloveWraps", LOCTEXT("FoxgloveWraps", "Foxglove wraps"), G::Hands, W::Light, 6, 2, 6, Req::Make(0, 13, 0, 12), Set::FoxgloveSilks, Fo::Spirit));
		L.Add(SetPiece("FoxgloveSlippers", LOCTEXT("FoxgloveSlippers", "Foxglove slippers"), G::Feet, W::Light, 6, 2, 6, Req::Make(0, 12, 0, 12), Set::FoxgloveSilks, Fo::Spirit, S::Dexterity, 1));

		// Usurer's Finery: LUCK + STR. What the moneylenders wore to the top of the Tower.
		L.Add(SetPiece("UsurerRings", LOCTEXT("UsurerRings", "Usurer's rings"), G::Trinket1, W::None, 0, 0, 4, Req::Make(11, 0, 0, 12), Set::UsurersFinery, Fo::Culture, S::Luck, 1));
		L.Add(SetPiece("UsurerGloves", LOCTEXT("UsurerGloves", "Usurer's gloves"), G::Hands, W::Medium, 10, 4, 4, Req::Make(12, 0, 0, 13), Set::UsurersFinery, Fo::Culture));
		L.Add(SetPiece("UsurerCoat", LOCTEXT("UsurerCoat", "Usurer's coat"), G::Chest, W::Medium, 22, 10, 10, Req::Make(13, 0, 0, 13), Set::UsurersFinery, Fo::Culture));
		L.Add(SetPiece("UsurerSeal", LOCTEXT("UsurerSeal", "Usurer's seal"), G::Relic, W::None, 0, 0, 0, Req::Make(0, 0, 0, 13), Set::UsurersFinery, Fo::Culture, S::Strength, 1));
	}

	TArray<FName> Pieces(EBabelSetId InSet)
	{
		TArray<FName> Out;
		for (const FBabelItemDef& I : BabelCatalog::Items())
		{
			if (I.Set == InSet)
			{
				Out.Add(I.Id);
			}
		}
		return Out;
	}
}

#undef LOCTEXT_NAMESPACE
