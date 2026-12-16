#include "Data/BabelSkillCatalog.h"
#include "Data/BabelMasteries.h"

#define LOCTEXT_NAMESPACE "BabelSkills"

namespace
{
	FBabelAttack MakeHit(const FText& Name, int32 Base, int32 Dice, int32 Sides, EBabelDamageType Type, EBabelStat Stat, float Poise, float Knockback)
	{
		FBabelAttack Hit;
		Hit.DisplayName = Name;
		Hit.BaseDamage = Base;
		Hit.DiceCount = Dice;
		Hit.DiceSides = FMath::Clamp(Sides, 2, 20);
		Hit.DamageType = Type;
		Hit.ScalingStat = Stat;
		Hit.PoiseDamage = Poise;
		Hit.Knockback = Knockback;
		Hit.bIsHeavy = true;      // skills hit like heavies: Heavy Hand and friends apply
		Hit.bUnparryable = true;  // you dodge skills, you don't parry them
		// Hit.StaminaCost stays at its default: it's what a blocker loses to the hit (times GuardDamage).
		return Hit;
	}

	FBabelShapeParams Circle(float Radius)
	{
		FBabelShapeParams P;
		P.Shape = EBabelTelegraphShape::Circle;
		P.Radius = Radius;
		return P;
	}

	FBabelShapeParams Lane(float Length, float Width)
	{
		FBabelShapeParams P;
		P.Shape = EBabelTelegraphShape::Line;
		P.Length = Length;
		P.Width = Width;
		return P;
	}

	FBabelShapeParams Ring(float Inner, float Outer)
	{
		FBabelShapeParams P;
		P.Shape = EBabelTelegraphShape::Ring;
		P.InnerRadius = Inner;
		P.Radius = Outer;
		return P;
	}

	FBabelSkillRune MakeRune(FName Id, const FText& Name, const FText& Description)
	{
		FBabelSkillRune R;
		R.Id = Id;
		R.Name = Name;
		R.Description = Description;
		return R;
	}

	/** Starts a skill; the caller fills in the move's numbers and the runes. */
	FBabelSkillDef& Begin(TArray<FBabelSkillDef>& L, FName Id, EBabelSkillSchool School, const FText& Name, const FText& Description,
		EBabelArtKind Kind, const FBabelStatRequirement& Requirement)
	{
		FBabelSkillDef& D = L.AddDefaulted_GetRef();
		D.Id = Id;
		D.School = School;
		D.Requirement = Requirement;
		D.Move.Name = Name;
		D.Move.Description = Description;
		D.Move.Kind = Kind;
		return D;
	}

	void Timing(FBabelSkillDef& D, float Windup, float Recovery, float Cooldown, float Stamina)
	{
		D.Move.Windup = Windup;
		D.Move.Recovery = Recovery;
		D.Move.Cooldown = Cooldown;
		D.Move.StaminaCost = Stamina;
	}

