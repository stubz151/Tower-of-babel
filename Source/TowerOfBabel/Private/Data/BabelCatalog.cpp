#include "Data/BabelCatalog.h"
#include "Data/BabelSets.h"

#define LOCTEXT_NAMESPACE "BabelCatalog"

namespace
{
	FBabelStats MakeStats(int32 Str, int32 Dex, int32 Int, int32 Lck)
	{
		FBabelStats S;
		S.Strength = Str;
		S.Dexterity = Dex;
		S.Intelligence = Int;
		S.Luck = Lck;
		return S;
	}

	FBabelWeaponProfile Weapon(EBabelWeaponFamily Family, EBabelWeaponShape Shape, int32 Base, int32 Dice, int32 Sides,
		EBabelDamageType Type, EBabelStat Scaling)
	{
		FBabelWeaponProfile W;
		W.Family = Family;
		W.Shape = Shape;
		W.BaseDamage = Base;
		W.DiceCount = Dice;
		W.DiceSides = Sides;
		W.DamageType = Type;
		W.ScalingStat = Scaling;

		switch (Shape)
		{
		case EBabelWeaponShape::Steady:
			W.ComboLength = 3; W.SwingTime = 0.75f; W.StaminaPerSwing = 18.f; W.Range = 185.f; W.ArcDegrees = 60.f; W.PoiseDamage = 16.f;
			break;
		case EBabelWeaponShape::Quick:
			// Light weapons chain faster but cost more stamina per point of damage.
			W.ComboLength = 4; W.SwingTime = 0.45f; W.StaminaPerSwing = 14.f; W.Range = 150.f; W.ArcDegrees = 55.f; W.PoiseDamage = 8.f;
			break;
		case EBabelWeaponShape::Swingy:
			W.ComboLength = 2; W.SwingTime = 0.65f; W.StaminaPerSwing = 16.f; W.Range = 200.f; W.ArcDegrees = 40.f; W.PoiseDamage = 12.f;
			break;
		}

		// Focus weapons, cards and bows reach further in a narrow line: a stand-in for projectiles.
		if (Family == EBabelWeaponFamily::Focus || Family == EBabelWeaponFamily::Cards || Family == EBabelWeaponFamily::Bows || Family == EBabelWeaponFamily::Thrown)
		{
			W.Range = 520.f;
			W.ArcDegrees = 14.f;
			W.HeavyDamageType = Type;
		}
		return W;
	}

	FBabelItemDef MakeWeapon(FName Id, const FText& Name, EBabelRarity Rarity, const FBabelStatRequirement& Req, const FBabelWeaponProfile& W, const FText& Desc)
	{
		FBabelItemDef I;
		I.Id = Id;
		I.Name = Name;
		I.Slot = EBabelGearSlot::MainHand;
		I.Rarity = Rarity;
		I.Requirement = Req;
		I.bIsWeapon = true;
		I.Weapon = W;
		I.Weapon.Verb = Name;
		I.Description = Desc;
		return I;
	}

	FBabelItemDef MakeArmor(FName Id, const FText& Name, EBabelGearSlot Slot, EBabelArmorWeight Weight, int32 Armor, int32 Poise, int32 Ward,
		const FBabelStatRequirement& Req, EBabelSetId Set = EBabelSetId::None, EBabelForce Force = EBabelForce::Neutral)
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
		I.Set = Set;
		I.Force = Force;
		I.Rarity = Set != EBabelSetId::None ? EBabelRarity::Rare : EBabelRarity::Common;
		return I;
	}

	FBabelItemDef MakeTrinket(FName Id, const FText& Name, EBabelGearSlot Slot, const FBabelStatRequirement& Req, EBabelStat Stat, int32 Amount,
		int32 Ward = 0, EBabelSetId Set = EBabelSetId::None, EBabelForce Force = EBabelForce::Neutral, const FText& Desc = FText())
	{
		FBabelItemDef I;
		I.Id = Id;
		I.Name = Name;
		I.Slot = Slot;
		I.Requirement = Req;
		I.Ward = Ward;
		I.Set = Set;
		I.Force = Force;
		I.Rarity = EBabelRarity::Rare;
		I.Description = Desc;
		if (Amount != 0)
		{
			FBabelStatBonus B;
			B.Stat = Stat;
			B.Amount = Amount;
			I.StatBonuses.Add(B);
		}
		return I;
	}

	FBabelAugmentDef Aug(FName Id, const FText& Name, const FText& Desc, EBabelAugmentEffect Effect, const FBabelStatRequirement& Req,
		EBabelForce Force = EBabelForce::Neutral, EBabelRarity Rarity = EBabelRarity::Common, float Magnitude = 0.f)
	{
		FBabelAugmentDef A;
		A.Id = Id;
		A.Name = Name;
		A.Description = Desc;
		A.Effect = Effect;
		A.Requirement = Req;
		A.Force = Force;
		A.Rarity = Req.NumStatsRequired() >= 2 ? EBabelRarity::Epic : Rarity;
		A.Magnitude = Magnitude;
		return A;
	}

	/** Two forces fused: one effect from each (and sometimes a third that ties them together). No stat gate: the
	 *  gate is holding two augments of each force. Always legendary. */
	FBabelAugmentDef Concord(FName Id, const FText& Name, const FText& Desc, EBabelForce A, EBabelForce B,
		EBabelAugmentEffect Effect, float Magnitude, std::initializer_list<FBabelAugmentRider> Riders)
	{
		FBabelAugmentDef D = Aug(Id, Name, Desc, Effect, FBabelStatRequirement(), A, EBabelRarity::Legendary, Magnitude);
		D.SecondForce = B;
		D.Riders = TArray<FBabelAugmentRider>(Riders);
		return D;
	}

	/** A guardian's trophy: legendary, slotless, no stat gate, three effects that point a build somewhere. */
	FBabelAugmentDef Trophy(FName Id, const FText& Name, const FText& Desc, FName From, EBabelForce Force,
		EBabelAugmentEffect Effect, float Magnitude, std::initializer_list<FBabelAugmentRider> Riders)
	{
		FBabelAugmentDef D = Aug(Id, Name, Desc, Effect, FBabelStatRequirement(), Force, EBabelRarity::Legendary, Magnitude);
		D.Riders = TArray<FBabelAugmentRider>(Riders);
		D.TrophyFrom = From;
		return D;
	}

	FBabelAugmentDef StatAug(FName Id, const FText& Name, EBabelStat Stat, int32 Amount)
	{
		FBabelAugmentDef A;
		A.Id = Id;
		A.Name = Name;
		A.Description = FText::Format(LOCTEXT("StatAugDesc", "+{0} {1}"), FText::AsNumber(Amount), FText::FromString(BabelText::StatShort(Stat)));
		A.Effect = EBabelAugmentEffect::StatBoost;
		A.Stat = Stat;
		A.Magnitude = Amount;
		A.bStackable = true;
		return A;
	}
}