	TArray<FBabelSkillDef> BuildSkills()
	{
		using S = EBabelSkillSchool;
		using K = EBabelArtKind;
		using DT = EBabelDamageType;
		// Scaling stats. (Not STR/INT: Windows headers typedef INT.)
		const EBabelStat StatStr = EBabelStat::Strength;
		const EBabelStat StatDex = EBabelStat::Dexterity;
		const EBabelStat StatInt = EBabelStat::Intelligence;
		const EBabelStat StatLck = EBabelStat::Luck;

		TArray<FBabelSkillDef> L;

		// ================================================================ MIGHT (STR)
		{
			FBabelSkillDef& D = Begin(L, "GroundSlam", S::Might, LOCTEXT("GroundSlam", "Ground Slam"),
				LOCTEXT("GroundSlamD", "Bring your weapon down into the floor. Crushing damage and a big poise hit all around you."),
				K::Burst, FBabelStatRequirement::Make(12));
			D.Move.Shape = Circle(260.f);
			D.Move.Hit = MakeHit(D.GetName(), 7, 1, 6, DT::Crushing, StatStr, 40.f, 350.f);
			Timing(D, 0.45f, 0.55f, 7.f, 25.f);
			FBabelSkillRune A = MakeRune("Aftershock", LOCTEXT("Aftershock", "Aftershock"), LOCTEXT("AftershockD", "The floor hits again a moment later for half."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("MoltenGround", LOCTEXT("MoltenGround", "Molten Ground"), LOCTEXT("MoltenGroundD", "Cracks the kiln floor: the area burns for 2.5s."));
			B.LingerSeconds = 2.5f;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "WarCry", S::Might, LOCTEXT("WarCry", "War Cry"),
				LOCTEXT("WarCryD", "Roar. For 6s every hit you land deals +2 and you gain +20 to every defense."),
				K::Warcry, FBabelStatRequirement::Make(13));
			D.Move.Hit = MakeHit(D.GetName(), 0, 0, 4, DT::Physical, StatStr, 0.f, 0.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 6.f;
			D.Move.Buff.FlatDamage = 2;
			D.Move.Buff.DefenseBonus = 20.f;
			D.CooldownPerRank = 1.f;
			Timing(D, 0.3f, 0.3f, 14.f, 15.f);
			FBabelSkillRune A = MakeRune("BattleTrance", LOCTEXT("BattleTrance", "Battle Trance"), LOCTEXT("BattleTranceD", "You can't be staggered while it lasts."));
			A.bBuffHyperArmor = true;
			FBabelSkillRune B = MakeRune("Rallying", LOCTEXT("Rallying", "Rallying Cry"), LOCTEXT("RallyingD", "Heals 15 and lasts 2s longer."));
			B.HealOnCast = 15.f;
			B.BuffDurationBonus = 2.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "LeapStrike", S::Might, LOCTEXT("LeapStrike", "Leap Strike"),
				LOCTEXT("LeapStrikeD", "Leap onto your target and slam down. Untouchable in the air; the circle on the floor shows where you land."),
				K::Leap, FBabelStatRequirement::Make(14));
			D.Move.Shape = Circle(230.f);
			D.Move.TravelDistance = 650.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.AirTime = 0.5f;
			D.Move.Hit = MakeHit(D.GetName(), 8, 1, 8, DT::Crushing, StatStr, 45.f, 300.f);
			Timing(D, 0.25f, 0.5f, 9.f, 28.f);
			FBabelSkillRune A = MakeRune("Meteor", LOCTEXT("Meteor", "Meteor"), LOCTEXT("MeteorD", "Land like a falling star: a bigger impact that burns."));
			A.AreaScale = 1.4f;
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 2);
			FBabelSkillRune B = MakeRune("SpringHeel", LOCTEXT("SpringHeel", "Spring Heel"), LOCTEXT("SpringHeelD", "Leap 200 further, 3s shorter cooldown."));
			B.TravelBonus = 200.f;
			B.CooldownDelta = -3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "ChainHook", S::Might, LOCTEXT("ChainHook", "Chain Hook"),
				LOCTEXT("ChainHookD", "Throw a hooked chain down a lane and drag everything it catches to your feet."),
				K::Wave, FBabelStatRequirement::Make(12, 12));
			D.Move.Shape = Lane(650.f, 110.f);
			D.Move.Hit = MakeHit(D.GetName(), 5, 1, 6, DT::Physical, StatStr, 20.f, -650.f);
			Timing(D, 0.35f, 0.4f, 8.f, 20.f);
			FBabelSkillRune A = MakeRune("IronGrip", LOCTEXT("IronGrip", "Iron Grip"), LOCTEXT("IronGripD", "The hook tears armor: 2 sunder."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
			FBabelSkillRune B = MakeRune("GuttingHook", LOCTEXT("GuttingHook", "Gutting Hook"), LOCTEXT("GuttingHookD", "+2 damage and 2 bleed."));
			B.BonusDamage = 2;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			D.Runes = { A, B };
		}

		// ================================================================ ARCANE (INT)
		{
			FBabelSkillDef& D = Begin(L, "EmberLance", S::Arcane, LOCTEXT("EmberLance", "Ember Lance"),
				LOCTEXT("EmberLanceD", "Hurl a lance of kiln fire. Mystical damage that burns."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 12));
			D.Force = EBabelForce::Demonic;
			D.Move.Count = 1;
			D.Move.ProjectileSpeed = 1800.f;
			D.Move.Hit = MakeHit(D.GetName(), 9, 1, 8, DT::Mystical, StatInt, 20.f, 250.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
			Timing(D, 0.35f, 0.35f, 5.f, 18.f);
			FBabelSkillRune A = MakeRune("SplitLance", LOCTEXT("SplitLance", "Split Lance"), LOCTEXT("SplitLanceD", "Three lances in a fan, each 3 weaker."));
			A.CountBonus = 2;
			A.SpreadBonus = 30.f;
			A.BonusDamage = -3;
			FBabelSkillRune B = MakeRune("SeekingFlame", LOCTEXT("SeekingFlame", "Seeking Flame"), LOCTEXT("SeekingFlameD", "The lance hunts its target. 1s shorter cooldown."));
			B.HomingRate = 4.f;
			B.CooldownDelta = -1.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "FrostNova", S::Arcane, LOCTEXT("FrostNova", "Frost Nova"),
				LOCTEXT("FrostNovaD", "A burst of cold around you. Chilled enemies move slowly and wind up longer."),
				K::Burst, FBabelStatRequirement::Make(0, 0, 13));
			D.Force = EBabelForce::Spirit;
			D.Move.Shape = Circle(300.f);
			D.Move.Hit = MakeHit(D.GetName(), 5, 1, 6, DT::Mystical, StatInt, 25.f, 200.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
			Timing(D, 0.3f, 0.45f, 10.f, 25.f);
			FBabelSkillRune A = MakeRune("DeepFreeze", LOCTEXT("DeepFreeze", "Deep Freeze"), LOCTEXT("DeepFreezeD", "25% bigger, 2s shorter cooldown."));
			A.AreaScale = 1.25f;
			A.CooldownDelta = -2.f;
			FBabelSkillRune B = MakeRune("Shatterpoint", LOCTEXT("Shatterpoint", "Shatterpoint"), LOCTEXT("ShatterpointD", "+4 damage and a heavy poise break."));
			B.BonusDamage = 4;
			B.PoiseDamageBonus = 30.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "GlyphOfBabel", S::Arcane, LOCTEXT("GlyphOfBabel", "Glyph of Babel"),
				LOCTEXT("GlyphOfBabelD", "Write a word of the first tongue on the floor under your target. It burns for 3s."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 14));
			D.Force = EBabelForce::Angelic;
			D.Move.Shape = Circle(220.f);
			D.Move.TravelDistance = 700.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.LingerSeconds = 3.f;
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 4, DT::Mystical, StatInt, 5.f, 0.f);
			Timing(D, 0.4f, 0.4f, 11.f, 22.f);
			FBabelSkillRune A = MakeRune("UnstableGlyph", LOCTEXT("UnstableGlyph", "Unstable Glyph"), LOCTEXT("UnstableGlyphD", "The word is spoken twice: a second glyph follows."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("WardingGlyph", LOCTEXT("WardingGlyph", "Warding Glyph"), LOCTEXT("WardingGlyphD", "Heal 3 for each enemy the glyph catches."));
			B.HealPerHit = 3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Blink", S::Arcane, LOCTEXT("Blink", "Blink"),
				LOCTEXT("BlinkD", "Step through the Tower's folds: reappear behind your target (or ahead), with a small burst."),
				K::Blink, FBabelStatRequirement::Make(0, 11, 12));
			D.Move.Shape = Circle(160.f);
			D.Move.TravelDistance = 450.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 4, DT::Mystical, StatInt, 15.f, 300.f);
			Timing(D, 0.1f, 0.2f, 6.f, 15.f);
			FBabelSkillRune A = MakeRune("Displacement", LOCTEXT("Displacement", "Displacement"), LOCTEXT("DisplacementD", "A much bigger burst on arrival that chills."));
			A.AreaScale = 1.6f;
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
			FBabelSkillRune B = MakeRune("PhaseStep", LOCTEXT("PhaseStep", "Phase Step"), LOCTEXT("PhaseStepD", "2s shorter cooldown; 15 stamina back per enemy caught."));
			B.CooldownDelta = -2.f;
			B.StaminaPerHit = 15.f;
			D.Runes = { A, B };
		}

		// ================================================================ SHADOW (DEX)
		{
			FBabelSkillDef& D = Begin(L, "FanOfKnives", S::Shadow, LOCTEXT("FanOfKnives", "Fan of Knives"),
				LOCTEXT("FanOfKnivesD", "Spin and loose a ring of knives. Everything around you bleeds."),
				K::Burst, FBabelStatRequirement::Make(0, 12));
			D.Move.Shape = Circle(240.f);
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Physical, StatDex, 10.f, 100.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f);
			Timing(D, 0.2f, 0.3f, 6.f, 18.f);
			FBabelSkillRune A = MakeRune("RazorStorm", LOCTEXT("RazorStorm", "Razor Storm"), LOCTEXT("RazorStormD", "A second fan follows the first."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("Serrated", LOCTEXT("Serrated", "Serrated"), LOCTEXT("SerratedD", "2 bleed per hit instead of 1."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "SmokeBomb", S::Shadow, LOCTEXT("SmokeBomb", "Smoke Bomb"),
				LOCTEXT("SmokeBombD", "Choking smoke chills everything near you; for 4s you move 25% faster and crit on 17+."),
				K::Warcry, FBabelStatRequirement::Make(0, 13));
			D.Move.Shape = Circle(260.f);
			D.Move.Hit = MakeHit(D.GetName(), 1, 1, 4, DT::Physical, StatDex, 5.f, 250.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 4.f;
			D.Move.Buff.CritThresholdDrop = 3;
			D.Move.Buff.MoveSpeedScale = 1.25f;
			Timing(D, 0.1f, 0.2f, 12.f, 15.f);
			FBabelSkillRune A = MakeRune("Vanish", LOCTEXT("Vanish", "Vanish"), LOCTEXT("VanishD", "+40 to every defense while the smoke lasts."));
			A.BuffDefense = 40.f;
			FBabelSkillRune B = MakeRune("ChokingSmoke", LOCTEXT("ChokingSmoke", "Choking Smoke"), LOCTEXT("ChokingSmokeD", "The cloud hangs for 3s, chilling anyone inside."));
			B.LingerSeconds = 3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Caltrops", S::Shadow, LOCTEXT("Caltrops", "Caltrops"),
				LOCTEXT("CaltropsD", "Scatter iron spikes around you. Anyone who walks through for 4s bleeds."),
				K::Zone, FBabelStatRequirement::Make(0, 12, 0, 11));
			D.Force = EBabelForce::Spirit;
			D.Move.Shape = Circle(200.f);
			D.Move.LingerSeconds = 4.f;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 4, DT::Physical, StatDex, 0.f, 0.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.5f);
			Timing(D, 0.15f, 0.25f, 10.f, 15.f);
			FBabelSkillRune A = MakeRune("Barbed", LOCTEXT("Barbed", "Barbed"), LOCTEXT("BarbedD", "+1 damage; every hit bleeds."));
			A.BonusDamage = 1;
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f);
			FBabelSkillRune B = MakeRune("WideScatter", LOCTEXT("WideScatter", "Wide Scatter"), LOCTEXT("WideScatterD", "50% wider and lasts 2s longer."));
			B.AreaScale = 1.5f;
			B.LingerSeconds = 2.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "PiercingLunge", S::Shadow, LOCTEXT("PiercingLunge", "Piercing Lunge"),
				LOCTEXT("PiercingLungeD", "Coil, then lunge through a lane with a killing thrust. Hyper armor while you coil."),
				K::Thrust, FBabelStatRequirement::Make(0, 15));
			D.Move.Shape = Lane(420.f, 120.f);
			D.Move.TravelDistance = 300.f;
			D.Move.bHyperArmor = true;
			D.Move.Hit = MakeHit(D.GetName(), 6, 2, 6, DT::Physical, StatDex, 35.f, 300.f);
			D.DamagePerRank = 2;
			Timing(D, 0.35f, 0.45f, 9.f, 22.f);
			FBabelSkillRune A = MakeRune("Hamstring", LOCTEXT("Hamstring", "Hamstring"), LOCTEXT("HamstringD", "Chills whatever it pierces."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
			FBabelSkillRune B = MakeRune("Heartseeker", LOCTEXT("Heartseeker", "Heartseeker"), LOCTEXT("HeartseekerD", "+4 damage and a bigger poise break."));
			B.BonusDamage = 4;
			B.PoiseDamageBonus = 20.f;
			D.Runes = { A, B };
		}

		// ================================================================ FORTUNE (LUCK)
		{
			FBabelSkillDef& D = Begin(L, "LoadedToss", S::Fortune, LOCTEXT("LoadedToss", "Loaded Toss"),
				LOCTEXT("LoadedTossD", "Throw three bone dice. Each rolls a d12: wild, but the sixes hurt."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 0, 12));
			D.Move.Count = 3;
			D.Move.Spread = 24.f;
			D.Move.ProjectileSpeed = 1500.f;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 12, DT::Physical, StatLck, 10.f, 150.f);
			Timing(D, 0.3f, 0.35f, 6.f, 18.f);
			FBabelSkillRune A = MakeRune("DoubleSixes", LOCTEXT("DoubleSixes", "Double Sixes"), LOCTEXT("DoubleSixesD", "Five dice instead of three."));
			A.CountBonus = 2;
			A.SpreadBonus = 16.f;
			FBabelSkillRune B = MakeRune("WeightedBones", LOCTEXT("WeightedBones", "Weighted Bones"), LOCTEXT("WeightedBonesD", "Steadier: +3 and a d8 instead of a d12."));
			B.BonusDamage = 3;
			B.DiceSides = 8;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "WheelOfFortune", S::Fortune, LOCTEXT("WheelOfFortune", "Wheel of Fortune"),
				LOCTEXT("WheelOfFortuneD", "Spin the wheel: for 6s you crit on 16+."),
				K::Warcry, FBabelStatRequirement::Make(0, 0, 0, 13));
			D.Force = EBabelForce::Angelic;
			D.Move.Hit = MakeHit(D.GetName(), 0, 0, 4, DT::Physical, StatLck, 0.f, 0.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 6.f;
			D.Move.Buff.CritThresholdDrop = 4;
			D.CooldownPerRank = 1.f;
			Timing(D, 0.25f, 0.25f, 15.f, 10.f);
			FBabelSkillRune A = MakeRune("Jackpot", LOCTEXT("Jackpot", "Jackpot"), LOCTEXT("JackpotD", "Also +2 to every hit while it spins."));
			A.BuffFlatDamage = 2;
			FBabelSkillRune B = MakeRune("LuckyStreak", LOCTEXT("LuckyStreak", "Lucky Streak"), LOCTEXT("LuckyStreakD", "Lasts 3s longer and heals 10."));
			B.BuffDurationBonus = 3.f;
			B.HealOnCast = 10.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "WildCard", S::Fortune, LOCTEXT("WildCard", "Wild Card"),
				LOCTEXT("WildCardD", "A ring of cards bursts out around you, rolling a d20. Stand close: the middle is safe."),
				K::Nova, FBabelStatRequirement::Make(0, 0, 0, 14));
			D.Force = EBabelForce::Demonic;
			D.Move.Shape = Ring(120.f, 380.f);
			D.Move.Hit = MakeHit(D.GetName(), 0, 1, 20, DT::Mystical, StatLck, 25.f, 300.f);
			Timing(D, 0.4f, 0.5f, 9.f, 22.f);
			FBabelSkillRune A = MakeRune("StackedDeck", LOCTEXT("StackedDeck", "Stacked Deck"), LOCTEXT("StackedDeckD", "+4 and a d12: less wild, more reliable."));
			A.BonusDamage = 4;
			A.DiceSides = 12;
			FBabelSkillRune B = MakeRune("HouseAlwaysWins", LOCTEXT("HouseAlwaysWins", "The House Always Wins"), LOCTEXT("HouseAlwaysWinsD", "Each enemy caught: 1.5s off the cooldown and 8 stamina."));
			B.CooldownRefundPerHit = 1.5f;
			B.StaminaPerHit = 8.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "GamblersGambit", S::Fortune, LOCTEXT("GamblersGambit", "Gambler's Gambit"),
				LOCTEXT("GamblersGambitD", "Bet on yourself: appear behind your target and cut, rolling 2d8."),
				K::Blink, FBabelStatRequirement::Make(0, 12, 0, 13));
			D.Move.Shape = Circle(170.f);
			D.Move.TravelDistance = 500.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.Hit = MakeHit(D.GetName(), 3, 2, 8, DT::Physical, StatLck, 25.f, 200.f);
			Timing(D, 0.15f, 0.3f, 8.f, 20.f);
			FBabelSkillRune A = MakeRune("DoubleOrNothing", LOCTEXT("DoubleOrNothing", "Double or Nothing"), LOCTEXT("DoubleOrNothingD", "A second cut follows for half."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("Pickpocket", LOCTEXT("Pickpocket", "Pickpocket"), LOCTEXT("PickpocketD", "20 stamina back for each enemy caught."));
			B.StaminaPerHit = 20.f;
			D.Runes = { A, B };
		}

		// ================================================================ Second wave of skills (16 more, 4 per school)

		// ---- Might ----
		{
			FBabelSkillDef& D = Begin(L, "Whirlwind", S::Might, LOCTEXT("Whirlwind", "Whirlwind"),
				LOCTEXT("WhirlwindD", "Spin with your weapon out, twice. Every revolution clips everything around you."),
				K::Burst, FBabelStatRequirement::Make(14, 11));
			D.Move.Shape = Circle(230.f);
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Physical, StatStr, 15.f, 120.f);
			D.Move.bEcho = true;
			D.Move.EchoDelay = 0.35f;
			D.Move.EchoDamageScale = 0.8f;
			Timing(D, 0.2f, 0.45f, 8.f, 26.f);
			FBabelSkillRune A = MakeRune("BladeCyclone", LOCTEXT("BladeCyclone", "Blade Cyclone"), LOCTEXT("BladeCycloneD", "30% wider and every hit bleeds."));
			A.AreaScale = 1.3f;
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f);
			FBabelSkillRune B = MakeRune("Unstoppable", LOCTEXT("Unstoppable", "Unstoppable"), LOCTEXT("UnstoppableD", "Hyper armor through the spin; 6 stamina back per enemy hit."));
			B.bHyperArmor = true;
			B.StaminaPerHit = 6.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Earthsplitter", S::Might, LOCTEXT("Earthsplitter", "Earthsplitter"),
				LOCTEXT("EarthsplitterD", "Drive your weapon into the floor and a fissure tears out ahead, sundering armor."),
				K::Wave, FBabelStatRequirement::Make(15));
			D.Move.Shape = Lane(800.f, 140.f);
			D.Move.Hit = MakeHit(D.GetName(), 8, 1, 8, DT::Crushing, StatStr, 40.f, 250.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
			D.DamagePerRank = 2;
			Timing(D, 0.55f, 0.6f, 10.f, 30.f);
			FBabelSkillRune A = MakeRune("Faultline", LOCTEXT("Faultline", "Faultline"), LOCTEXT("FaultlineD", "The fissure stays open for 2.5s and keeps crushing."));
			A.LingerSeconds = 2.5f;
			FBabelSkillRune B = MakeRune("TitansReach", LOCTEXT("TitansReach", "Titan's Reach"), LOCTEXT("TitansReachD", "300 further and +3 damage, 2s longer cooldown."));
			B.TravelBonus = 300.f;
			B.BonusDamage = 3;
			B.CooldownDelta = 2.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "ShieldCharge", S::Might, LOCTEXT("ShieldCharge", "Bull Rush"),
				LOCTEXT("ShieldChargeD", "Lower your shoulder and charge down a lane, bowling everyone over. Can't be staggered while you run."),
				K::Dash, FBabelStatRequirement::Make(13));
			D.Move.Shape = Lane(500.f, 150.f);
			D.Move.TravelDistance = 500.f;
			D.Move.bHyperArmor = true;
			D.Move.Hit = MakeHit(D.GetName(), 5, 1, 6, DT::Crushing, StatStr, 50.f, 450.f);
			Timing(D, 0.25f, 0.4f, 8.f, 24.f);
			FBabelSkillRune A = MakeRune("Trample", LOCTEXT("Trample", "Trample"), LOCTEXT("TrampleD", "+60 poise damage: almost anything you hit staggers."));
			A.PoiseDamageBonus = 60.f;
			FBabelSkillRune B = MakeRune("Gore", LOCTEXT("Gore", "Gore"), LOCTEXT("GoreD", "Horns out: +2 damage and 2 bleed."));
			B.BonusDamage = 2;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "IronSkin", S::Might, LOCTEXT("IronSkin", "Iron Skin"),
				LOCTEXT("IronSkinD", "Brace like a kiln wall. For 5s +45 to every defense and you can't be staggered, but you move 15% slower."),
				K::Warcry, FBabelStatRequirement::Make(14));
			D.Move.Hit = MakeHit(D.GetName(), 0, 0, 4, DT::Physical, StatStr, 0.f, 0.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.DefenseBonus = 45.f;
			D.Move.Buff.bHyperArmor = true;
			D.Move.Buff.MoveSpeedScale = 0.85f;
			D.CooldownPerRank = 1.f;
			Timing(D, 0.2f, 0.2f, 16.f, 10.f);
			FBabelSkillRune A = MakeRune("Bastion", LOCTEXT("Bastion", "Bastion"), LOCTEXT("BastionD", "Heals 20 when you raise it."));
			A.HealOnCast = 20.f;
			FBabelSkillRune B = MakeRune("Thornmail", LOCTEXT("Thornmail", "Thornmail"), LOCTEXT("ThornmailD", "No slow, and +2 to every hit while it lasts."));
			B.BuffMoveSpeed = 0.15f;
			B.BuffFlatDamage = 2;
			D.Runes = { A, B };
		}

		// ---- Arcane ----
		{
			FBabelSkillDef& D = Begin(L, "ArcBolts", S::Arcane, LOCTEXT("ArcBolts", "Arc Bolts"),
				LOCTEXT("ArcBoltsD", "Three crackling bolts that curve toward the nearest enemy."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 13));
			D.Move.Count = 3;
			D.Move.Spread = 30.f;
			D.Move.ProjectileSpeed = 1400.f;
			D.Move.HomingRate = 4.f;
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 6, DT::Mystical, StatInt, 10.f, 80.f);
			Timing(D, 0.25f, 0.3f, 6.f, 18.f);
			FBabelSkillRune A = MakeRune("Storm", LOCTEXT("Storm", "Storm"), LOCTEXT("StormD", "Five bolts instead of three."));
			A.CountBonus = 2;
			A.SpreadBonus = 15.f;
			FBabelSkillRune B = MakeRune("Static", LOCTEXT("Static", "Static"), LOCTEXT("StaticD", "Each bolt that lands takes 0.6s off the cooldown."));
			B.CooldownRefundPerHit = 0.6f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "MeteorCall", S::Arcane, LOCTEXT("MeteorCall", "Call the Kiln Star"),
				LOCTEXT("MeteorCallD", "Pull a burning star down on your target. A long, loud warning, then a crater that burns."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 16));
			D.Force = EBabelForce::Angelic;
			D.Move.Shape = Circle(280.f);
			D.Move.TravelDistance = 900.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.LingerSeconds = 2.f;
			D.Move.Hit = MakeHit(D.GetName(), 12, 2, 8, DT::Mystical, StatInt, 60.f, 400.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 2);
			D.DamagePerRank = 3;
			Timing(D, 0.9f, 0.5f, 14.f, 35.f);
			FBabelSkillRune A = MakeRune("Starfall", LOCTEXT("Starfall", "Starfall"), LOCTEXT("StarfallD", "A second, smaller star follows."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("ColdStar", LOCTEXT("ColdStar", "Cold Star"), LOCTEXT("ColdStarD", "A star of ice: chills instead of burning, 3s shorter cooldown."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 2);
			B.CooldownDelta = -3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "FrostOrb", S::Arcane, LOCTEXT("FrostOrb", "Frost Orb"),
				LOCTEXT("FrostOrbD", "A slow orb of winter drifts out, chilling whatever it touches."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 14, 0));
			D.Move.Count = 1;
			D.Move.ProjectileSpeed = 650.f;
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 8, DT::Mystical, StatInt, 20.f, 150.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 2);
			Timing(D, 0.35f, 0.35f, 8.f, 22.f);
			FBabelSkillRune A = MakeRune("Shatter", LOCTEXT("Shatter", "Shatter"), LOCTEXT("ShatterD", "+4 damage and a bigger poise hit."));
			A.BonusDamage = 4;
			A.PoiseDamageBonus = 25.f;
			FBabelSkillRune B = MakeRune("Seeking", LOCTEXT("Seeking", "Seeking Frost"), LOCTEXT("SeekingD", "The orb hunts the nearest enemy."));
			B.HomingRate = 3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "LapisWard", S::Arcane, LOCTEXT("LapisWard", "Lapis Ward"),
				LOCTEXT("LapisWardD", "Blue glyphs circle you. For 6s +30 to every defense and 20 stamina back right away."),
				K::Warcry, FBabelStatRequirement::Make(0, 0, 13));
			D.Force = EBabelForce::Spirit;
			D.Move.Shape = Circle(220.f); // only hits with the Mirror Ward rune
			D.Move.Hit = MakeHit(D.GetName(), 0, 0, 4, DT::Mystical, StatInt, 0.f, 0.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 6.f;
			D.Move.Buff.DefenseBonus = 30.f;
			D.Move.Buff.StaminaOnCast = 20.f;
			D.CooldownPerRank = 1.f;
			Timing(D, 0.25f, 0.25f, 15.f, 0.f);
			FBabelSkillRune A = MakeRune("Mirror", LOCTEXT("Mirror", "Mirror Ward"), LOCTEXT("MirrorD", "The glyphs burst outward when cast, pushing enemies away."));
			A.BonusDamage = 3;
			A.KnockbackOverride = 450.f;
			FBabelSkillRune B = MakeRune("Scholar", LOCTEXT("Scholar", "Scholar's Focus"), LOCTEXT("ScholarD", "Also crit on 18+ while it lasts, 2s longer."));
			B.BuffCritDrop = 2;
			B.BuffDurationBonus = 2.f;
			D.Runes = { A, B };
		}

		// ---- Shadow ----
		{
			FBabelSkillDef& D = Begin(L, "ShadowStep", S::Shadow, LOCTEXT("ShadowStep", "Shadow Step"),
				LOCTEXT("ShadowStepD", "Step through the dark and appear behind your target with a short cut."),
				K::Blink, FBabelStatRequirement::Make(0, 13));
			D.Move.Shape = Circle(150.f);
			D.Move.TravelDistance = 600.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Physical, StatDex, 20.f, 100.f);
			Timing(D, 0.1f, 0.25f, 6.f, 16.f);
			FBabelSkillRune A = MakeRune("Backstab", LOCTEXT("Backstab", "Backstab"), LOCTEXT("BackstabD", "+4 damage and 2 bleed."));
			A.BonusDamage = 4;
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			FBabelSkillRune B = MakeRune("Phantom", LOCTEXT("Phantom", "Phantom"), LOCTEXT("PhantomD", "2s shorter cooldown and 10 stamina back per hit."));
			B.CooldownDelta = -2.f;
			B.StaminaPerHit = 10.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Eviscerate", S::Shadow, LOCTEXT("Eviscerate", "Eviscerate"),
				LOCTEXT("EviscerateD", "A short, vicious double thrust. Huge on a staggered target."),
				K::Thrust, FBabelStatRequirement::Make(0, 15, 0, 11));
			D.Move.Shape = Lane(260.f, 100.f);
			D.Move.TravelDistance = 150.f;
			D.Move.Hit = MakeHit(D.GetName(), 7, 2, 6, DT::Physical, StatDex, 30.f, 150.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f);
			D.Move.bEcho = true;
			D.Move.EchoDelay = 0.25f;
			D.DamagePerRank = 2;
			Timing(D, 0.3f, 0.4f, 9.f, 24.f);
			FBabelSkillRune A = MakeRune("Exsanguinate", LOCTEXT("Exsanguinate", "Exsanguinate"), LOCTEXT("ExsanguinateD", "3 bleed per hit."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 3);
			FBabelSkillRune B = MakeRune("Bloodletter", LOCTEXT("Bloodletter", "Bloodletter"), LOCTEXT("BloodletterD", "Heal 4 per hit."));
			B.HealPerHit = 4.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Shurikens", S::Shadow, LOCTEXT("Shurikens", "Star Volley"),
				LOCTEXT("ShurikensD", "Flick five throwing stars in a fan. Fast, light, and they stack bleed."),
				K::Volley, FBabelStatRequirement::Make(0, 12));
			D.Move.Count = 5;
			D.Move.Spread = 40.f;
			D.Move.ProjectileSpeed = 2000.f;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 4, DT::Physical, StatDex, 5.f, 40.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.5f);
			Timing(D, 0.15f, 0.25f, 5.f, 14.f);
			FBabelSkillRune A = MakeRune("Tight", LOCTEXT("Tight", "Tight Grouping"), LOCTEXT("TightD", "Half the spread: all five into one target."));
			A.SpreadBonus = -20.f;
			FBabelSkillRune B = MakeRune("Ricochet", LOCTEXT("Ricochet", "Homing Stars"), LOCTEXT("RicochetD", "Stars curve toward enemies, +2 stars."));
			B.HomingRate = 3.f;
			B.CountBonus = 2;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "DeathMark", S::Shadow, LOCTEXT("DeathMark", "Death Mark"),
				LOCTEXT("DeathMarkD", "Read the kill. For 5s you crit on 17+ and every hit deals +2."),
				K::Warcry, FBabelStatRequirement::Make(0, 14, 0, 12));
			D.Force = EBabelForce::Demonic;
			D.Move.Hit = MakeHit(D.GetName(), 0, 0, 4, DT::Physical, StatDex, 0.f, 0.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.CritThresholdDrop = 3;
			D.Move.Buff.FlatDamage = 2;
			D.CooldownPerRank = 1.f;
			Timing(D, 0.15f, 0.2f, 16.f, 12.f);
			FBabelSkillRune A = MakeRune("Executioner", LOCTEXT("Executioner", "Executioner"), LOCTEXT("ExecutionerD", "+2 more to every hit."));
			A.BuffFlatDamage = 2;
			FBabelSkillRune B = MakeRune("Swift", LOCTEXT("Swift", "Swift Hunter"), LOCTEXT("SwiftD", "Move 20% faster and it lasts 2s longer."));
			B.BuffMoveSpeed = 0.2f;
			B.BuffDurationBonus = 2.f;
			D.Runes = { A, B };
		}

		// ---- Fortune ----
		{
			FBabelSkillDef& D = Begin(L, "CoinStorm", S::Fortune, LOCTEXT("CoinStorm", "Rain of Coin"),
				LOCTEXT("CoinStormD", "Throw a fistful of gold in the air over your target. It rains down for 3s, each coin a d6."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 0, 13));
			D.Force = EBabelForce::Angelic;
			D.Move.Shape = Circle(220.f);
			D.Move.TravelDistance = 750.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.LingerSeconds = 3.f;
			D.Move.Hit = MakeHit(D.GetName(), 1, 1, 6, DT::Physical, StatLck, 5.f, 0.f);
			Timing(D, 0.3f, 0.3f, 10.f, 20.f);
			FBabelSkillRune A = MakeRune("Tithe", LOCTEXT("Tithe", "Tithe"), LOCTEXT("TitheD", "Heal 2 for every coin that lands."));
			A.HealPerHit = 2.f;
			FBabelSkillRune B = MakeRune("Gilded", LOCTEXT("Gilded", "Gilded Storm"), LOCTEXT("GildedD", "40% wider and it lasts 2s longer."));
			B.AreaScale = 1.4f;
			B.LingerSeconds = 2.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "SnakeEyes", S::Fortune, LOCTEXT("SnakeEyes", "Snake Eyes"),
				LOCTEXT("SnakeEyesD", "A lunging strike that rolls 2d12. Double ones? Nothing. Double twelves? Everything."),
				K::Thrust, FBabelStatRequirement::Make(0, 11, 0, 14));
			D.Force = EBabelForce::Demonic;
			D.Move.Shape = Lane(380.f, 110.f);
			D.Move.TravelDistance = 250.f;
			D.Move.Hit = MakeHit(D.GetName(), 0, 2, 12, DT::Physical, StatLck, 30.f, 250.f);
			Timing(D, 0.3f, 0.4f, 8.f, 22.f);
			FBabelSkillRune A = MakeRune("Weighted", LOCTEXT("Weighted", "Weighted Bones"), LOCTEXT("WeightedD", "+5, d8s: steadier."));
			A.BonusDamage = 5;
			A.DiceSides = 8;
			FBabelSkillRune B = MakeRune("Venom", LOCTEXT("Venom", "Snake Venom"), LOCTEXT("VenomD", "Fangs sunder armor: 2 sunder."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "LuckyCharm", S::Fortune, LOCTEXT("LuckyCharm", "Lucky Charm"),
				LOCTEXT("LuckyCharmD", "Kiss the charm: heal 12 and 25 stamina, and for 5s crit on 18+."),
				K::Warcry, FBabelStatRequirement::Make(0, 0, 0, 12));
			D.Force = EBabelForce::Spirit;
			D.Move.Hit = MakeHit(D.GetName(), 0, 0, 4, DT::Physical, StatLck, 0.f, 0.f);
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.HealOnCast = 12.f;
			D.Move.Buff.StaminaOnCast = 25.f;
			D.Move.Buff.CritThresholdDrop = 2;
			D.CooldownPerRank = 1.5f;
			Timing(D, 0.2f, 0.2f, 18.f, 0.f);
			FBabelSkillRune A = MakeRune("FourLeaf", LOCTEXT("FourLeaf", "Four-Leaf"), LOCTEXT("FourLeafD", "Heals 15 more."));
			A.HealOnCast = 15.f;
			FBabelSkillRune B = MakeRune("Horseshoe", LOCTEXT("Horseshoe", "Horseshoe"), LOCTEXT("HorseshoeD", "+25 defense while it lasts."));
			B.BuffDefense = 25.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "DiceQuake", S::Fortune, LOCTEXT("DiceQuake", "Loaded Quake"),
				LOCTEXT("DiceQuakeD", "Slam a giant die into the floor: a shockwave races ahead, rolling 3d6 crushing."),
				K::Wave, FBabelStatRequirement::Make(12, 0, 0, 13));
			D.Move.Shape = Lane(700.f, 130.f);
			D.Move.Hit = MakeHit(D.GetName(), 1, 3, 6, DT::Crushing, StatLck, 35.f, 300.f);
			Timing(D, 0.45f, 0.5f, 9.f, 26.f);
			FBabelSkillRune A = MakeRune("Aftershake", LOCTEXT("Aftershake", "Roll Again"), LOCTEXT("AftershakeD", "The die bounces: a second wave for half."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("CrookedDie", LOCTEXT("CrookedDie", "Crooked Die"), LOCTEXT("CrookedDieD", "d8s instead of d6s, 2s longer cooldown."));
			B.DiceSides = 8;
			B.CooldownDelta = 2.f;
			D.Runes = { A, B };
		}
		// ================================================================ MOBA VERBS
		// Charges, recasts, stuns, shields and executes. Each one scales with its own school's stat only.

		// ---- MIGHT (STR) ----
		{
			FBabelSkillDef& D = Begin(L, "KilnBreaker", S::Might, LOCTEXT("KilnBreaker", "Kiln Breaker"),
				LOCTEXT("KilnBreakerD", "Three advancing slams: press again within 3.5s for the next. The third hits half again as hard and stuns for 0.8s (longer with STR)."),
				K::Thrust, FBabelStatRequirement::Make(13));
			D.Move.Shape = Lane(280.f, 160.f);
			D.Move.TravelDistance = 170.f;
			D.Move.Hit = MakeHit(D.GetName(), 5, 1, 6, DT::Crushing, StatStr, 25.f, 220.f);
			D.Move.Recasts = 2;
			D.Move.RecastWindow = 3.5f;
			D.Move.FinalRecastStun = 0.8f;
			D.Move.FinalRecastScale = 1.5f;
			Timing(D, 0.22f, 0.35f, 9.f, 14.f);
			FBabelSkillRune A = MakeRune("Rubble", LOCTEXT("Rubble", "Rubble"), LOCTEXT("RubbleD", "Each slam leaves broken, burning brick for 1.5s."));
			A.LingerSeconds = 1.5f;
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.6f);
			FBabelSkillRune B = MakeRune("Momentous", LOCTEXT("Momentous", "Momentous"), LOCTEXT("MomentousD", "Slams carry 80 further and hit 30% wider."));
			B.TravelBonus = 80.f;
			B.AreaScale = 1.3f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "BulwarkOath", S::Might, LOCTEXT("BulwarkOath", "Bulwark Oath"),
				LOCTEXT("BulwarkOathD", "Swear on the kiln wall: a 30 point shield (+3 per STR modifier) for 4s, and a shove that stuns whatever is close for 0.5s."),
				K::Warcry, FBabelStatRequirement::Make(14));
			D.Move.Shape = Circle(200.f);
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 4, DT::Crushing, StatStr, 30.f, 380.f);
			D.Move.Hit.StunSeconds = 0.5f;
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 4.f;
			D.Move.Buff.Shield = 30.f;
			Timing(D, 0.25f, 0.3f, 15.f, 15.f);
			FBabelSkillRune A = MakeRune("Unbroken", LOCTEXT("Unbroken", "Unbroken"), LOCTEXT("UnbrokenD", "While the oath lasts you can't be staggered."));
			A.bBuffHyperArmor = true;
			FBabelSkillRune B = MakeRune("Retribution", LOCTEXT("Retribution", "Retribution"), LOCTEXT("RetributionD", "Every hit you land while it lasts deals +3."));
			B.BuffFlatDamage = 3;
			D.Runes = { A, B };
		}

		// ---- ARCANE (INT) ----
		{
			FBabelSkillDef& D = Begin(L, "BindingGlyph", S::Arcane, LOCTEXT("BindingGlyph", "Binding Glyph"),
				LOCTEXT("BindingGlyphD", "Write a glyph under your target. 0.7s later it snaps shut: everything inside is stunned for 1.2s (longer with INT)."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 14));
			D.Move.Shape = Circle(190.f);
			D.Move.bPlaceAtTarget = true;
			D.Move.TravelDistance = 750.f;
			D.Move.ArmSeconds = 0.7f;
			D.Move.LingerSeconds = 0.5f;
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Mystical, StatInt, 20.f, 0.f);
			D.Move.Hit.StunSeconds = 1.2f;
			Timing(D, 0.3f, 0.35f, 12.f, 22.f);
			FBabelSkillRune A = MakeRune("WideBinding", LOCTEXT("WideBinding", "Wide Binding"), LOCTEXT("WideBindingD", "The glyph is 40% wider."));
			A.AreaScale = 1.4f;
			FBabelSkillRune B = MakeRune("ColdBinding", LOCTEXT("ColdBinding", "Cold Binding"), LOCTEXT("ColdBindingD", "The bound are chilled, and it comes back 3s sooner."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
			B.CooldownDelta = -3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Starfall", S::Arcane, LOCTEXT("StarfallCharges", "Starfall Charges"),
				LOCTEXT("StarfallChargesD", "Three banked stars. Each cast throws one homing star (2 + 1d8 mystical); each charge comes back in 5s, one at a time."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 13));
			D.Move.Count = 1;
			D.Move.ProjectileSpeed = 1700.f;
			D.Move.HomingRate = 6.f;
			D.Move.Charges = 3;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 8, DT::Mystical, StatInt, 10.f, 120.f);
			Timing(D, 0.15f, 0.2f, 5.f, 10.f);
			FBabelSkillRune A = MakeRune("Constellation", LOCTEXT("Constellation", "Constellation"), LOCTEXT("ConstellationD", "Each cast throws three stars in a fan."));
			A.CountBonus = 2;
			A.SpreadBonus = 24.f;
			FBabelSkillRune B = MakeRune("Falling", LOCTEXT("Falling", "Falling Star"), LOCTEXT("FallingD", "Stars hit for +3 and burn."));
			B.BonusDamage = 3;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.8f);
			D.Runes = { A, B };
		}

		// ---- SHADOW (DEX) ----
		{
			FBabelSkillDef& D = Begin(L, "TwinFang", S::Shadow, LOCTEXT("TwinFang", "Twin Fang"),
				LOCTEXT("TwinFangD", "Dash through a lane, cutting everything in it. Press again within 3s to dash a second time."),
				K::Dash, FBabelStatRequirement::Make(0, 13));
			D.Move.Shape = Lane(420.f, 110.f);
			D.Move.TravelDistance = 420.f;
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Physical, StatDex, 15.f, 100.f);
			D.Move.Recasts = 1;
			D.Move.RecastWindow = 3.f;
			D.Move.FinalRecastScale = 1.25f;
			Timing(D, 0.1f, 0.25f, 8.f, 16.f);
			FBabelSkillRune A = MakeRune("VenomFang", LOCTEXT("VenomFang", "Venom Fang"), LOCTEXT("VenomFangD", "Both dashes bleed."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			FBabelSkillRune B = MakeRune("LongFang", LOCTEXT("LongFang", "Long Fang"), LOCTEXT("LongFangD", "Each dash goes 150 further."));
			B.TravelBonus = 150.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "LastRites", S::Shadow, LOCTEXT("LastRites", "Last Rites"),
				LOCTEXT("LastRitesD", "One exact thrust that adds 25% of the target's missing health (+2% per DEX modifier). Finish what the fight started."),
				K::Thrust, FBabelStatRequirement::Make(0, 15));
			D.Move.Shape = Lane(240.f, 90.f);
			D.Move.TravelDistance = 120.f;
			D.Move.Hit = MakeHit(D.GetName(), 5, 1, 6, DT::Physical, StatDex, 25.f, 150.f);
			D.Move.Hit.MissingHealthPct = 25.f;
			D.Move.bHyperArmor = true;
			Timing(D, 0.45f, 0.4f, 14.f, 24.f);
			FBabelSkillRune A = MakeRune("Reaper", LOCTEXT("Reaper", "Reaper's Due"), LOCTEXT("ReaperD", "Gives back 4s of its cooldown for every enemy it hits."));
			A.CooldownRefundPerHit = 4.f;
			FBabelSkillRune B = MakeRune("Bloodprice", LOCTEXT("Bloodprice", "Bloodprice"), LOCTEXT("BloodpriceD", "Heal 8 for every enemy it hits."));
			B.HealPerHit = 8.f;
			D.Runes = { A, B };
		}

		// ---- FORTUNE (LUCK) ----
		{
			FBabelSkillDef& D = Begin(L, "LoadedChamber", S::Fortune, LOCTEXT("LoadedChamber", "Loaded Chamber"),
				LOCTEXT("LoadedChamberD", "Four banked coin shots, each rolling a d10. Each charge comes back in 4s, one at a time."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 0, 13));
			D.Move.Count = 1;
			D.Move.ProjectileSpeed = 2000.f;
			D.Move.Charges = 4;
			D.Move.Hit = MakeHit(D.GetName(), 1, 1, 10, DT::Physical, StatLck, 10.f, 100.f);
			Timing(D, 0.1f, 0.15f, 4.f, 8.f);
			FBabelSkillRune A = MakeRune("SpreadShot", LOCTEXT("SpreadShot", "Spread Shot"), LOCTEXT("SpreadShotD", "Each shot is a fan of three coins."));
			A.CountBonus = 2;
			A.SpreadBonus = 20.f;
			FBabelSkillRune B = MakeRune("HeavyCoin", LOCTEXT("HeavyCoin", "Heavy Coin"), LOCTEXT("HeavyCoinD", "Coins roll a d20 instead."));
			B.DiceSides = 20;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "RiggedTable", S::Fortune, LOCTEXT("RiggedTable", "Rigged Table"),
				LOCTEXT("RiggedTableD", "Flip the table: a burst of cards stuns everyone around you for 0.7s (longer with LUCK), and you keep a 15 point shield for 3s."),
				K::Burst, FBabelStatRequirement::Make(0, 0, 0, 14));
			D.Move.Shape = Circle(300.f);
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 12, DT::Physical, StatLck, 20.f, 260.f);
			D.Move.Hit.StunSeconds = 0.7f;
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 3.f;
			D.Move.Buff.Shield = 15.f;
			Timing(D, 0.3f, 0.35f, 13.f, 20.f);
			FBabelSkillRune A = MakeRune("HouseRules", LOCTEXT("HouseRules", "House Rules"), LOCTEXT("HouseRulesD", "For 3s you crit on 17+."));
			A.BuffCritDrop = 3;
			FBabelSkillRune B = MakeRune("BigTable", LOCTEXT("BigTable", "Big Table"), LOCTEXT("BigTableD", "The burst is 35% wider."));
			B.AreaScale = 1.35f;
			D.Runes = { A, B };
		}

		// ================================================================ SPELL TRADITIONS
		// Spells are skills with a tradition: they ride the same bar, ranks, runes and Masteries. Circle I asks for
		// one stat at 12, circle II at 13-14, circle III at 15 plus a second stat. Each tradition answers a force,
		// so its floors offer it more often, and two or four of a tradition on your bar attune (Data/BabelAttunement).

		// ---- ARCANE (INT): precise, far, clever ----
		{
			FBabelSkillDef& D = Begin(L, "LatticeBolts", S::Arcane, LOCTEXT("LatticeBolts", "Lattice Bolts"),
				LOCTEXT("LatticeBoltsD", "Three seeking bolts of pure geometry that never miss what they're thrown at. Two charges."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 12));
			D.Move.Count = 3;
			D.Move.Spread = 24.f;
			D.Move.ProjectileSpeed = 1700.f;
			D.Move.HomingRate = 6.f;
			D.Move.Charges = 2;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 4, DT::Mystical, StatInt, 6.f, 60.f);
			D.Move.CastStyle = EBabelCastStyle::Point;
			Timing(D, 0.2f, 0.2f, 6.f, 12.f);
			FBabelSkillRune A = MakeRune("FiveFold", LOCTEXT("FiveFold", "Fivefold"), LOCTEXT("FiveFoldD", "Five bolts instead of three."));
			A.CountBonus = 2;
			FBabelSkillRune B = MakeRune("Splinter", LOCTEXT("Splinter", "Splinter"), LOCTEXT("SplinterD", "Bolts roll a d8 and sunder."));
			B.DiceSides = 8;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Sunder, 0.5f);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "GravityWell", S::Arcane, LOCTEXT("GravityWell", "Gravity Well"),
				LOCTEXT("GravityWellD", "Fold the floor at your target: for 2s everything near it is dragged into the middle. Gather them, then hit them all."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 13));
			D.Move.Shape = Circle(320.f);
			D.Move.bPlaceAtTarget = true;
			D.Move.TravelDistance = 700.f;
			D.Move.LingerSeconds = 2.f;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 4, DT::Mystical, StatInt, 8.f, -420.f);
			D.Move.Hit.bNoHitStop = true;
			D.Move.CastStyle = EBabelCastStyle::Point;
			Timing(D, 0.35f, 0.3f, 13.f, 20.f);
			FBabelSkillRune A = MakeRune("EventHorizon", LOCTEXT("EventHorizon", "Event Horizon"), LOCTEXT("EventHorizonD", "Pulls 40% wider."));
			A.AreaScale = 1.4f;
			FBabelSkillRune B = MakeRune("Crush", LOCTEXT("Crush", "Crush Depth"), LOCTEXT("CrushD", "+4 damage per pulse and chills."));
			B.BonusDamage = 4;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 0.6f);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "PrismLance", S::Arcane, LOCTEXT("PrismLance", "Prism Lance"),
				LOCTEXT("PrismLanceD", "Hold still and split light into one long lance across the room. Slow to cast, hits everything on the line very hard."),
				K::Wave, FBabelStatRequirement::Make(0, 0, 14));
			D.Move.Shape = Lane(1100.f, 80.f);
			D.Move.Hit = MakeHit(D.GetName(), 10, 2, 8, DT::Mystical, StatInt, 30.f, 200.f);
			D.Move.CastStyle = EBabelCastStyle::Channel;
			Timing(D, 0.75f, 0.45f, 12.f, 26.f);
			FBabelSkillRune A = MakeRune("Refraction", LOCTEXT("Refraction", "Refraction"), LOCTEXT("RefractionD", "Twice as wide and gives 3s back per enemy hit."));
			A.AreaScale = 2.f;
			A.CooldownRefundPerHit = 3.f;
			FBabelSkillRune B = MakeRune("Afterimage", LOCTEXT("Afterimage", "Afterimage"), LOCTEXT("AfterimageD", "The lance fires again a moment later at half strength."));
			B.bEcho = true;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Mirrorstep", S::Arcane, LOCTEXT("Mirrorstep", "Mirrorstep"),
				LOCTEXT("MirrorstepD", "Step through a mirror and out beside your target in a burst of glass that shatters again a moment later. One recast within 3s."),
				K::Blink, FBabelStatRequirement::Make(0, 11, 15));
			D.Move.Shape = Circle(200.f);
			D.Move.TravelDistance = 600.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.Recasts = 1;
			D.Move.RecastWindow = 3.f;
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 8, DT::Mystical, StatInt, 18.f, 160.f);
			D.Move.bEcho = true;
			Timing(D, 0.15f, 0.25f, 11.f, 18.f);
			FBabelSkillRune A = MakeRune("SilverHall", LOCTEXT("SilverHall", "Silver Hall"), LOCTEXT("SilverHallD", "Steps 200 further and hits +2 harder."));
			A.TravelBonus = 200.f;
			A.BonusDamage = 2;
			FBabelSkillRune B = MakeRune("Shardstorm", LOCTEXT("Shardstorm", "Shardstorm"), LOCTEXT("ShardstormD", "The broken glass bleeds whatever it hits."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			D.Runes = { A, B };
		}

		// ---- DRACONIC (STR, spirit): you become the dragon ----
		{
			FBabelSkillDef& D = Begin(L, "CinderBreath", S::Draconic, LOCTEXT("CinderBreath", "Cinder Breath"),
				LOCTEXT("CinderBreathD", "Breathe a cone of kiln-fire in front of you. Burns everything in it. Circle I."),
				K::Burst, FBabelStatRequirement::Make(12));
			D.Move.Shape = Circle(460.f);
			D.Move.Shape.Shape = EBabelTelegraphShape::Cone;
			D.Move.Shape.ConeHalfAngle = 32.f;
			D.Move.Hit = MakeHit(D.GetName(), 5, 2, 6, DT::Mystical, StatStr, 15.f, 180.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 2);
			D.Move.CastStyle = EBabelCastStyle::Roar;
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.35f, 0.4f, 9.f, 18.f);
			FBabelSkillRune A = MakeRune("WideMaw", LOCTEXT("WideMaw", "Wide Maw"), LOCTEXT("WideMawD", "The cone is half again as big."));
			A.AreaScale = 1.5f;
			FBabelSkillRune B = MakeRune("FrostBreath", LOCTEXT("FrostBreath", "Rime Breath"), LOCTEXT("FrostBreathD", "Breathe frost instead: chills hard, +2 damage."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f, 2);
			B.BonusDamage = 2;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Wyrmclaw", S::Draconic, LOCTEXT("Wyrmclaw", "Wyrmclaw"),
				LOCTEXT("WyrmclawD", "Your hand becomes a claw for one lunging rake. Tears armor and opens wounds. Circle I."),
				K::Thrust, FBabelStatRequirement::Make(12));
			D.Move.Shape = Lane(260.f, 180.f);
			D.Move.TravelDistance = 220.f;
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 8, DT::Physical, StatStr, 22.f, 200.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.25f, 0.3f, 7.f, 14.f);
			FBabelSkillRune A = MakeRune("DeepRake", LOCTEXT("DeepRake", "Deep Rake"), LOCTEXT("DeepRakeD", "+3 damage and the claw reaches 60 further."));
			A.BonusDamage = 3;
			A.TravelBonus = 60.f;
			FBabelSkillRune B = MakeRune("Gouge", LOCTEXT("Gouge", "Gouge"), LOCTEXT("GougeD", "Sunders and hits 6 harder on poise."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
			B.PoiseDamageBonus = 6.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "ScaleMantle", S::Draconic, LOCTEXT("ScaleMantle", "Scale Mantle"),
				LOCTEXT("ScaleMantleD", "Grow scales for 5s: a 25 point shield (more with STR), +15 armor, and nothing staggers you. Circle II."),
				K::Warcry, FBabelStatRequirement::Make(13));
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.Shield = 25.f;
			D.Move.Buff.DefenseBonus = 15.f;
			D.Move.Buff.bHyperArmor = true;
			D.Move.CastStyle = EBabelCastStyle::Roar;
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.2f, 0.25f, 18.f, 16.f);
			FBabelSkillRune A = MakeRune("Molten", LOCTEXT("Molten", "Molten Scales"), LOCTEXT("MoltenD", "Your hits deal +3 while the scales last."));
			A.BuffFlatDamage = 3;
			FBabelSkillRune B = MakeRune("ElderHide", LOCTEXT("ElderHide", "Elder Hide"), LOCTEXT("ElderHideD", "Lasts 3s longer and +10 armor more."));
			B.BuffDurationBonus = 3.f;
			B.BuffDefense = 10.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Wingbeat", S::Draconic, LOCTEXT("Wingbeat", "Wingbeat"),
				LOCTEXT("WingbeatD", "Two wingbeats lift you over the fight and you come down on your target with a gust that throws everything back. Circle II."),
				K::Leap, FBabelStatRequirement::Make(14, 0, 10));
			D.Move.Shape = Circle(280.f);
			D.Move.TravelDistance = 520.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.AirTime = 0.55f;
			D.Move.Hit = MakeHit(D.GetName(), 7, 1, 10, DT::Crushing, StatStr, 28.f, 480.f);
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.25f, 0.35f, 11.f, 20.f);
			FBabelSkillRune A = MakeRune("Downdraft", LOCTEXT("Downdraft", "Downdraft"), LOCTEXT("DowndraftD", "The landing pulls them in instead of throwing them out."));
			A.KnockbackOverride = -350.f;
			FBabelSkillRune B = MakeRune("SkyFire", LOCTEXT("SkyFire", "Sky Fire"), LOCTEXT("SkyFireD", "You land in fire: burning ground for 2s."));
			B.LingerSeconds = 2.f;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.8f);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "TailLash", S::Draconic, LOCTEXT("TailLash", "Tail Lash"),
				LOCTEXT("TailLashD", "A spectral tail sweeps the ring around you. Huggers in the middle are safe: it hits what's at arm's length and beyond. Circle II."),
				K::Nova, FBabelStatRequirement::Make(13));
			D.Move.Shape = Ring(110.f, 360.f);
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 8, DT::Crushing, StatStr, 30.f, 380.f);
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.3f, 0.3f, 8.f, 16.f);
			FBabelSkillRune A = MakeRune("BarbedTail", LOCTEXT("BarbedTail", "Barbed Tail"), LOCTEXT("BarbedTailD", "Bleeds everything it hits."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			FBabelSkillRune B = MakeRune("Reach", LOCTEXT("TailReach", "Long Tail"), LOCTEXT("TailReachD", "Reaches 30% further."));
			B.AreaScale = 1.3f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "EmberSpit", S::Draconic, LOCTEXT("EmberSpit", "Ember Spit"),
				LOCTEXT("EmberSpitD", "Spit a glob of burning tar. Three charges, each back in 4s. Circle I."),
				K::Volley, FBabelStatRequirement::Make(12, 0, 10));
			D.Move.Count = 1;
			D.Move.ProjectileSpeed = 1500.f;
			D.Move.Charges = 3;
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Mystical, StatStr, 12.f, 140.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
			D.Move.CastStyle = EBabelCastStyle::Roar;
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.15f, 0.2f, 4.f, 10.f);
			FBabelSkillRune A = MakeRune("Tarpit", LOCTEXT("Tarpit", "Tarpit"), LOCTEXT("TarpitD", "Globs leave burning tar for 1.5s."));
			A.LingerSeconds = 1.5f;
			FBabelSkillRune B = MakeRune("Scatter", LOCTEXT("ScatterSpit", "Scatter"), LOCTEXT("ScatterSpitD", "Each spit is a spray of three."));
			B.CountBonus = 2;
			B.SpreadBonus = 25.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "OldKilnRoar", S::Draconic, LOCTEXT("OldKilnRoar", "Roar of the Old Kiln"),
				LOCTEXT("OldKilnRoarD", "A roar that shakes mortar loose: stuns everything close for 0.8s (longer with STR) and you hit +3 harder for 5s. Circle II."),
				K::Warcry, FBabelStatRequirement::Make(14));
			D.Move.Shape = Circle(340.f);
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 6, DT::Crushing, StatStr, 35.f, 300.f);
			D.Move.Hit.StunSeconds = 0.8f;
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.FlatDamage = 3;
			D.Move.CastStyle = EBabelCastStyle::Roar;
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.3f, 0.3f, 16.f, 18.f);
			FBabelSkillRune A = MakeRune("Dread", LOCTEXT("Dread", "Dread"), LOCTEXT("DreadD", "Twice as wide."));
			A.AreaScale = 2.f;
			FBabelSkillRune B = MakeRune("Bloodroar", LOCTEXT("Bloodroar", "Blood Roar"), LOCTEXT("BloodroarD", "Heals you 6 for every enemy it stuns."));
			B.HealPerHit = 6.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Dragonfall", S::Draconic, LOCTEXT("Dragonfall", "Dragonfall"),
				LOCTEXT("DragonfallD", "Call down the memory of a dragon on your target: a huge circle, 1s to get out, then fire and ruin that burns for 2s. Circle III."),
				K::Zone, FBabelStatRequirement::Make(15, 0, 12));
			D.Move.Shape = Circle(360.f);
			D.Move.bPlaceAtTarget = true;
			D.Move.TravelDistance = 800.f;
			D.Move.ArmSeconds = 1.f;
			D.Move.LingerSeconds = 2.f;
			D.Move.Hit = MakeHit(D.GetName(), 16, 3, 8, DT::Mystical, StatStr, 60.f, 500.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 3);
			D.Move.bHyperArmor = true;
			D.Move.CastStyle = EBabelCastStyle::Channel;
			D.Force = EBabelForce::Spirit;
			Timing(D, 0.6f, 0.5f, 24.f, 34.f);
			FBabelSkillRune A = MakeRune("Cataclysm", LOCTEXT("Cataclysm", "Cataclysm"), LOCTEXT("CataclysmD", "+6 damage and a 30% bigger circle."));
			A.BonusDamage = 6;
			A.AreaScale = 1.3f;
			FBabelSkillRune B = MakeRune("Ancestor", LOCTEXT("Ancestor", "Ancestor's Wrath"), LOCTEXT("AncestorD", "Comes back for 6s of its cooldown per enemy caught."));
			B.CooldownRefundPerHit = 6.f;
			D.Runes = { A, B };
		}

		// ---- FAITH (LUCK, angelic): protect and punish ----
		{
			FBabelSkillDef& D = Begin(L, "MendingLight", S::Faith, LOCTEXT("MendingLight", "Mending Light"),
				LOCTEXT("MendingLightD", "A short prayer: heal 22 at once and 15% lifesteal for 5s. Circle I."),
				K::Warcry, FBabelStatRequirement::Make(0, 0, 0, 12));
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.HealOnCast = 22.f;
			D.Move.Buff.LifestealPct = 15.f;
			D.Move.CastStyle = EBabelCastStyle::Channel;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.35f, 0.25f, 16.f, 14.f);
			FBabelSkillRune A = MakeRune("Psalm", LOCTEXT("Psalm", "Psalm"), LOCTEXT("PsalmD", "Heals 14 more."));
			A.HealOnCast = 14.f;
			FBabelSkillRune B = MakeRune("Vigil", LOCTEXT("Vigil", "Vigil"), LOCTEXT("VigilD", "Lasts 4s longer and +10 armor."));
			B.BuffDurationBonus = 4.f;
			B.BuffDefense = 10.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "JudgementLance", S::Faith, LOCTEXT("JudgementLance", "Judgement Lance"),
				LOCTEXT("JudgementLanceD", "Hurl a spear of lightning down a long lane. Everything on it is stunned for 0.4s (longer with LUCK). Circle I."),
				K::Wave, FBabelStatRequirement::Make(0, 0, 0, 12));
			D.Move.Shape = Lane(900.f, 90.f);
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 10, DT::Mystical, StatLck, 18.f, 160.f);
			D.Move.Hit.StunSeconds = 0.4f;
			D.Move.CastStyle = EBabelCastStyle::Throw;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.3f, 0.35f, 8.f, 16.f);
			FBabelSkillRune A = MakeRune("Verdict", LOCTEXT("Verdict", "Verdict"), LOCTEXT("VerdictD", "Rolls a d20 instead."));
			A.DiceSides = 20;
			FBabelSkillRune B = MakeRune("Forked", LOCTEXT("Forked", "Forked Bolt"), LOCTEXT("ForkedD", "Twice as wide."));
			B.AreaScale = 2.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "AegisOfWings", S::Faith, LOCTEXT("AegisOfWings", "Aegis of Wings"),
				LOCTEXT("AegisOfWingsD", "Fold bright wings around yourself: a 40 point shield (more with LUCK) for 5s. Circle II."),
				K::Warcry, FBabelStatRequirement::Make(0, 0, 0, 13));
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 5.f;
			D.Move.Buff.Shield = 40.f;
			D.Move.CastStyle = EBabelCastStyle::Channel;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.15f, 0.2f, 18.f, 14.f);
			FBabelSkillRune A = MakeRune("SwiftWings", LOCTEXT("SwiftWings", "Swift Wings"), LOCTEXT("SwiftWingsD", "You also move 25% faster while it lasts."));
			A.BuffMoveSpeed = 0.25f;
			FBabelSkillRune B = MakeRune("Unbowed", LOCTEXT("Unbowed", "Unbowed"), LOCTEXT("UnbowedD", "Nothing staggers you while it lasts."));
			B.bBuffHyperArmor = true;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "HallowedGround", S::Faith, LOCTEXT("HallowedGround", "Hallowed Ground"),
				LOCTEXT("HallowedGroundD", "Consecrate the floor around you for 4s: it burns your enemies and every enemy it touches heals you 2. Circle II."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 0, 13));
			D.Move.Shape = Circle(300.f);
			D.Move.LingerSeconds = 4.f;
			D.Move.HealPerHit = 2.f;
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 4, DT::Mystical, StatLck, 5.f, 40.f);
			D.Move.Hit.bNoHitStop = true;
			D.Move.CastStyle = EBabelCastStyle::Slam;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.3f, 0.3f, 14.f, 20.f);
			FBabelSkillRune A = MakeRune("Sanctum", LOCTEXT("Sanctum", "Sanctum"), LOCTEXT("SanctumD", "30% wider and lasts 2s longer."));
			A.AreaScale = 1.3f;
			A.LingerSeconds = 2.f;
			FBabelSkillRune B = MakeRune("Smite", LOCTEXT("Smite", "Smiting Ground"), LOCTEXT("SmiteD", "+3 damage a pulse and sunders."));
			B.BonusDamage = 3;
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Sunder, 0.5f);
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "HaloOfDawn", S::Faith, LOCTEXT("HaloOfDawn", "Halo of Dawn"),
				LOCTEXT("HaloOfDawnD", "A ring of blinding light flares out from you. Everything in the ring is stunned for 0.9s (longer with LUCK); the middle stays safe. Circle II."),
				K::Nova, FBabelStatRequirement::Make(0, 0, 0, 14));
			D.Move.Shape = Ring(140.f, 340.f);
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 8, DT::Mystical, StatLck, 20.f, 200.f);
			D.Move.Hit.StunSeconds = 0.9f;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.3f, 0.3f, 14.f, 18.f);
			FBabelSkillRune A = MakeRune("Corona", LOCTEXT("Corona", "Corona"), LOCTEXT("CoronaD", "40% bigger ring."));
			A.AreaScale = 1.4f;
			FBabelSkillRune B = MakeRune("Absolution", LOCTEXT("Absolution", "Absolution"), LOCTEXT("AbsolutionD", "Heals you 5 for every enemy it stuns."));
			B.HealPerHit = 5.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "ChoirOfBlades", S::Faith, LOCTEXT("ChoirOfBlades", "Choir of Blades"),
				LOCTEXT("ChoirOfBladesD", "Five singing blades of light that seek the nearest foes. Circle I."),
				K::Volley, FBabelStatRequirement::Make(0, 0, 0, 13));
			D.Move.Count = 5;
			D.Move.Spread = 40.f;
			D.Move.ProjectileSpeed = 1400.f;
			D.Move.HomingRate = 4.f;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 6, DT::Mystical, StatLck, 6.f, 60.f);
			D.Move.CastStyle = EBabelCastStyle::Point;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.25f, 0.25f, 9.f, 16.f);
			FBabelSkillRune A = MakeRune("Chorus", LOCTEXT("Chorus", "Full Chorus"), LOCTEXT("ChorusD", "Eight blades."));
			A.CountBonus = 3;
			FBabelSkillRune B = MakeRune("Hymn", LOCTEXT("Hymn", "Battle Hymn"), LOCTEXT("HymnD", "Each blade that hits gives 1s back."));
			B.CooldownRefundPerHit = 1.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "PillarOfDawn", S::Faith, LOCTEXT("PillarOfDawn", "Pillar of Dawn"),
				LOCTEXT("PillarOfDawnD", "Mark your target and the sky answers 0.8s later: a column of light that stuns for 1s (longer with LUCK). Circle III."),
				K::Zone, FBabelStatRequirement::Make(0, 0, 11, 15));
			D.Move.Shape = Circle(240.f);
			D.Move.bPlaceAtTarget = true;
			D.Move.TravelDistance = 800.f;
			D.Move.ArmSeconds = 0.8f;
			D.Move.LingerSeconds = 0.5f;
			D.Move.Hit = MakeHit(D.GetName(), 14, 2, 10, DT::Mystical, StatLck, 45.f, 120.f);
			D.Move.Hit.StunSeconds = 1.f;
			D.Move.CastStyle = EBabelCastStyle::Point;
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.35f, 0.35f, 18.f, 26.f);
			FBabelSkillRune A = MakeRune("Twinned", LOCTEXT("TwinnedPillar", "Twin Pillars"), LOCTEXT("TwinnedPillarD", "A second pillar falls a moment later."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("Radiance", LOCTEXT("Radiance", "Radiance"), LOCTEXT("RadianceD", "40% wider."));
			B.AreaScale = 1.4f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "SeraphDescent", S::Faith, LOCTEXT("SeraphDescent", "Seraph's Descent"),
				LOCTEXT("SeraphDescentD", "Rise on wings of light and land on your target. Untouchable in the air; the landing heals you 4 per enemy caught. Circle III."),
				K::Leap, FBabelStatRequirement::Make(11, 0, 0, 15));
			D.Move.Shape = Circle(260.f);
			D.Move.TravelDistance = 560.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.AirTime = 0.6f;
			D.Move.HealPerHit = 4.f;
			D.Move.Hit = MakeHit(D.GetName(), 10, 2, 8, DT::Mystical, StatLck, 35.f, 320.f);
			D.Force = EBabelForce::Angelic;
			Timing(D, 0.3f, 0.35f, 15.f, 24.f);
			FBabelSkillRune A = MakeRune("Herald", LOCTEXT("Herald", "Herald"), LOCTEXT("HeraldD", "+2 damage and +20 poise damage on landing."));
			A.BonusDamage = 2;
			A.PoiseDamageBonus = 20.f;
			FBabelSkillRune B = MakeRune("Featherfall", LOCTEXT("Featherfall", "Featherfall"), LOCTEXT("FeatherfallD", "Flies 200 further and comes back 3s sooner."));
			B.TravelBonus = 200.f;
			B.CooldownDelta = -3.f;
			D.Runes = { A, B };
		}

		// ---- INFERNAL (DEX, demonic): wound, then collect ----
		{
			FBabelSkillDef& D = Begin(L, "Hellbrand", S::Infernal, LOCTEXT("Hellbrand", "Hellbrand"),
				LOCTEXT("HellbrandD", "A quick lunge with a hand of hellfire: burns and sunders. Circle I."),
				K::Thrust, FBabelStatRequirement::Make(0, 12));
			D.Move.Shape = Lane(240.f, 120.f);
			D.Move.TravelDistance = 180.f;
			D.Move.Hit = MakeHit(D.GetName(), 5, 1, 6, DT::Mystical, StatDex, 15.f, 140.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.15f, 0.25f, 5.f, 12.f);
			FBabelSkillRune A = MakeRune("Searing", LOCTEXT("Searing", "Searing Mark"), LOCTEXT("SearingD", "Sunders too."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
			FBabelSkillRune B = MakeRune("Quickfire", LOCTEXT("Quickfire", "Quickfire"), LOCTEXT("QuickfireD", "Comes back 2s sooner."));
			B.CooldownDelta = -2.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "BrimstoneHex", S::Infernal, LOCTEXT("BrimstoneHex", "Brimstone Hex"),
				LOCTEXT("BrimstoneHexD", "Curse the ground under your target for 3s: anything standing in it is sundered and burned. Circle I."),
				K::Zone, FBabelStatRequirement::Make(0, 12));
			D.Move.Shape = Circle(260.f);
			D.Move.bPlaceAtTarget = true;
			D.Move.TravelDistance = 700.f;
			D.Move.LingerSeconds = 3.f;
			D.Move.Hit = MakeHit(D.GetName(), 2, 1, 4, DT::Mystical, StatDex, 6.f, 30.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Sunder, 0.6f);
			D.Move.Hit.bNoHitStop = true;
			D.Move.CastStyle = EBabelCastStyle::Point;
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.25f, 0.25f, 10.f, 14.f);
			FBabelSkillRune A = MakeRune("Plague", LOCTEXT("PlagueHex", "Plague Hex"), LOCTEXT("PlagueHexD", "Bleeds instead, and lasts 2s longer."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.6f);
			A.LingerSeconds = 2.f;
			FBabelSkillRune B = MakeRune("Wide", LOCTEXT("WideHex", "Wide Hex"), LOCTEXT("WideHexD", "40% wider."));
			B.AreaScale = 1.4f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "PactOfEmbers", S::Infernal, LOCTEXT("PactOfEmbers", "Pact of Embers"),
				LOCTEXT("PactOfEmbersD", "Sign with your own blood: for 6s your hits deal +3, crit one step easier and heal you 10% of the damage. Circle II."),
				K::Warcry, FBabelStatRequirement::Make(0, 13));
			D.Move.Buff.Label = D.GetName();
			D.Move.Buff.Duration = 6.f;
			D.Move.Buff.FlatDamage = 3;
			D.Move.Buff.CritThresholdDrop = 1;
			D.Move.Buff.LifestealPct = 10.f;
			D.Move.CastStyle = EBabelCastStyle::Roar;
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.2f, 0.2f, 18.f, 16.f);
			FBabelSkillRune A = MakeRune("Covenant", LOCTEXT("Covenant", "Dark Covenant"), LOCTEXT("CovenantD", "+3 more damage per hit."));
			A.BuffFlatDamage = 3;
			FBabelSkillRune B = MakeRune("Fine", LOCTEXT("FinePrint", "Fine Print"), LOCTEXT("FinePrintD", "Crit two steps easier."));
			B.BuffCritDrop = 1;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "ChainOfDebt", S::Infernal, LOCTEXT("ChainOfDebt", "Chain of Debt"),
				LOCTEXT("ChainOfDebtD", "Throw a burning chain down a lane and haul whatever it catches back to your feet. Circle II."),
				K::Wave, FBabelStatRequirement::Make(0, 13));
			D.Move.Shape = Lane(760.f, 100.f);
			D.Move.Hit = MakeHit(D.GetName(), 4, 1, 6, DT::Physical, StatDex, 20.f, -520.f);
			D.Move.CastStyle = EBabelCastStyle::Throw;
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.25f, 0.3f, 10.f, 16.f);
			FBabelSkillRune A = MakeRune("Collector", LOCTEXT("Collector", "Debt Collector"), LOCTEXT("CollectorD", "Pulled enemies are bled."));
			A.Status = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
			FBabelSkillRune B = MakeRune("Interest", LOCTEXT("ChainInterest", "Compound Interest"), LOCTEXT("ChainInterestD", "Twice as wide and 3s back per enemy hauled."));
			B.AreaScale = 2.f;
			B.CooldownRefundPerHit = 3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "InfernalStep", S::Infernal, LOCTEXT("InfernalStep", "Infernal Step"),
				LOCTEXT("InfernalStepD", "Drop through the floor and climb out behind your target in a burst of hellfire. Circle II."),
				K::Blink, FBabelStatRequirement::Make(0, 14));
			D.Move.Shape = Circle(220.f);
			D.Move.TravelDistance = 650.f;
			D.Move.bPlaceAtTarget = true;
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 8, DT::Mystical, StatDex, 20.f, 200.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 2);
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.12f, 0.25f, 10.f, 16.f);
			FBabelSkillRune A = MakeRune("Return", LOCTEXT("ReturnTrip", "Return Trip"), LOCTEXT("ReturnTripD", "The burst happens twice: once where you leave, once where you land."));
			A.bEcho = true;
			FBabelSkillRune B = MakeRune("Ashen", LOCTEXT("AshenPath", "Ashen Path"), LOCTEXT("AshenPathD", "Comes back 3s sooner."));
			B.CooldownDelta = -3.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "SoulHarvest", S::Infernal, LOCTEXT("SoulHarvest", "Soul Harvest"),
				LOCTEXT("SoulHarvestD", "Reap the circle around you: adds 15% of each target's missing health and heals you 5 per enemy caught. Circle III."),
				K::Burst, FBabelStatRequirement::Make(0, 15, 0, 12));
			D.Move.Shape = Circle(320.f);
			D.Move.Hit = MakeHit(D.GetName(), 6, 1, 10, DT::Mystical, StatDex, 25.f, 160.f);
			D.Move.Hit.MissingHealthPct = 15.f;
			D.Move.HealPerHit = 5.f;
			D.Move.bHyperArmor = true;
			D.Move.CastStyle = EBabelCastStyle::Sweep;
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.4f, 0.4f, 16.f, 24.f);
			FBabelSkillRune A = MakeRune("Glut", LOCTEXT("Glut", "Glut"), LOCTEXT("GlutD", "Heals 5 more per enemy."));
			A.HealPerHit = 5.f;
			FBabelSkillRune B = MakeRune("HarvestTithe", LOCTEXT("TitheHarvest", "The Tithe"), LOCTEXT("TitheHarvestD", "4s back per enemy caught."));
			B.CooldownRefundPerHit = 4.f;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "ImpSwarm", S::Infernal, LOCTEXT("ImpSwarm", "Imp Swarm"),
				LOCTEXT("ImpSwarmD", "Loose three cackling imps that hunt the nearest foes and bite. Two charges. Circle I."),
				K::Volley, FBabelStatRequirement::Make(0, 13));
			D.Move.Count = 3;
			D.Move.Spread = 50.f;
			D.Move.ProjectileSpeed = 1100.f;
			D.Move.HomingRate = 5.f;
			D.Move.Charges = 2;
			D.Move.Hit = MakeHit(D.GetName(), 3, 1, 4, DT::Physical, StatDex, 6.f, 60.f);
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.5f);
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.2f, 0.2f, 8.f, 12.f);
			FBabelSkillRune A = MakeRune("Brood", LOCTEXT("Brood", "Brood"), LOCTEXT("BroodD", "Five imps."));
			A.CountBonus = 2;
			FBabelSkillRune B = MakeRune("Firebrats", LOCTEXT("Firebrats", "Firebrats"), LOCTEXT("FirebratsD", "Imps burn instead of bite: +2 damage."));
			B.Status = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
			B.BonusDamage = 2;
			D.Runes = { A, B };
		}
		{
			FBabelSkillDef& D = Begin(L, "Hellmouth", S::Infernal, LOCTEXT("Hellmouth", "Hellmouth"),
				LOCTEXT("HellmouthD", "Tear open the floor at your target. 0.9s later it bites shut: unblockable, huge damage, and the pit burns for 2s. Circle III."),
				K::Zone, FBabelStatRequirement::Make(0, 15, 0, 12));
			D.Move.Shape = Circle(300.f);
			D.Move.bPlaceAtTarget = true;
			D.Move.TravelDistance = 750.f;
			D.Move.ArmSeconds = 0.9f;
			D.Move.LingerSeconds = 2.f;
			D.Move.Hit = MakeHit(D.GetName(), 14, 3, 8, DT::Mystical, StatDex, 50.f, 260.f);
			D.Move.Hit.bUnblockable = true;
			D.Move.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f, 2);
			D.Move.CastStyle = EBabelCastStyle::Slam;
			D.Force = EBabelForce::Demonic;
			Timing(D, 0.4f, 0.4f, 22.f, 30.f);
			FBabelSkillRune A = MakeRune("Maw", LOCTEXT("Maw", "Gaping Maw"), LOCTEXT("MawD", "30% wider and pulls them in."));
			A.AreaScale = 1.3f;
			A.KnockbackOverride = -300.f;
			FBabelSkillRune B = MakeRune("Toll", LOCTEXT("Toll", "The Toll"), LOCTEXT("TollD", "+8 damage."));
			B.BonusDamage = 8;
			D.Runes = { A, B };
		}

		return L;
	}
}

namespace BabelSkillCatalog
{
	const TArray<FBabelSkillDef>& Skills()
	{
		static const TArray<FBabelSkillDef> List = BuildSkills();
		return List;
	}

	const FBabelSkillDef* FindSkill(FName Id)
	{
		return Skills().FindByPredicate([Id](const FBabelSkillDef& D) { return D.Id == Id; });
	}
}

// ---------------------------------------------------------------------------------------------------------------------

namespace BabelSkills
{
	EBabelStat SchoolStat(EBabelSkillSchool School)
	{
		switch (School)
		{
		case EBabelSkillSchool::Might:   return EBabelStat::Strength;
		case EBabelSkillSchool::Arcane:  return EBabelStat::Intelligence;
		case EBabelSkillSchool::Shadow:  return EBabelStat::Dexterity;
		case EBabelSkillSchool::Fortune: return EBabelStat::Luck;
		case EBabelSkillSchool::Draconic: return EBabelStat::Strength;
		case EBabelSkillSchool::Faith:    return EBabelStat::Luck;
		case EBabelSkillSchool::Infernal: return EBabelStat::Dexterity;
		default: break;
		}
		return EBabelStat::Strength;
	}

	FString SchoolName(EBabelSkillSchool School)
	{
		switch (School)
		{
		case EBabelSkillSchool::Might:   return TEXT("Might");
		case EBabelSkillSchool::Arcane:  return TEXT("Arcane");
		case EBabelSkillSchool::Shadow:  return TEXT("Shadow");
		case EBabelSkillSchool::Fortune: return TEXT("Fortune");
		case EBabelSkillSchool::Draconic: return TEXT("Draconic");
		case EBabelSkillSchool::Faith:    return TEXT("Faith");
		case EBabelSkillSchool::Infernal: return TEXT("Infernal");
		default: break;
		}
		return FString();
	}