namespace BabelCatalog
{
	const TArray<FBabelChampionDef>& Champions()
	{
		static TArray<FBabelChampionDef> List = []()
		{
			TArray<FBabelChampionDef> L;
			auto Add = [&L](FName Id, const FText& Name, const FText& Role, const FText& Culture, const FBabelStats& Stats, EBabelStat Primary,
				TArray<FName> Gear, TMap<EBabelWeaponFamily, EBabelProficiency> Training, EBabelArmorWeight ArmorW, float BaseHp, FLinearColor Tint)
			{
				FBabelChampionDef C;
				C.Id = Id;
				C.Name = Name;
				C.Role = Role;
				C.Culture = Culture;
				C.Stats = Stats;
				C.PrimaryStat = Primary;
				C.StartingGear = MoveTemp(Gear);
				C.WeaponTraining = MoveTemp(Training);
				C.ArmorWeightTrained = ArmorW;
				C.BaseHealth = BaseHp;
				C.Tint = Tint;
				L.Add(C);
			};

			// Stat spreads straight from the design doc's base champion table.
			Add("Brawn", LOCTEXT("Brawn", "Brawn Sterkfoot"), LOCTEXT("BrawnRole", "Bruiser"), LOCTEXT("BrawnCulture", "Frontier farmers"),
				MakeStats(17, 14, 10, 12), EBabelStat::Strength,
				{ "Greatsword", "FarmhandJerkin", "IronCap" },
				{ { EBabelWeaponFamily::Blades, EBabelProficiency::Expert }, { EBabelWeaponFamily::Blunt, EBabelProficiency::Trained } },
				EBabelArmorWeight::Heavy, 100.f, FLinearColor(0.75f, 0.55f, 0.35f));

			Add("Bard", LOCTEXT("Bard", "Bard of Cards"), LOCTEXT("BardRole", "Control, support"), LOCTEXT("BardCulture", "Travelling court"),
				MakeStats(10, 14, 12, 17), EBabelStat::Luck,
				{ "CardDeck", "PerformerCoat" },
				{ { EBabelWeaponFamily::Cards, EBabelProficiency::Expert }, { EBabelWeaponFamily::Instruments, EBabelProficiency::Trained } },
				EBabelArmorWeight::Light, 80.f, FLinearColor(0.55f, 0.2f, 0.55f));

			Add("Silhouette", LOCTEXT("Silhouette", "Slippery Silhouette"), LOCTEXT("SilRole", "Assassin"), LOCTEXT("SilCulture", "City of shadows"),
				MakeStats(10, 17, 12, 14), EBabelStat::Dexterity,
				{ "TwinDaggers", "ShadowWraps" },
				{ { EBabelWeaponFamily::Blades, EBabelProficiency::Expert }, { EBabelWeaponFamily::Thrown, EBabelProficiency::Trained } },
				EBabelArmorWeight::Light, 80.f, FLinearColor(0.35f, 0.1f, 0.15f));

			Add("Aurene", LOCTEXT("Aurene", "Aurene"), LOCTEXT("AureneRole", "Shapeshifter"), LOCTEXT("AureneCulture", "Old forest"),
				MakeStats(14, 12, 17, 10), EBabelStat::Intelligence,
				{ "ThornStaff", "BarkMantle" },
				{ { EBabelWeaponFamily::Focus, EBabelProficiency::Expert }, { EBabelWeaponFamily::Natural, EBabelProficiency::Trained } },
				EBabelArmorWeight::Medium, 90.f, FLinearColor(0.3f, 0.55f, 0.25f));

			Add("Prong", LOCTEXT("Prong", "Prong"), LOCTEXT("ProngRole", "Burst caster"), LOCTEXT("ProngCulture", "Desert pact"),
				MakeStats(10, 12, 17, 14), EBabelStat::Intelligence,
				{ "PactFork", "PactRobes" },
				{ { EBabelWeaponFamily::Focus, EBabelProficiency::Expert }, { EBabelWeaponFamily::Polearms, EBabelProficiency::Trained } },
				EBabelArmorWeight::Light, 80.f, FLinearColor(0.7f, 0.25f, 0.1f));

			Add("Fizz", LOCTEXT("Fizz", "The Fizz"), LOCTEXT("FizzRole", "Artillery mage"), LOCTEXT("FizzCulture", "City of alchemists"),
				MakeStats(10, 14, 17, 12), EBabelStat::Intelligence,
				{ "BubblingWand", "AlchemistRobe" },
				{ { EBabelWeaponFamily::Focus, EBabelProficiency::Expert } },
				EBabelArmorWeight::Light, 80.f, FLinearColor(0.25f, 0.3f, 0.6f));

			Add("Lizard", LOCTEXT("Lizard", "Lizard"), LOCTEXT("LizardRole", "Tank, berserker"), LOCTEXT("LizardCulture", "Beneath the Tower"),
				MakeStats(17, 12, 10, 14), EBabelStat::Strength,
				{ "ClawsAndBite", "ThickScales" },
				{ { EBabelWeaponFamily::Natural, EBabelProficiency::Master } },
				EBabelArmorWeight::Heavy, 115.f, FLinearColor(0.25f, 0.45f, 0.2f));

			// Each champion starts the climb with one skill; everything else is learned on the way up.
			const TPair<FName, FName> StartingSkills[] = {
				{ "Brawn", "GroundSlam" }, { "Bard", "LoadedToss" }, { "Silhouette", "FanOfKnives" }, { "Aurene", "GlyphOfBabel" },
				{ "Prong", "EmberLance" }, { "Fizz", "FrostNova" }, { "Lizard", "LeapStrike" } };
			for (const TPair<FName, FName>& Pair : StartingSkills)
			{
				if (FBabelChampionDef* C = L.FindByPredicate([&Pair](const FBabelChampionDef& Def) { return Def.Id == Pair.Key; }))
				{
					C->StartingSkill = Pair.Value;
				}
			}
			return L;
		}();
		return List;
	}