	static void ScaleShape(FBabelShapeParams& Shape, float Scale)
	{
		Shape.Radius *= Scale;
		Shape.InnerRadius *= Scale;
		Shape.Length *= Scale;
		Shape.Width *= Scale;
	}

	void ApplyRank(const FBabelSkillDef& Def, int32 Rank, FBabelWeaponArt& InOut)
	{
		const int32 Steps = FMath::Clamp(Rank, 1, MaxRank) - 1;
		if (Steps <= 0)
		{
			return;
		}
		if (InOut.Hit.BaseDamage > 0 || InOut.Hit.DiceCount > 0)
		{
			InOut.Hit.BaseDamage += Def.DamagePerRank * Steps;
		}
		InOut.Cooldown = FMath::Max(1.5f, InOut.Cooldown - Def.CooldownPerRank * Steps);
		ScaleShape(InOut.Shape, 1.f + Def.AreaPerRank * Steps);
		if (InOut.Buff.HasDuration())
		{
			InOut.Buff.Duration += Def.BuffDurationPerRank * Steps;
		}
	}

	void ApplyRune(const FBabelSkillRune& Rune, FBabelWeaponArt& M)
	{
		M.Hit.BaseDamage = FMath::Max(0, M.Hit.BaseDamage + Rune.BonusDamage);
		if (Rune.DiceSides > 0)
		{
			M.Hit.DiceSides = Rune.DiceSides;
		}
		if (Rune.bOverrideDamageType)
		{
			M.Hit.DamageType = Rune.DamageType;
		}
		if (Rune.Status.IsSet())
		{
			M.Hit.OnHitStatus = Rune.Status;
		}
		M.Hit.PoiseDamage += Rune.PoiseDamageBonus;
		if (!FMath::IsNearlyZero(Rune.KnockbackOverride))
		{
			M.Hit.Knockback = Rune.KnockbackOverride;
		}

		if (!FMath::IsNearlyEqual(Rune.AreaScale, 1.f))
		{
			ScaleShape(M.Shape, Rune.AreaScale);
		}
		M.TravelDistance += Rune.TravelBonus;
		if (M.Kind == EBabelArtKind::Dash || M.Kind == EBabelArtKind::Wave)
		{
			M.Shape.Length += Rune.TravelBonus;
		}
		M.Count = FMath::Max(1, M.Count + Rune.CountBonus);
		M.Spread += Rune.SpreadBonus;
		M.HomingRate = FMath::Max(M.HomingRate, Rune.HomingRate);
		M.LingerSeconds += Rune.LingerSeconds;

		M.Cooldown = FMath::Max(1.f, M.Cooldown + Rune.CooldownDelta);
		M.StaminaCost = FMath::Max(0.f, M.StaminaCost + Rune.StaminaDelta);
		M.bHyperArmor |= Rune.bHyperArmor;

		M.bEcho |= Rune.bEcho;
		M.HealPerHit += Rune.HealPerHit;
		M.StaminaPerHit += Rune.StaminaPerHit;
		M.CooldownRefundPerHit += Rune.CooldownRefundPerHit;

		if (M.Buff.HasDuration())
		{
			M.Buff.Duration += Rune.BuffDurationBonus;
		}
		M.Buff.FlatDamage += Rune.BuffFlatDamage;
		M.Buff.DefenseBonus += Rune.BuffDefense;
		M.Buff.CritThresholdDrop += Rune.BuffCritDrop;
		M.Buff.bHyperArmor |= Rune.bBuffHyperArmor;
		M.Buff.MoveSpeedScale += Rune.BuffMoveSpeed;
		M.Buff.HealOnCast += Rune.HealOnCast;
	}

	bool BuildMove(const FBabelLearnedSkill& Learned, FBabelWeaponArt& OutMove)
	{
		const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Learned.Id);
		if (!Def)
		{
			OutMove = FBabelWeaponArt();
			return false;
		}
		OutMove = Def->Move;
		ApplyRank(*Def, Learned.Rank, OutMove);
		if (Def->Runes.IsValidIndex(Learned.Rune))
		{
			ApplyRune(Def->Runes[Learned.Rune], OutMove);
		}
		if (const FBabelSkillRune* Mastery = BabelMasteries::Find(Learned.Mastery))
		{
			// A Mastery is written as a rune, so it bends the move the same way, last.
			const int32 CountBefore = OutMove.Count;
			ApplyRune(*Mastery, OutMove);
			OutMove.Count = FMath::Min(OutMove.Count, FMath::Max(BabelMasteries::MaxVolleyCount, CountBefore));
		}
		OutMove.Hit.DisplayName = OutMove.Name;
		OutMove.Hit.bIsSkill = true;
		return true;
	}

	bool NeedsRune(const FBabelLearnedSkill& Learned)
	{
		const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Learned.Id);
		return Def && Def->Runes.Num() > 0 && Learned.Rank >= RuneRank && Learned.Rune == INDEX_NONE;
	}

	FString Summarize(const FBabelWeaponArt& M)
	{
		TArray<FString> Parts;
		if (M.Hit.BaseDamage > 0 || M.Hit.DiceCount > 0)
		{
			FString Dmg = FString::Printf(TEXT("%d + %dd%d %s"), M.Hit.BaseDamage, M.Hit.DiceCount, M.Hit.DiceSides,
				*BabelDamage::TypeName(M.Hit.DamageType).ToLower());
			if (M.Kind == EBabelArtKind::Volley && M.Count > 1)
			{
				Dmg += FString::Printf(TEXT(" x%d"), M.Count);
			}
			Parts.Add(Dmg);
		}
		Parts.Add(FString::Printf(TEXT("%.0fs"), M.Cooldown));
		if (M.Hit.OnHitStatus.IsSet())
		{
			Parts.Add(FBabelStatusSet::Name(M.Hit.OnHitStatus.Status).ToLower());
		}
		if (M.LingerSeconds > 0.f)
		{
			Parts.Add(FString::Printf(TEXT("lingers %.0fs"), M.LingerSeconds));
		}
		if (M.Buff.HasDuration())
		{
			Parts.Add(FString::Printf(TEXT("buff %.0fs"), M.Buff.Duration));
		}
		if (M.bEcho)
		{
			Parts.Add(TEXT("echoes"));
		}
		return FString::Join(Parts, TEXT(", "));
	}
}