	const TArray<FBabelItemDef>& Items()
	{
		static TArray<FBabelItemDef> List = []()
		{
			TArray<FBabelItemDef> L;
			using S = EBabelStat;
			using F = EBabelWeaponFamily;
			using Sh = EBabelWeaponShape;
			using D = EBabelDamageType;
			using R = EBabelRarity;

			// ---- Starting weapons (design doc) ----
			L.Add(MakeWeapon("Greatsword", LOCTEXT("Greatsword", "Greatsword"), R::Common, FBabelStatRequirement::Make(15),
				Weapon(F::Blades, Sh::Steady, 9, 1, 6, D::Physical, S::Strength), LOCTEXT("GreatswordD", "Brawn's signature blade. 9 + 1d6 physical.")));
			{
				FBabelWeaponProfile W = Weapon(F::Cards, Sh::Swingy, 0, 1, 12, D::Mystical, S::Luck);
				L.Add(MakeWeapon("CardDeck", LOCTEXT("CardDeck", "Card deck"), R::Common, FBabelStatRequirement::Make(0, 0, 0, 13), W,
					LOCTEXT("CardDeckD", "Swingy: 1d12 mystical. LUCK augments tame it.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Quick, 3, 1, 4, D::Physical, S::Dexterity);
				W.HitsPerSwing = 2;
				L.Add(MakeWeapon("TwinDaggers", LOCTEXT("TwinDaggers", "Twin daggers"), R::Common, FBabelStatRequirement::Make(0, 14), W,
					LOCTEXT("TwinDaggersD", "3 + 1d4 physical, twice per swing.")));
			}
			L.Add(MakeWeapon("ThornStaff", LOCTEXT("ThornStaff", "Thorn staff"), R::Common, FBabelStatRequirement::Make(0, 0, 14),
				Weapon(F::Focus, Sh::Steady, 5, 1, 6, D::Mystical, S::Intelligence), LOCTEXT("ThornStaffD", "5 + 1d6 mystical.")));
			L.Add(MakeWeapon("PactFork", LOCTEXT("PactFork", "Pact fork"), R::Common, FBabelStatRequirement::Make(0, 0, 14),
				Weapon(F::Focus, Sh::Swingy, 0, 2, 8, D::Mystical, S::Intelligence), LOCTEXT("PactForkD", "Swingy: 2d8 mystical.")));
			L.Add(MakeWeapon("BubblingWand", LOCTEXT("BubblingWand", "Bubbling wand"), R::Common, FBabelStatRequirement::Make(0, 0, 14),
				Weapon(F::Focus, Sh::Steady, 5, 1, 6, D::Mystical, S::Intelligence), LOCTEXT("BubblingWandD", "5 + 1d6 mystical.")));
			{
				FBabelWeaponProfile W = Weapon(F::Natural, Sh::Steady, 6, 1, 6, D::Crushing, S::Strength);
				W.PoiseDamage = 20.f;
				L.Add(MakeWeapon("ClawsAndBite", LOCTEXT("ClawsAndBite", "Claws and bite"), R::Common, FBabelStatRequirement(),
					W, LOCTEXT("ClawsD", "6 + 1d6 crushing. Can't be unequipped.")));
			}

			// ---- Upgrades and alternates (found as rewards) ----
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Steady, 7, 1, 6, D::Physical, S::Strength);
				W.ComboLength = 3;
				W.SwingTime = 0.65f;
				L.Add(MakeWeapon("BronzeKhopesh", LOCTEXT("BronzeKhopesh", "Bronze khopesh"), R::Common, FBabelStatRequirement::Make(13, 12), W,
					LOCTEXT("KhopeshD", "7 + 1d6 physical, quicker than a greatsword.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Steady, 11, 1, 6, D::Physical, S::Strength);
				L.Add(MakeWeapon("GreatswordPlus2", LOCTEXT("GreatswordPlus2", "Tempered greatsword +2"), R::Rare, FBabelStatRequirement::Make(16), W,
					LOCTEXT("Gs2D", "Upgrades raise the base, not the die: 11 + 1d6.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Steady, 9, 1, 6, D::Physical, S::Strength);
				W.FlatBonusDamage = 2;
				W.FlatBonusType = D::Mystical;
				FBabelItemDef I = MakeWeapon("SeraphsEdge", LOCTEXT("SeraphsEdge", "Seraph's Edge"), R::Epic, FBabelStatRequirement::Make(15, 0, 12), W,
					LOCTEXT("SeraphsEdgeD", "9 + 1d6 physical, +2 mystical."));
				I.Force = EBabelForce::Angelic;
				L.Add(I);
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blunt, Sh::Steady, 10, 1, 8, D::Crushing, S::Strength);
				W.ComboLength = 2;
				W.SwingTime = 0.95f;
				W.StaminaPerSwing = 24.f;
				W.PoiseDamage = 28.f;
				L.Add(MakeWeapon("KilnMaul", LOCTEXT("KilnMaul", "Kiln maul"), R::Rare, FBabelStatRequirement::Make(16), W,
					LOCTEXT("KilnMaulD", "10 + 1d8 crushing. Slow, breaks poise.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Polearms, Sh::Steady, 7, 1, 8, D::Physical, S::Dexterity);
				W.Range = 260.f;
				W.ArcDegrees = 25.f;
				L.Add(MakeWeapon("ScribeSpear", LOCTEXT("ScribeSpear", "Scribe's spear"), R::Common, FBabelStatRequirement::Make(12, 14), W,
					LOCTEXT("ScribeSpearD", "7 + 1d8 physical, long reach.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Cards, Sh::Swingy, 0, 2, 10, D::Mystical, S::Luck);
				FBabelItemDef I = MakeWeapon("GildedDeck", LOCTEXT("GildedDeck", "Gilded deck"), R::Epic, FBabelStatRequirement::Make(0, 0, 0, 16), W,
					LOCTEXT("GildedDeckD", "Luck weapons grow their dice: 2d10 mystical."));
				L.Add(I);
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Quick, 4, 1, 4, D::Physical, S::Dexterity);
				W.HitsPerSwing = 2;
				W.FlatBonusDamage = 1;
				W.FlatBonusType = D::Mystical;
				FBabelItemDef I = MakeWeapon("InfernalFangs", LOCTEXT("InfernalFangs", "Infernal fangs"), R::Rare, FBabelStatRequirement::Make(0, 15), W,
					LOCTEXT("FangsD", "4 + 1d4 physical twice, +1 mystical."));
				I.Force = EBabelForce::Demonic;
				L.Add(I);
			}

			// ---- Status weapons: each one changes how fights play ----
			using St = EBabelStatus;
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Quick, 4, 1, 4, D::Physical, S::Dexterity);
				W.OnHitStatus = FBabelStatusApplication::Make(St::Chill, 0.25f);
				FBabelItemDef I = MakeWeapon("FrostSickle", LOCTEXT("FrostSickle", "Frost sickle"), R::Rare, FBabelStatRequirement::Make(0, 14, 12), W,
					LOCTEXT("FrostSickleD", "4 + 1d4 physical. 25% to chill: slower enemies, longer wind-ups."));
				I.Force = EBabelForce::Spirit;
				L.Add(I);
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blunt, Sh::Swingy, 0, 2, 8, D::Crushing, S::Strength);
				W.ComboLength = 3;
				W.SwingTime = 0.8f;
				W.StaminaPerSwing = 20.f;
				W.PoiseDamage = 22.f;
				W.OnHitStatus = FBabelStatusApplication::Make(St::Burn, 0.35f);
				FBabelItemDef I = MakeWeapon("EmberFlail", LOCTEXT("EmberFlail", "Ember flail"), R::Rare, FBabelStatRequirement::Make(14, 0, 0, 12), W,
					LOCTEXT("EmberFlailD", "Swingy: 2d8 crushing. 35% to burn."));
				I.Force = EBabelForce::Demonic;
				L.Add(I);
			}
			{
				FBabelWeaponProfile W = Weapon(F::Polearms, Sh::Steady, 8, 1, 8, D::Physical, S::Strength);
				W.Range = 270.f;
				W.ArcDegrees = 30.f;
				W.SwingTime = 0.85f;
				W.PoiseDamage = 20.f;
				W.OnHitStatus = FBabelStatusApplication::Make(St::Sunder, 0.3f);
				L.Add(MakeWeapon("ObsidianGlaive", LOCTEXT("ObsidianGlaive", "Obsidian glaive"), R::Rare, FBabelStatRequirement::Make(15, 12), W,
					LOCTEXT("ObsidianGlaiveD", "8 + 1d8 physical, long reach. 30% to sunder (-15 defense, stacks 3).")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Blades, Sh::Steady, 6, 1, 6, D::Physical, S::Dexterity);
				W.SwingTime = 0.6f;
				W.OnHitStatus = FBabelStatusApplication::Make(St::Bleed, 0.5f);
				L.Add(MakeWeapon("HookedKhopesh", LOCTEXT("HookedKhopesh", "Hooked khopesh"), R::Rare, FBabelStatRequirement::Make(12, 14), W,
					LOCTEXT("HookedKhopeshD", "6 + 1d6 physical. 50% to bleed; 5 stacks burst.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Focus, Sh::Steady, 6, 1, 6, D::Mystical, S::Intelligence);
				W.ComboLength = 3;
				W.OnHitStatus = FBabelStatusApplication::Make(St::Sunder, 0.2f);
				FBabelItemDef I = MakeWeapon("ScribesTome", LOCTEXT("ScribesTome", "Scribe's tome"), R::Rare, FBabelStatRequirement::Make(0, 0, 15), W,
					LOCTEXT("ScribesTomeD", "6 + 1d6 mystical at range. Words that unmake armor: 20% to sunder."));
				I.Force = EBabelForce::Angelic;
				L.Add(I);
			}
			{
				FBabelWeaponProfile W = Weapon(F::Thrown, Sh::Swingy, 0, 2, 6, D::Crushing, S::Luck);
				W.ComboLength = 3;
				W.SwingTime = 0.55f;
				L.Add(MakeWeapon("BoneDice", LOCTEXT("BoneDice", "Bone dice"), R::Common, FBabelStatRequirement::Make(0, 0, 0, 14), W,
					LOCTEXT("BoneDiceD", "Thrown, swingy: 2d6 crushing. The gambler's sling.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Instruments, Sh::Steady, 4, 1, 8, D::Mystical, S::Luck);
				W.Range = 320.f;
				W.ArcDegrees = 50.f;
				W.OnHitStatus = FBabelStatusApplication::Make(St::Chill, 0.2f);
				L.Add(MakeWeapon("LyreOfBabel", LOCTEXT("LyreOfBabel", "Lyre of Babel"), R::Epic, FBabelStatRequirement::Make(0, 0, 13, 13), W,
					LOCTEXT("LyreOfBabelD", "4 + 1d8 mystical in a wide arc. Every tongue at once: 20% to chill.")));
			}
			{
				FBabelWeaponProfile W = Weapon(F::Thrown, Sh::Steady, 5, 1, 6, D::Physical, S::Dexterity);
				W.SwingTime = 0.6f;
				W.OnHitStatus = FBabelStatusApplication::Make(St::Bleed, 0.25f);
				L.Add(MakeWeapon("SlingOfUr", LOCTEXT("SlingOfUr", "Sling of Ur"), R::Common, FBabelStatRequirement::Make(0, 13), W,
					LOCTEXT("SlingOfUrD", "5 + 1d6 physical at range. Sharp stones: 25% to bleed.")));
			}

			// ---- Starting armor ----
			L.Add(MakeArmor("FarmhandJerkin", LOCTEXT("FarmhandJerkin", "Farmhand's jerkin"), EBabelGearSlot::Chest, EBabelArmorWeight::Medium, 20, 15, 0, FBabelStatRequirement()));
			L.Add(MakeArmor("IronCap", LOCTEXT("IronCap", "Iron cap"), EBabelGearSlot::Head, EBabelArmorWeight::Heavy, 12, 8, 0, FBabelStatRequirement::Make(12)));
			L.Add(MakeArmor("PerformerCoat", LOCTEXT("PerformerCoat", "Performer's coat"), EBabelGearSlot::Chest, EBabelArmorWeight::Light, 10, 0, 15, FBabelStatRequirement()));
			L.Add(MakeArmor("ShadowWraps", LOCTEXT("ShadowWraps", "Shadow wraps"), EBabelGearSlot::Chest, EBabelArmorWeight::Light, 14, 0, 5, FBabelStatRequirement()));
			L.Add(MakeArmor("BarkMantle", LOCTEXT("BarkMantle", "Bark mantle"), EBabelGearSlot::Chest, EBabelArmorWeight::Medium, 18, 10, 15, FBabelStatRequirement()));
			L.Add(MakeArmor("PactRobes", LOCTEXT("PactRobes", "Pact robes"), EBabelGearSlot::Chest, EBabelArmorWeight::Light, 6, 0, 25, FBabelStatRequirement()));
			L.Add(MakeArmor("AlchemistRobe", LOCTEXT("AlchemistRobe", "Alchemist's robe"), EBabelGearSlot::Chest, EBabelArmorWeight::Light, 8, 0, 22, FBabelStatRequirement()));
			L.Add(MakeArmor("ThickScales", LOCTEXT("ThickScales", "Thick scales"), EBabelGearSlot::Chest, EBabelArmorWeight::Heavy, 30, 30, 0, FBabelStatRequirement()));

			// ---- Set pieces ----
			L.Add(MakeArmor("SeraphHelm", LOCTEXT("SeraphHelm", "Seraph's halo-helm"), EBabelGearSlot::Head, EBabelArmorWeight::Medium, 14, 6, 14, FBabelStatRequirement::Make(0, 0, 12), EBabelSetId::SeraphsVigil, EBabelForce::Angelic));
			L.Add(MakeArmor("SeraphMail", LOCTEXT("SeraphMail", "Seraph's mail"), EBabelGearSlot::Chest, EBabelArmorWeight::Medium, 28, 12, 18, FBabelStatRequirement::Make(13, 0, 12), EBabelSetId::SeraphsVigil, EBabelForce::Angelic));
			L.Add(MakeArmor("SeraphGauntlets", LOCTEXT("SeraphGauntlets", "Seraph's gauntlets"), EBabelGearSlot::Hands, EBabelArmorWeight::Medium, 10, 4, 8, FBabelStatRequirement::Make(0, 0, 12), EBabelSetId::SeraphsVigil, EBabelForce::Angelic));
			L.Add(MakeArmor("SeraphGreaves", LOCTEXT("SeraphGreaves", "Seraph's greaves"), EBabelGearSlot::Feet, EBabelArmorWeight::Medium, 10, 6, 8, FBabelStatRequirement::Make(0, 0, 12), EBabelSetId::SeraphsVigil, EBabelForce::Angelic));

			L.Add(MakeArmor("ContractHorns", LOCTEXT("ContractHorns", "Contract horns"), EBabelGearSlot::Head, EBabelArmorWeight::Light, 8, 4, 16, FBabelStatRequirement::Make(0, 0, 13), EBabelSetId::InfernalContract, EBabelForce::Demonic));
			L.Add(MakeArmor("ContractHide", LOCTEXT("ContractHide", "Contract hide"), EBabelGearSlot::Chest, EBabelArmorWeight::Medium, 22, 10, 20, FBabelStatRequirement::Make(12, 0, 13), EBabelSetId::InfernalContract, EBabelForce::Demonic));
			L.Add(MakeArmor("ContractClaws", LOCTEXT("ContractClaws", "Contract claws"), EBabelGearSlot::Hands, EBabelArmorWeight::Light, 6, 2, 10, FBabelStatRequirement::Make(0, 0, 13), EBabelSetId::InfernalContract, EBabelForce::Demonic));
			L.Add(MakeArmor("ContractHooves", LOCTEXT("ContractHooves", "Contract hooves"), EBabelGearSlot::Feet, EBabelArmorWeight::Light, 6, 4, 10, FBabelStatRequirement::Make(0, 0, 13), EBabelSetId::InfernalContract, EBabelForce::Demonic));

			L.Add(MakeArmor("AncestorMask", LOCTEXT("AncestorMask", "Ancestor mask"), EBabelGearSlot::Head, EBabelArmorWeight::Light, 8, 2, 12, FBabelStatRequirement::Make(0, 0, 0, 13), EBabelSetId::AncestorsBreath, EBabelForce::Spirit));
			L.Add(MakeArmor("AncestorShroud", LOCTEXT("AncestorShroud", "Ancestor shroud"), EBabelGearSlot::Chest, EBabelArmorWeight::Light, 14, 4, 18, FBabelStatRequirement::Make(0, 0, 0, 13), EBabelSetId::AncestorsBreath, EBabelForce::Spirit));
			L.Add(MakeArmor("AncestorBands", LOCTEXT("AncestorBands", "Ancestor bands"), EBabelGearSlot::Hands, EBabelArmorWeight::Light, 6, 2, 8, FBabelStatRequirement::Make(0, 12, 0, 12), EBabelSetId::AncestorsBreath, EBabelForce::Spirit));
			L.Add(MakeArmor("AncestorSteps", LOCTEXT("AncestorSteps", "Ancestor steps"), EBabelGearSlot::Feet, EBabelArmorWeight::Light, 6, 2, 8, FBabelStatRequirement::Make(0, 12, 0, 12), EBabelSetId::AncestorsBreath, EBabelForce::Spirit));

			L.Add(MakeArmor("ZigguratHelm", LOCTEXT("ZigguratHelm", "Ziggurat bronze helm"), EBabelGearSlot::Head, EBabelArmorWeight::Heavy, 18, 12, 0, FBabelStatRequirement::Make(14), EBabelSetId::ZigguratBronze, EBabelForce::Culture));
			L.Add(MakeArmor("ZigguratPlate", LOCTEXT("ZigguratPlate", "Ziggurat bronze plate"), EBabelGearSlot::Chest, EBabelArmorWeight::Heavy, 40, 25, 0, FBabelStatRequirement::Make(15), EBabelSetId::ZigguratBronze, EBabelForce::Culture));
			L.Add(MakeArmor("ZigguratGauntlets", LOCTEXT("ZigguratGauntlets", "Ziggurat bronze gauntlets"), EBabelGearSlot::Hands, EBabelArmorWeight::Heavy, 14, 8, 0, FBabelStatRequirement::Make(14), EBabelSetId::ZigguratBronze, EBabelForce::Culture));
			L.Add(MakeArmor("ZigguratSabatons", LOCTEXT("ZigguratSabatons", "Ziggurat bronze sabatons"), EBabelGearSlot::Feet, EBabelArmorWeight::Heavy, 14, 10, 0, FBabelStatRequirement::Make(14), EBabelSetId::ZigguratBronze, EBabelForce::Culture));

			// ---- Off hands ----
			L.Add(MakeArmor("KilnShield", LOCTEXT("KilnShield", "Kiln-brick shield"), EBabelGearSlot::OffHand, EBabelArmorWeight::Heavy, 20, 20, 0, FBabelStatRequirement::Make(14)));
			L.Add(MakeArmor("ScribeTablet", LOCTEXT("ScribeTablet", "Scribe's tablet"), EBabelGearSlot::OffHand, EBabelArmorWeight::None, 0, 0, 25, FBabelStatRequirement::Make(0, 0, 13)));

			// ---- Trinkets and relics ----
			L.Add(MakeTrinket("LuckyKnucklebone", LOCTEXT("LuckyKnucklebone", "Lucky knucklebone"), EBabelGearSlot::Trinket1, FBabelStatRequirement::Make(0, 0, 0, 11), EBabelStat::Luck, 2));
			L.Add(MakeTrinket("OxTooth", LOCTEXT("OxTooth", "Ox-tooth necklace"), EBabelGearSlot::Trinket1, FBabelStatRequirement::Make(13), EBabelStat::Strength, 1));
			L.Add(MakeTrinket("QuillRing", LOCTEXT("QuillRing", "Scribe's quill ring"), EBabelGearSlot::Trinket1, FBabelStatRequirement::Make(0, 0, 12), EBabelStat::Intelligence, 1, 10));
			L.Add(MakeTrinket("FeatherAnklet", LOCTEXT("FeatherAnklet", "Feather anklet"), EBabelGearSlot::Trinket1, FBabelStatRequirement::Make(0, 12), EBabelStat::Dexterity, 1));
			L.Add(MakeTrinket("SeraphFeather", LOCTEXT("SeraphFeather", "Seraph feather"), EBabelGearSlot::Trinket1, FBabelStatRequirement::Make(0, 0, 12, 13), EBabelStat::Luck, 1, 15,
				EBabelSetId::None, EBabelForce::Angelic, LOCTEXT("SeraphFeatherD", "The doc's example: needs LUCK 13 and INT 12.")));
			L.Add(MakeTrinket("BrickOfTheFirstCourse", LOCTEXT("BrickFirst", "Brick of the first course"), EBabelGearSlot::Relic, FBabelStatRequirement(), EBabelStat::Strength, 1, 10,
				EBabelSetId::None, EBabelForce::Culture, LOCTEXT("BrickFirstD", "A relic from the Tower's foundations.")));
			L.Add(MakeTrinket("TongueStoneShard", LOCTEXT("TongueStone", "Tongue-stone shard"), EBabelGearSlot::Relic, FBabelStatRequirement::Make(0, 0, 12), EBabelStat::Intelligence, 2, 0,
				EBabelSetId::None, EBabelForce::Neutral, LOCTEXT("TongueStoneD", "A word of another tongue.")));

			// ---- Hybrid sets with data-driven bonuses (Data/BabelSets) ----
			BabelSets::AppendItems(L);

			return L;
		}();
		return List;
	}

	const TArray<FBabelAugmentDef>& Augments()
	{
		static TArray<FBabelAugmentDef> List = []()
		{
			using E = EBabelAugmentEffect;
			using Fo = EBabelForce;
			using R = EBabelRarity;
			TArray<FBabelAugmentDef> L;

			// ---- Dice augments, exactly the design doc table ----
			L.Add(Aug("LoadedDie", LOCTEXT("LoadedDie", "Loaded Die"), LOCTEXT("LoadedDieD", "Every 6 you roll on a weapon die adds +1 to that hit."), E::LoadedDie, FBabelStatRequirement::Make(0, 0, 0, 12), Fo::Spirit));
			L.Add(Aug("SecondChance", LOCTEXT("SecondChance", "Second Chance"), LOCTEXT("SecondChanceD", "Reroll any 5 once. Pairs with Loaded Die to chase 6s."), E::SecondChance, FBabelStatRequirement::Make(0, 0, 0, 14), Fo::Spirit, R::Rare));
			L.Add(Aug("WeightedDice", LOCTEXT("WeightedDice", "Weighted Dice"), LOCTEXT("WeightedDiceD", "Luck weapons can't roll below half their max."), E::WeightedDice, FBabelStatRequirement::Make(0, 0, 0, 13), Fo::Spirit));
			L.Add(Aug("SixesExplode", LOCTEXT("SixesExplode", "Sixes Explode"), LOCTEXT("SixesExplodeD", "A 6 rolls another die and adds it. Can chain."), E::SixesExplode, FBabelStatRequirement::Make(0, 0, 0, 16), Fo::Demonic, R::Epic));
			L.Add(Aug("SnakeEyes", LOCTEXT("SnakeEyes", "Snake Eyes"), LOCTEXT("SnakeEyesD", "Rolling a 1 refunds the swing's stamina."), E::SnakeEyes, FBabelStatRequirement::Make(0, 0, 0, 13), Fo::Demonic));
			L.Add(Aug("HeavyHand", LOCTEXT("HeavyHand", "Heavy Hand"), LOCTEXT("HeavyHandD", "Heavy attack dice can't roll below 3."), E::HeavyHand, FBabelStatRequirement::Make(13), Fo::Neutral));
			L.Add(Aug("BrutalRolls", LOCTEXT("BrutalRolls", "Brutal Rolls"), LOCTEXT("BrutalRollsD", "Roll damage twice, keep the higher."), E::BrutalRolls, FBabelStatRequirement::Make(16), Fo::Demonic, R::Epic));
			L.Add(Aug("QuickHands", LOCTEXT("QuickHands", "Quick Hands"), LOCTEXT("QuickHandsD", "Every 4th light attack adds 1d4."), E::QuickHands, FBabelStatRequirement::Make(0, 13), Fo::Neutral));
			L.Add(Aug("PerfectRead", LOCTEXT("PerfectRead", "Perfect Read"), LOCTEXT("PerfectReadD", "Dodge through a hit and your next hit rolls max damage."), E::PerfectRead, FBabelStatRequirement::Make(0, 15), Fo::Angelic, R::Rare));
			{
				FBabelAugmentDef A = Aug("ArcaneDice", LOCTEXT("ArcaneDice", "Arcane Dice"), LOCTEXT("ArcaneDiceD", "Spell dice step up one size (d6 to d8)."), E::ArcaneDice, FBabelStatRequirement::Make(0, 0, 13), Fo::Angelic);
				A.bNeedsSpells = true;
				L.Add(A);
			}
			{
				FBabelAugmentDef A = Aug("EchoCast", LOCTEXT("EchoCast", "Echo Cast"), LOCTEXT("EchoCastD", "A spell that rolls doubles casts again at half damage."), E::EchoCast, FBabelStatRequirement::Make(0, 0, 16), Fo::Angelic, R::Epic);
				A.bNeedsSpells = true;
				L.Add(A);
			}
			L.Add(Aug("Spellblade", LOCTEXT("Spellblade", "Spellblade"), LOCTEXT("SpellbladeD", "Weapon hits add 1d6 mystical."), E::Spellblade, FBabelStatRequirement::Make(14, 0, 14), Fo::Angelic));
			L.Add(Aug("GamblersEdge", LOCTEXT("GamblersEdge", "Gambler's Edge"), LOCTEXT("GamblersEdgeD", "Crits refund your dodge."), E::GamblersEdge, FBabelStatRequirement::Make(0, 14, 0, 14), Fo::Spirit));
			L.Add(Aug("JuggernautsFortune", LOCTEXT("JuggernautsFortune", "Juggernaut's Fortune"), LOCTEXT("JuggernautsFortuneD", "A killing blow on you rolls a d20; 15+ leaves you at 1 HP."), E::JuggernautsFortune, FBabelStatRequirement::Make(15, 0, 0, 13), Fo::Demonic));
			{
				FBabelAugmentDef A = Aug("TrickshotScholar", LOCTEXT("TrickshotScholar", "Trickshot Scholar"), LOCTEXT("TrickshotScholarD", "Projectiles bounce once for every 5 or 6 rolled."), E::TrickshotScholar, FBabelStatRequirement::Make(0, 13, 13), Fo::Spirit);
				A.bNeedsSpells = true;
				L.Add(A);
			}
			L.Add(Aug("TowersFavor", LOCTEXT("TowersFavor", "Tower's Favor"), LOCTEXT("TowersFavorD", "Once per duel, your first hit sets every die to its max."), E::TowersFavor, FBabelStatRequirement::Make(12, 12, 12, 12), Fo::Neutral, R::Legendary));

			// ---- Combat augments ----
			L.Add(Aug("KeenEdge", LOCTEXT("KeenEdge", "Keen Edge"), LOCTEXT("KeenEdgeD", "Crit on 19-20."), E::KeenEdge, FBabelStatRequirement::Make(0, 12, 0, 12), Fo::Neutral, R::Rare, 1.f));
			L.Add(Aug("IronSkin", LOCTEXT("IronSkin", "Iron Skin"), LOCTEXT("IronSkinD", "+25 Armor."), E::IronSkin, FBabelStatRequirement::Make(12), Fo::Angelic, R::Common, 25.f));
			L.Add(Aug("StoneStance", LOCTEXT("StoneStance", "Stone Stance"), LOCTEXT("StoneStanceD", "+25 Poise rating (less crushing damage)."), E::StoneStance, FBabelStatRequirement::Make(13), Fo::Neutral, R::Common, 25.f));
			L.Add(Aug("RuneWard", LOCTEXT("RuneWard", "Rune Ward"), LOCTEXT("RuneWardD", "+25 Ward (less mystical damage)."), E::RuneWard, FBabelStatRequirement::Make(0, 0, 12), Fo::Angelic, R::Common, 25.f));
			L.Add(Aug("SecondWind", LOCTEXT("SecondWind", "Second Wind"), LOCTEXT("SecondWindD", "+30% stamina regeneration."), E::SecondWind, FBabelStatRequirement::Make(0, 12), Fo::Spirit, R::Common, 30.f));
			L.Add(Aug("Bloodthirst", LOCTEXT("Bloodthirst", "Bloodthirst"), LOCTEXT("BloodthirstD", "Heal 8 when you stagger an enemy."), E::Bloodthirst, FBabelStatRequirement::Make(13), Fo::Demonic, R::Common, 8.f));
			L.Add(Aug("Riposteur", LOCTEXT("Riposteur", "Riposteur"), LOCTEXT("RiposteurD", "Ripostes deal 2x instead of 1.5x."), E::Riposteur, FBabelStatRequirement::Make(0, 14), Fo::Angelic, R::Rare, 50.f));
			L.Add(Aug("Unshakable", LOCTEXT("Unshakable", "Unshakable"), LOCTEXT("UnshakableD", "+25 max poise."), E::Unshakable, FBabelStatRequirement::Make(14), Fo::Neutral, R::Common, 25.f));
			L.Add(Aug("Vigor", LOCTEXT("Vigor", "Vigor"), LOCTEXT("VigorD", "+20 max HP."), E::Vigor, FBabelStatRequirement(), Fo::Neutral, R::Common, 20.f));

			// ---- Telegraph augments: builds that answer enemy patterns ----
			L.Add(Aug("Slipstream", LOCTEXT("Slipstream", "Slipstream"), LOCTEXT("SlipstreamD", "Perfect dodge window +0.1 s. Perfect dodges refund 25 stamina."), E::Slipstream, FBabelStatRequirement::Make(0, 14), Fo::Spirit, R::Common, 0.1f));
			L.Add(Aug("Afterimage", LOCTEXT("Afterimage", "Afterimage"), LOCTEXT("AfterimageD", "A perfect dodge leaves an afterimage that bursts for 2d6 mystical."), E::Afterimage, FBabelStatRequirement::Make(0, 15, 12), Fo::Spirit, R::Rare));
			L.Add(Aug("MirrorWard", LOCTEXT("MirrorWard", "Mirror Ward"), LOCTEXT("MirrorWardD", "Parried projectiles fly back at the shooter for double damage."), E::MirrorWard, FBabelStatRequirement::Make(0, 0, 14), Fo::Angelic, R::Rare));
			{
				FBabelAugmentDef A = Aug("Foresight", LOCTEXT("Foresight", "Foresight"), LOCTEXT("ForesightD", "Enemy telegraphs last 20% longer. Stacks."), E::Foresight, FBabelStatRequirement::Make(0, 0, 13), Fo::Angelic, R::Common, 20.f);
				A.bStackable = true;
				L.Add(A);
			}
			L.Add(Aug("Stonewall", LOCTEXT("Stonewall", "Stonewall"), LOCTEXT("StonewallD", "Block unblockable (orange) attacks, at triple stamina cost."), E::Stonewall, FBabelStatRequirement::Make(16), Fo::Neutral, R::Rare));
			L.Add(Aug("Punisher", LOCTEXT("Punisher", "Punisher"), LOCTEXT("PunisherD", "Hits on an enemy recovering from its attack add 1d6."), E::Punisher, FBabelStatRequirement::Make(13, 13), Fo::Demonic));
			L.Add(Aug("HazardWalker", LOCTEXT("HazardWalker", "Hazard Walker"), LOCTEXT("HazardWalkerD", "Burning ground doesn't burn you."), E::HazardWalker, FBabelStatRequirement::Make(0, 13, 0, 12), Fo::Demonic));

			// ---- Statuses, combos and weapon arts ----
			L.Add(Aug("Kindling", LOCTEXT("Kindling", "Kindling"), LOCTEXT("KindlingD", "Hits have a 20% chance to burn."), E::Kindling, FBabelStatRequirement::Make(0, 0, 13), Fo::Demonic, R::Common, 20.f));
			L.Add(Aug("Frostbite", LOCTEXT("Frostbite", "Frostbite"), LOCTEXT("FrostbiteD", "Hits have a 15% chance to chill."), E::Frostbite, FBabelStatRequirement::Make(0, 12, 13), Fo::Spirit, R::Common, 15.f));
			L.Add(Aug("Hemorrhage", LOCTEXT("Hemorrhage", "Hemorrhage"), LOCTEXT("HemorrhageD", "Hits have a 30% chance to add a bleed stack. Five stacks burst."), E::Hemorrhage, FBabelStatRequirement::Make(0, 14), Fo::Demonic, R::Common, 30.f));
			L.Add(Aug("Shatter", LOCTEXT("Shatter", "Shatter"), LOCTEXT("ShatterD", "Heavy hits on a chilled target add 1d8 crushing and break the chill."), E::Shatter, FBabelStatRequirement::Make(15, 0, 12), Fo::Spirit, R::Rare));
			L.Add(Aug("Executioner", LOCTEXT("Executioner", "Executioner"), LOCTEXT("ExecutionerD", "Hits on targets under 25% health add 1d8."), E::Executioner, FBabelStatRequirement::Make(14, 0, 0, 12), Fo::Neutral, R::Rare));
			L.Add(Aug("Momentum", LOCTEXT("Momentum", "Momentum"), LOCTEXT("MomentumD", "Each hit of a light chain deals +1 more than the last, up to +3."), E::Momentum, FBabelStatRequirement::Make(0, 13), Fo::Neutral, R::Common));
			{
				FBabelAugmentDef A = Aug("ArtMastery", LOCTEXT("ArtMastery", "Art Mastery"), LOCTEXT("ArtMasteryD", "Weapon art cooldown -25%. Stacks."), E::ArtMastery, FBabelStatRequirement::Make(12, 12), Fo::Angelic, R::Common, 25.f);
				A.bStackable = true;
				L.Add(A);
			}
			// ---- Learned skills ----
			L.Add(Aug("Bloodrush", LOCTEXT("Bloodrush", "Bloodrush"), LOCTEXT("BloodrushD", "Every kill takes 2s off all your skill and art cooldowns."), E::Bloodrush, FBabelStatRequirement::Make(13), Fo::Demonic, R::Rare, 2.f));
			L.Add(Aug("RuneResonance", LOCTEXT("RuneResonance", "Rune Resonance"), LOCTEXT("RuneResonanceD", "Skills with a rune deal +2."), E::RuneResonance, FBabelStatRequirement::Make(0, 0, 13), Fo::Angelic, R::Common, 2.f));
			L.Add(Aug("EchoChamber", LOCTEXT("EchoChamber", "Echo Chamber"), LOCTEXT("EchoChamberD", "Echoes of your skills hit for 80% instead of half."), E::EchoChamber, FBabelStatRequirement::Make(0, 0, 12, 12), Fo::Spirit, R::Rare));
			L.Add(Aug("FollowThrough", LOCTEXT("FollowThrough", "Follow Through"), LOCTEXT("FollowThroughD", "After a skill, your next 2 light attacks add 1d6."), E::FollowThrough, FBabelStatRequirement::Make(0, 13), Fo::Neutral, R::Common));
			L.Add(Aug("QuickStudy", LOCTEXT("QuickStudy", "Quick Study"), LOCTEXT("QuickStudyD", "The Tower's shrines offer 4 skills instead of 3."), E::QuickStudy, FBabelStatRequirement::Make(0, 0, 12), Fo::Neutral, R::Common));
			L.Add(Aug("Wellspring", LOCTEXT("Wellspring", "Wellspring"), LOCTEXT("WellspringD", "Skills cost 30% less stamina."), E::Wellspring, FBabelStatRequirement::Make(0, 11), Fo::Spirit, R::Common, 30.f));
			L.Add(Aug("KeenMind", LOCTEXT("KeenMind", "Keen Mind"), LOCTEXT("KeenMindD", "Skill hits crit 2 lower on the d20."), E::KeenMind, FBabelStatRequirement::Make(0, 0, 0, 13), Fo::Angelic, R::Rare, 2.f));

			L.Add(Aug("Opportunist", LOCTEXT("Opportunist", "Opportunist"), LOCTEXT("OpportunistD", "+1d4 for each different status on the target."), E::Opportunist, FBabelStatRequirement::Make(0, 12, 0, 14), Fo::Spirit, R::Rare));

			// ---- Omens: what a hit does, not how big it is. Each leaves something you can see. ----
			L.Add(Aug("Arcwire", LOCTEXT("Arcwire", "Arcwire"),
				LOCTEXT("ArcwireD", "Light blows jump to the 2 nearest other enemies for 1d4+2 mystical. Crowds become conductors."),
				E::Arcwire, FBabelStatRequirement::Make(0, 0, 13), Fo::Angelic, R::Rare, 2.f));
			L.Add(Aug("Reckoning", LOCTEXT("Reckoning", "Reckoning"),
				LOCTEXT("ReckoningD", "Heavies plant a seal. Each of your hits feeds it, and 1.1s later it bursts for 1d6 + 3 per stack. Heavy, then flurry."),
				E::Reckoning, FBabelStatRequirement::Make(13, 0, 12), Fo::Demonic, R::Epic, 3.f));
			L.Add(Aug("Afterquake", LOCTEXT("Afterquake", "Afterquake"),
				LOCTEXT("AfterquakeD", "Heavies leave a ring in the ground that bursts again half a second later. Hit, step out, let it land."),
				E::Afterquake, FBabelStatRequirement::Make(14), Fo::Neutral, R::Rare));
			L.Add(Aug("Undertow", LOCTEXT("Undertow", "Undertow"),
				LOCTEXT("UndertowD", "Dash strikes drag every enemy near the one you hit into it. Gather them, then cleave."),
				E::Undertow, FBabelStatRequirement::Make(0, 12, 12), Fo::Spirit, R::Epic));
			L.Add(Aug("Unnerve", LOCTEXT("Unnerve", "Unnerve"),
				LOCTEXT("UnnerveD", "Dash strikes and chain finishers unnerve: the enemy deals 30% less damage for 4s."),
				E::Unnerve, FBabelStatRequirement::Make(0, 13), Fo::Spirit, R::Common, 30.f));
			L.Add(Aug("Retort", LOCTEXT("Retort", "Retort"),
				LOCTEXT("RetortD", "A parry answers with a crushing shockwave in front of you (2d8, staggers small foes). One parry, a whole line."),
				E::Retort, FBabelStatRequirement::Make(0, 14), Fo::Angelic, R::Rare));
			L.Add(Aug("LaidBare", LOCTEXT("LaidBare", "Laid Bare"),
				LOCTEXT("LaidBareD", "Heavies and chain finishers expose the enemy for 3s: it takes 20% more damage from everything."),
				E::LaidBare, FBabelStatRequirement::Make(14), Fo::Neutral, R::Rare, 20.f));
			L.Add(Aug("Overwhelm", LOCTEXT("Overwhelm", "Overwhelm"),
				LOCTEXT("OverwhelmD", "Every 10th landed swing overwhelms: 6% of your max HP + 6 crushing, and it staggers. Bigger body, bigger blow."),
				E::Overwhelm, FBabelStatRequirement::Make(15, 0, 0, 12), Fo::Demonic, R::Epic, 6.f));
			L.Add(Aug("Overkill", LOCTEXT("Overkill", "Overkill"),
				LOCTEXT("OverkillD", "A killing blow's spare damage carries to the nearest enemy. Big hits never go to waste."),
				E::Overkill, FBabelStatRequirement::Make(0, 0, 0, 13), Fo::Neutral, R::Rare));
			L.Add(Aug("Grudge", LOCTEXT("Grudge", "Grudge"),
				LOCTEXT("GrudgeD", "Half of the damage you take comes back on your next landed hit, if you land it within 3s."),
				E::Grudge, FBabelStatRequirement::Make(13), Fo::Demonic, R::Common, 50.f));
			{
				using AR = FBabelAugmentRider;
				// Angelic + Demonic: the storm and the sentence.
				L.Add(Concord("StormVerdict", LOCTEXT("StormVerdict", "Storm Verdict"),
					LOCTEXT("StormVerdictD", "Light blows arc to 2 more enemies (1d4+3), heavies plant seals that burst for 1d6 + 3 per stack, and arcs feed the seals. Mark the crowd, then light it up."),
					Fo::Angelic, Fo::Demonic, E::Arcwire, 3.f, { AR::Make(E::Reckoning, 3.f) }));
				// Spirit + Demonic: the tide and the furnace.
				L.Add(Concord("RiptideFurnace", LOCTEXT("RiptideFurnace", "Riptide Furnace"),
					LOCTEXT("RiptideFurnaceD", "Dash strikes drag the crowd in, heavies leave aftershocks, and every 10th swing overwhelms for 6% max HP + 8. Pull, slam, slam again."),
					Fo::Spirit, Fo::Demonic, E::Undertow, 0.f, { AR::Make(E::Afterquake), AR::Make(E::Overwhelm, 8.f) }));
			}

			// ---- Concords: two forces agree on one gift (unlocked by holding 2 augments of each) ----
			{
				using AR = FBabelAugmentRider;
				// Angelic + Demonic: judgement and ruin.
				L.Add(Concord("SentenceAndSword", LOCTEXT("SentenceAndSword", "Sentence and Sword"),
					LOCTEXT("SentenceAndSwordD", "Ripostes hit 50% harder, every stagger you cause heals 8, and hits on a foe under 25% HP add 1d8. Parry, break, finish."),
					Fo::Angelic, Fo::Demonic, E::Riposteur, 50.f, { AR::Make(E::Bloodthirst, 8.f), AR::Make(E::Executioner) }));
				L.Add(Concord("HallowedPyre", LOCTEXT("HallowedPyre", "Hallowed Pyre"),
					LOCTEXT("HallowedPyreD", "Weapon hits add 1d6 mystical and burn 25% of the time; runed skills deal +2. Holy fire on every swing."),
					Fo::Angelic, Fo::Demonic, E::Spellblade, 0.f, { AR::Make(E::Kindling, 25.f), AR::Make(E::RuneResonance, 2.f) }));
				// Angelic + Spirit: sight and stillness.
				L.Add(Concord("ClearSight", LOCTEXT("ClearSight", "Clear Sight"),
					LOCTEXT("ClearSightD", "Telegraphs last 25% longer, the perfect dodge window grows by 0.08s, and a perfect dodge makes your next hit roll max."),
					Fo::Angelic, Fo::Spirit, E::PerfectRead, 0.f, { AR::Make(E::Foresight, 25.f), AR::Make(E::Slipstream, 0.08f) }));
				L.Add(Concord("LitanyOfEchoes", LOCTEXT("LitanyOfEchoes", "Litany of Echoes"),
					LOCTEXT("LitanyOfEchoesD", "Echoes hit for 80% instead of half, skill hits crit 1 lower, and runed skills deal +3. Build around your bar."),
					Fo::Angelic, Fo::Spirit, E::EchoChamber, 0.f, { AR::Make(E::KeenMind, 1.f), AR::Make(E::RuneResonance, 3.f) }));
				// Demonic + Spirit: hunger and luck.
				L.Add(Concord("HungryGhosts", LOCTEXT("HungryGhosts", "Hungry Ghosts"),
					LOCTEXT("HungryGhostsD", "Hits bleed 30% and chill 20% of the time, and add 1d4 for each different status on the target. Stack them, then cash in."),
					Fo::Demonic, Fo::Spirit, E::Opportunist, 0.f, { AR::Make(E::Hemorrhage, 30.f), AR::Make(E::Frostbite, 20.f) }));
				L.Add(Concord("DevilsDice", LOCTEXT("DevilsDice", "Devil's Dice"),
					LOCTEXT("DevilsDiceD", "6s explode and add +1, and a crit refunds your dodge. The luck build's ending."),
					Fo::Demonic, Fo::Spirit, E::SixesExplode, 0.f, { AR::Make(E::LoadedDie), AR::Make(E::GamblersEdge) }));
			}

			// ---- Trophies: claimed from floor guardians (choose 1 of 3 when one falls) ----
			{
				using AR = FBabelAugmentRider;
				// The Kilnmother: weight, heat and finishing.
				L.Add(Trophy("KilnmothersHeart", LOCTEXT("KilnmothersHeart", "Kilnmother's Heart"),
					LOCTEXT("KilnmothersHeartD", "+30 max HP, +30 max poise, and attackers take 6 when they hit you. Stand in it."),
					"Kilnmother", Fo::Neutral, E::Vigor, 30.f, { AR::Make(E::Unshakable, 30.f), AR::Make(E::Thorns, 6.f) }));
				L.Add(Trophy("ForgeSigil", LOCTEXT("ForgeSigil", "Forge Sigil"),
					LOCTEXT("ForgeSigilD", "Heavy dice never roll below 3, heavy hits shatter chills, and 8% of hits stagger. The heavy is the build."),
					"Kilnmother", Fo::Neutral, E::HeavyHand, 0.f, { AR::Make(E::Shatter), AR::Make(E::Bash, 8.f) }));
				L.Add(Trophy("EmberCrown", LOCTEXT("EmberCrown", "Ember Crown"),
					LOCTEXT("EmberCrownD", "Hits burn 30% of the time, burning ground can't hurt you, and wounded foes take +1d8."),
					"Kilnmother", Fo::Neutral, E::Kindling, 30.f, { AR::Make(E::HazardWalker), AR::Make(E::Executioner) }));
				// The Castellan: the perfect guard.
				L.Add(Trophy("CastellansOath", LOCTEXT("CastellansOath", "Castellan's Oath"),
					LOCTEXT("CastellansOathD", "Ripostes +75%, you can block orange attacks, and parried projectiles fly home. Never step back."),
					"Castellan", Fo::Angelic, E::Riposteur, 75.f, { AR::Make(E::Stonewall), AR::Make(E::MirrorWard) }));
				L.Add(Trophy("SeraphFeather", LOCTEXT("SeraphFeather", "Seraph Feather"),
					LOCTEXT("SeraphFeatherD", "Perfect dodge window +0.1s, perfect dodges leave a bursting afterimage, +10% move speed."),
					"Castellan", Fo::Angelic, E::Slipstream, 0.1f, { AR::Make(E::Afterimage), AR::Make(E::Swiftness, 10.f) }));
				L.Add(Trophy("GildedLitany", LOCTEXT("GildedLitany", "Gilded Litany"),
					LOCTEXT("GildedLitanyD", "Runed skills +3, skill hits crit 2 lower, and arts and skills cool down 20% faster."),
					"Castellan", Fo::Angelic, E::RuneResonance, 3.f, { AR::Make(E::KeenMind, 2.f), AR::Make(E::ArtMastery, 20.f) }));
				// The Choirmaster: hunger and tempo.
				L.Add(Trophy("HollowHymnal", LOCTEXT("HollowHymnal", "Hollow Hymnal"),
					LOCTEXT("HollowHymnalD", "Heal 6% of the damage you deal, staggers heal 10, and kills take 1.5s off every cooldown."),
					"Choirmaster", Fo::Demonic, E::Lifesteal, 6.f, { AR::Make(E::Bloodthirst, 10.f), AR::Make(E::Bloodrush, 1.5f) }));
				L.Add(Trophy("DevilsMetronome", LOCTEXT("DevilsMetronome", "Devil's Metronome"),
					LOCTEXT("DevilsMetronomeD", "Light chains build +1 per hit, every 4th light adds 1d4, and a skill powers your next two lights."),
					"Choirmaster", Fo::Demonic, E::Momentum, 0.f, { AR::Make(E::QuickHands), AR::Make(E::FollowThrough) }));
				L.Add(Trophy("BrimstoneBones", LOCTEXT("BrimstoneBones", "Brimstone Bones"),
					LOCTEXT("BrimstoneBonesD", "Roll damage twice and keep the higher, 6s explode, and a 1 refunds your stamina."),
					"Choirmaster", Fo::Demonic, E::BrutalRolls, 0.f, { AR::Make(E::SixesExplode), AR::Make(E::SnakeEyes) }));
				// The Rootmother: the slow kill and the long read.
				L.Add(Trophy("RootmothersSeed", LOCTEXT("RootmothersSeed", "Rootmother's Seed"),
					LOCTEXT("RootmothersSeedD", "Hits chill 25% and bleed 25% of the time, and add 1d4 for each different status on the target."),
					"Rootmother", Fo::Spirit, E::Opportunist, 0.f, { AR::Make(E::Frostbite, 25.f), AR::Make(E::Hemorrhage, 25.f) }));
				L.Add(Trophy("AncestorLantern", LOCTEXT("AncestorLantern", "Ancestor's Lantern"),
					LOCTEXT("AncestorLanternD", "Telegraphs last 30% longer, a perfect dodge sets up a max roll, and crits refund your dodge."),
					"Rootmother", Fo::Spirit, E::Foresight, 30.f, { AR::Make(E::PerfectRead), AR::Make(E::GamblersEdge) }));
				L.Add(Trophy("EchoBark", LOCTEXT("EchoBark", "Echo Bark"),
					LOCTEXT("EchoBarkD", "Echoes hit for 80%, skills cost 30% less stamina, and skill shrines offer one more choice."),
					"Rootmother", Fo::Spirit, E::EchoChamber, 0.f, { AR::Make(E::Wellspring, 30.f), AR::Make(E::QuickStudy) }));
			}

			// ---- Stat augments (stackable, no requirements) ----
			L.Add(StatAug("MightOfTheKiln", LOCTEXT("MightKiln", "Might of the Kiln"), EBabelStat::Strength, 2));
			L.Add(StatAug("LightFeet", LOCTEXT("LightFeet", "Light Feet"), EBabelStat::Dexterity, 2));
			L.Add(StatAug("ScribesInsight", LOCTEXT("ScribesInsight", "Scribe's Insight"), EBabelStat::Intelligence, 2));
			L.Add(StatAug("GamblersBlessing", LOCTEXT("GamblersBlessing", "Gambler's Blessing"), EBabelStat::Luck, 2));
			return L;
		}();
		return List;
	}

	const FBabelChampionDef* FindChampion(FName Id)
	{
		return Champions().FindByPredicate([Id](const FBabelChampionDef& C) { return C.Id == Id; });
	}

	const FBabelItemDef* FindItem(FName Id)
	{
		return Items().FindByPredicate([Id](const FBabelItemDef& I) { return I.Id == Id; });
	}

	const FBabelAugmentDef* FindAugment(FName Id)
	{
		return Augments().FindByPredicate([Id](const FBabelAugmentDef& A) { return A.Id == Id; });
	}

	TArray<FName> TrophiesFor(FName GuardianId)
	{
		TArray<FName> Out;
		for (const FBabelAugmentDef& A : Augments())
		{
			if (A.TrophyFrom == GuardianId && !GuardianId.IsNone())
			{
				Out.Add(A.Id);
			}
		}
		return Out;
	}

	FString SetBonusText(EBabelSetId Set, int32 Pieces)
	{
		switch (Set)
		{
		case EBabelSetId::SeraphsVigil:
			return Pieces >= 4 ? TEXT("4: once per duel, a killing blow leaves you at 1 HP") : TEXT("2: +15 Armor, heal 1d4 x5 after a duel");
		case EBabelSetId::InfernalContract:
			return Pieces >= 4 ? TEXT("4: heavy attacks cost no stamina while under 30% HP") : TEXT("2: +1d6 mystical (fire) on heavy attacks");
		case EBabelSetId::AncestorsBreath:
			return Pieces >= 4 ? TEXT("4: every 4th hit adds an ancestor echo for 1d10 mystical") : TEXT("2: +1 LUCK");
		case EBabelSetId::ZigguratBronze:
			return Pieces >= 4 ? TEXT("4: untrained armor penalties removed") : TEXT("2: +1 STR");
		default:
			return BabelSets::BonusText(Set, Pieces);
		}
	}
}

#undef LOCTEXT_NAMESPACE