#undef LOCTEXT_NAMESPACE

EBabelSkillRole BabelSkills::RoleOf(const FBabelWeaponArt& Move)
{
	switch (Move.Kind)
	{
	case EBabelArtKind::Dash:
	case EBabelArtKind::Leap:
	case EBabelArtKind::Blink:
		return EBabelSkillRole::Movement;
	case EBabelArtKind::Warcry:
		return EBabelSkillRole::Guard;
	case EBabelArtKind::Zone:
	case EBabelArtKind::Nova:
		return EBabelSkillRole::Control;
	default:
		break;
	}
	if (Move.HealPerHit > 0.f || Move.Buff.HealOnCast > 0.f || Move.Buff.bHyperArmor || Move.Buff.DefenseBonus > 0.f)
	{
		return EBabelSkillRole::Guard;
	}
	const EBabelStatus Status = Move.Hit.OnHitStatus.Status;
	if (Move.Hit.Knockback < 0.f || (Move.Hit.OnHitStatus.IsSet() && Status == EBabelStatus::Chill))
	{
		return EBabelSkillRole::Control;
	}
	return EBabelSkillRole::Damage;
}

FString BabelSkills::RoleName(EBabelSkillRole Role)
{
	switch (Role)
	{
	case EBabelSkillRole::Movement: return TEXT("MOVEMENT");
	case EBabelSkillRole::Control: return TEXT("CONTROL");
	case EBabelSkillRole::Guard: return TEXT("GUARD");
	default: return TEXT("DAMAGE");
	}
}
