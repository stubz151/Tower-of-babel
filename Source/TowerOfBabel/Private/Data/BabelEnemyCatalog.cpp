#include "Data/BabelEnemyCatalog.h"

#include "AI/BabelEnemyIntent.h"

#define LOCTEXT_NAMESPACE "BabelEnemies"

namespace
{
	using M = EBabelEnemyMove;
	using S = EBabelTelegraphShape;
	using D = EBabelDamageType;

	FBabelShapeParams EnemyCircle(float Radius)
	{
		FBabelShapeParams P;
		P.Shape = S::Circle;
		P.Radius = Radius;
		return P;
	}

	FBabelShapeParams Cone(float Radius, float HalfAngle)
	{
		FBabelShapeParams P;
		P.Shape = S::Cone;
		P.Radius = Radius;
		P.ConeHalfAngle = HalfAngle;
		return P;
	}

	FBabelShapeParams EnemyLane(float Length, float Width)
	{
		FBabelShapeParams P;
		P.Shape = S::Line;
		P.Length = Length;
		P.Width = Width;
		return P;
	}

	FBabelShapeParams EnemyRing(float Inner, float Outer)
	{
		FBabelShapeParams P;
		P.Shape = S::Ring;
		P.InnerRadius = Inner;
		P.Radius = Outer;
		return P;
	}

	/**
	 * One attack. Damage is base + dice like everything else in the game. Area moves (everything except
	 * strikes and blinks) can't be parried: you read them and step out. Projectiles can be parried back.
	 */
	FBabelEnemyAttackDef Atk(const FText& Name, M Move, const FBabelShapeParams& Shape, float Telegraph, int32 Base, int32 Dice, int32 Sides,
		D Type, float MinRange, float MaxRange, float Cooldown, float Recovery, float Poise = 20.f, float Knockback = 250.f)
	{
		FBabelEnemyAttackDef A;
		A.Name = Name;
		A.Move = Move;
		A.Shape = Shape;
		A.Telegraph = Telegraph;
		A.MinRange = MinRange;
		A.MaxRange = MaxRange;
		A.Cooldown = Cooldown;
		A.Recovery = Recovery;
		A.Hit.DisplayName = Name;
		A.Hit.BaseDamage = Base;
		A.Hit.DiceCount = Dice;
		A.Hit.DiceSides = Sides;
		A.Hit.DamageType = Type;
		A.Hit.PoiseDamage = Poise;
		A.Hit.Knockback = Knockback;
		A.Hit.StaminaCost = 18.f; // what a block of it drains, times GuardDamage
		A.Hit.GuardDamage = 1.2f;
		A.Hit.bUnparryable = Move != M::Strike && Move != M::Blink && Move != M::Projectile;
		return A;
	}

	FBabelEnemyDef Enemy(FName Id, const FText& Name, const FText& Lore, EBabelForce Force, EBabelEnemyBody Body, const FLinearColor& Color,
		float Health, float Poise, float Speed, float PreferredRange, int32 Threat)
	{
		FBabelEnemyDef E;
		E.Id = Id;
		E.Name = Name;
		E.Lore = Lore;
		E.Force = Force;
		E.Body = Body;
		E.Color = Color;
		E.MaxHealth = Health;
		E.MaxPoise = Poise;
		E.MoveSpeed = Speed;
		E.PreferredRange = PreferredRange;
		E.Threat = Threat;
		return E;
	}

	/**
	 * Strings: attack From flows into attack To (indices in the enemy's catalog kit), with a short breath and a
	 * shorter second telegraph. Each string is a little sentence the enemy speaks: learn it and you know where
	 * the punish window really is.
	 */
	void LinkString(TArray<FBabelEnemyDef>& L, FName Id, int32 From, int32 To, EBabelFollowUpWhen When)
	{
		for (FBabelEnemyDef& E : L)
		{
			if (E.Id == Id && E.Attacks.IsValidIndex(From) && E.Attacks.IsValidIndex(To) && From != To)
			{
				E.Attacks[From].FollowUp = To;
				E.Attacks[From].FollowUpWhen = static_cast<uint8>(When);
			}
		}
	}

	using FollowWhen = EBabelFollowUpWhen;

	const FLinearColor Mudbrick(0.42f, 0.24f, 0.14f);
	const FLinearColor EnemyGold(0.95f, 0.75f, 0.3f);
	const FLinearColor EnemyEmber(0.9f, 0.28f, 0.08f);
	const FLinearColor Teal(0.2f, 0.7f, 0.65f);
}

namespace
{
	/**
	 * Spell ground for enemies: a big status slam leaves its element on the floor for a few seconds. That ground is a
	 * combo field (Combat/BabelComboFields): enemies who attack out of it pick the status up, and your burst can
	 * unmake it. At most one lingering attack per enemy, so the floor never turns into a carpet.
	 */
	void EnemyGroundZonePass(TArray<FBabelEnemyDef>& List)
	{
		for (FBabelEnemyDef& Def : List)
		{
			bool bHasGround = false;
			for (const FBabelEnemyAttackDef& A : Def.Attacks)
			{
				bHasGround |= A.LingerSeconds > 0.f;
			}
			if (bHasGround)
			{
				continue;
			}
			for (FBabelEnemyAttackDef& A : Def.Attacks)
			{
				const bool bAreaMove = A.Move == EBabelEnemyMove::Strike || A.Move == EBabelEnemyMove::Nova || A.Move == EBabelEnemyMove::Leap
					|| A.Move == EBabelEnemyMove::Vortex;
				const bool bRound = A.Shape.Shape == EBabelTelegraphShape::Circle || A.Shape.Shape == EBabelTelegraphShape::Ring;
				if (bAreaMove && bRound && A.Shape.Radius >= 200.f && A.Hit.OnHitStatus.IsSet())
				{
					A.LingerSeconds = 2.5f;
					break;
				}
			}
		}
	}
}

namespace BabelEnemyCatalog
{
	const TArray<FBabelEnemyDef>& Enemies()
	{
		static TArray<FBabelEnemyDef> List = []()
		{
			TArray<FBabelEnemyDef> L;

			// =========================================================================================== KILN (neutral)
			{
				FBabelEnemyDef E = Enemy("KilnThrall", LOCTEXT("KilnThrall", "Kiln Thrall"),
					LOCTEXT("KilnThrallL", "Brickmakers who never stopped. They swing their moulds like clubs."),
					EBabelForce::Neutral, EBabelEnemyBody::Humanoid, Mudbrick, 34.f, 25.f, 340.f, 200.f, 1);
				E.Stats.Strength = 12;
				E.Attacks.Add(Atk(LOCTEXT("BrickSwipe", "Brick Swipe"), M::Strike, Cone(230.f, 55.f), 0.7f, 5, 1, 4, D::Physical, 0.f, 260.f, 2.2f, 0.8f));
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("MouldSlam", "Mould Slam"), M::Strike, EnemyLane(300.f, 120.f), 0.95f, 7, 1, 6, D::Crushing, 0.f, 300.f, 4.f, 1.1f, 35.f, 350.f);
					A.TrackFraction = 0.6f;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("BrickHurler", LOCTEXT("BrickHurler", "Brick Hurler"),
					LOCTEXT("BrickHurlerL", "Keeps its distance and lobs fired bricks where you are about to be."),
					EBabelForce::Neutral, EBabelEnemyBody::Humanoid, Mudbrick * 0.8f, 26.f, 15.f, 300.f, 650.f, 1);
				E.Scale = 0.9f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("LobbedBricks", "Lobbed Bricks"), M::Barrage, EnemyCircle(110.f), 0.95f, 5, 1, 4, D::Crushing, 300.f, 1100.f, 3.5f, 0.9f, 15.f, 150.f);
					A.Count = 3;
					A.Spread = 170.f;
					A.Stagger = 0.25f;
					E.Attacks.Add(A);
				}
				E.Attacks.Add(Atk(LOCTEXT("Shove", "Shove"), M::Strike, Cone(170.f, 50.f), 0.55f, 3, 1, 4, D::Physical, 0.f, 200.f, 2.5f, 0.6f, 10.f, 600.f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("KilnBrute", LOCTEXT("KilnBrute", "Kiln Brute"),
					LOCTEXT("KilnBruteL", "A foreman of the Kilns, half fused with his furnace. Leaps, then the ground cracks in rings."),
					EBabelForce::Neutral, EBabelEnemyBody::Brute, Mudbrick * 1.3f, 150.f, 90.f, 260.f, 260.f, 4);
				E.bElite = true;
				E.Scale = 1.5f;
				E.Armor = 40.f;
				E.PoiseDefense = 30.f;
				E.Stats.Strength = 16;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("KilnLeap", "Kiln Leap"), M::Leap, EnemyCircle(270.f), 1.0f, 10, 2, 6, D::Crushing, 400.f, 1100.f, 6.f, 1.4f, 60.f, 600.f);
					A.bHyperArmor = true;
					A.Speed = 1.f; // leap time scale
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f, 2);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Shockwave", "Shockwave"), M::Nova, EnemyRing(190.f, 560.f), 1.1f, 7, 1, 6, D::Crushing, 0.f, 500.f, 7.f, 1.2f, 40.f, 500.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("FurnaceCleave", "Furnace Cleave"), M::Strike, Cone(320.f, 70.f), 0.85f, 9, 1, 8, D::Physical, 0.f, 320.f, 3.5f, 1.2f, 50.f, 450.f);
					A.bHyperArmor = true;
					A.Hit.bUnblockable = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// =========================================================================================== ANGELIC
			{
				FBabelEnemyDef E = Enemy("ChoirLancer", LOCTEXT("ChoirLancer", "Choir Lancer"),
					LOCTEXT("ChoirLancerL", "Sings one note, lowers its spear, and charges down the note's line."),
					EBabelForce::Angelic, EBabelEnemyBody::Humanoid, EnemyGold, 40.f, 35.f, 330.f, 450.f, 2);
				E.Scale = 1.1f;
				E.Armor = 20.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("JudgementCharge", "Judgement Charge"), M::Charge, EnemyLane(950.f, 150.f), 0.9f, 8, 1, 6, D::Physical, 300.f, 950.f, 4.5f, 1.3f, 40.f, 700.f);
					A.Speed = 2300.f;
					A.TrackFraction = 0.7f;
					A.Hit.bUnblockable = true;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Sunder, 1.f);
					E.Attacks.Add(A);
				}
				E.Attacks.Add(Atk(LOCTEXT("SpearThrust", "Spear Thrust"), M::Strike, EnemyLane(340.f, 90.f), 0.6f, 6, 1, 4, D::Physical, 0.f, 330.f, 2.f, 0.7f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("HaloWarden", LOCTEXT("HaloWarden", "Halo Warden"),
					LOCTEXT("HaloWardenL", "Its halo widens into a ring of judgement. The only mercy is at its feet."),
					EBabelForce::Angelic, EBabelEnemyBody::Floater, EnemyGold * 1.2f, 46.f, 40.f, 240.f, 380.f, 2);
				E.Ward = 40.f;
				E.Attacks.Add(Atk(LOCTEXT("HaloNova", "Halo Nova"), M::Nova, EnemyRing(170.f, 500.f), 1.0f, 7, 1, 6, D::Mystical, 150.f, 520.f, 4.f, 1.0f, 25.f, 400.f));
				// When you hide in the hole, it answers with a burst: the pair teaches spacing.
				E.Attacks.Add(Atk(LOCTEXT("Sunburst", "Sunburst"), M::Nova, EnemyCircle(230.f), 0.75f, 6, 1, 6, D::Mystical, 0.f, 200.f, 3.f, 0.9f, 25.f, 450.f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("SeraphArcher", LOCTEXT("SeraphArcher", "Seraph Archer"),
					LOCTEXT("SeraphArcherL", "Draws a bow of light. Its volleys can be parried straight back."),
					EBabelForce::Angelic, EBabelEnemyBody::Humanoid, EnemyGold * 0.9f, 30.f, 20.f, 320.f, 750.f, 2);
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("VolleyOfLight", "Lance of Light"), M::Projectile, EnemyLane(900.f, 60.f), 0.8f, 8, 1, 6, D::Mystical, 250.f, 1300.f, 3.4f, 0.9f, 25.f, 350.f);
					A.Count = 1; // one heavy lance you can read and sidestep, not a spray
					A.Spread = 28.f;
					A.Speed = 1400.f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("JudgementBeam", "Judgement Beam"), M::Strike, EnemyLane(1200.f, 80.f), 1.15f, 9, 1, 6, D::Mystical, 300.f, 1200.f, 6.f, 1.2f, 30.f, 300.f);
					A.TrackFraction = 0.75f;
					A.Hit.bUnparryable = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// =========================================================================================== DEMONIC
			{
				FBabelEnemyDef E = Enemy("EmberImp", LOCTEXT("EmberImp", "Ember Imp"),
					LOCTEXT("EmberImpL", "Fast, fragile, spiteful. Spits homing cinders and dives into you, leaving fire behind."),
					EBabelForce::Demonic, EBabelEnemyBody::Floater, EnemyEmber, 20.f, 10.f, 430.f, 500.f, 1);
				E.Scale = 0.7f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SpitCinder", "Spit Cinder"), M::Projectile, EnemyLane(500.f, 30.f), 0.55f, 3, 1, 4, D::Mystical, 200.f, 1000.f, 2.2f, 0.5f, 8.f, 120.f);
					A.Speed = 850.f;
					A.HomingRate = 90.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.6f);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("CinderDive", "Cinder Dive"), M::Leap, EnemyCircle(150.f), 0.75f, 4, 1, 4, D::Mystical, 150.f, 650.f, 5.f, 0.9f, 15.f, 300.f);
					A.LingerSeconds = 2.5f;
					A.Speed = 1.3f;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("BrimstoneHulk", LOCTEXT("BrimstoneHulk", "Brimstone Hulk"),
					LOCTEXT("BrimstoneHulkL", "Pulls the ceiling down in burning stones. Charges when you hide."),
					EBabelForce::Demonic, EBabelEnemyBody::Brute, EnemyEmber * 0.8f, 170.f, 100.f, 250.f, 400.f, 4);
				E.bElite = true;
				E.Scale = 1.55f;
				E.Armor = 30.f;
				E.Ward = 30.f;
				E.Stats.Strength = 16;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("BrimstoneRain", "Brimstone Rain"), M::Barrage, EnemyCircle(190.f), 1.05f, 9, 1, 6, D::Mystical, 0.f, 1200.f, 6.f, 1.0f, 30.f, 350.f);
					A.Count = 3;
					A.Spread = 320.f;
					A.Stagger = 0.3f;
					A.LingerSeconds = 2.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 1.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Hellfist", "Hellfist"), M::Strike, EnemyCircle(250.f), 0.9f, 11, 1, 8, D::Crushing, 0.f, 260.f, 3.5f, 1.3f, 60.f, 650.f);
					A.bHyperArmor = true;
					A.Hit.bUnparryable = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("MoltenCharge", "Molten Charge"), M::Charge, EnemyLane(750.f, 220.f), 1.0f, 10, 1, 8, D::Crushing, 350.f, 800.f, 6.f, 1.5f, 50.f, 800.f);
					A.Speed = 1800.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("ChainFiend", LOCTEXT("ChainFiend", "Chain Fiend"),
					LOCTEXT("ChainFiendL", "Whips a burning chain across the room, then spins it when you close in."),
					EBabelForce::Demonic, EBabelEnemyBody::Beast, EnemyEmber * 0.6f, 48.f, 35.f, 360.f, 420.f, 2);
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("ChainLash", "Chain Lash"), M::Strike, EnemyLane(620.f, 85.f), 0.75f, 7, 1, 6, D::Physical, 200.f, 620.f, 2.6f, 0.9f, 25.f, 300.f);
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f, 2);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("ChainWhirl", "Chain Whirl"), M::Nova, EnemyCircle(290.f), 0.85f, 6, 1, 4, D::Physical, 0.f, 280.f, 4.f, 1.1f, 30.f, 500.f);
					A.Hit.bUnblockable = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// =========================================================================================== SPIRIT
			{
				FBabelEnemyDef E = Enemy("AncestorShade", LOCTEXT("AncestorShade", "Ancestor Shade"),
					LOCTEXT("AncestorShadeL", "A builder's ghost. Steps through the veil and reappears at your back."),
					EBabelForce::Spirit, EBabelEnemyBody::Humanoid, Teal * 0.8f, 32.f, 20.f, 360.f, 300.f, 2);
				E.Ward = 25.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("GraveStep", "Grave Step"), M::Blink, Cone(240.f, 60.f), 0.6f, 7, 1, 6, D::Mystical, 200.f, 900.f, 4.5f, 1.0f, 25.f, 300.f);
					A.TrackFraction = 0.35f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Wail", "Wail"), M::Nova, EnemyRing(130.f, 420.f), 0.9f, 5, 1, 6, D::Mystical, 0.f, 420.f, 5.f, 1.0f, 30.f, 300.f);
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("WispMother", LOCTEXT("WispMother", "Wisp Mother"),
					LOCTEXT("WispMotherL", "Releases slow wisps that follow you. Dodge late and they overshoot."),
					EBabelForce::Spirit, EBabelEnemyBody::Floater, Teal, 34.f, 20.f, 280.f, 650.f, 2);
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Wisps", "Wisp"), M::Projectile, EnemyLane(450.f, 40.f), 0.85f, 7, 1, 6, D::Mystical, 200.f, 1300.f, 4.f, 0.9f, 15.f, 200.f);
					A.Count = 1;
					A.Spread = 80.f;
					A.Speed = 620.f;
					A.HomingRate = 75.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 0.5f);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("LanternBurst", "Lantern Burst"), M::Barrage, EnemyCircle(160.f), 0.95f, 6, 1, 6, D::Mystical, 0.f, 1100.f, 4.5f, 0.9f, 20.f, 250.f);
					A.Count = 3;
					A.Spread = 220.f;
					A.Stagger = 0.2f;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("RootTotem", LOCTEXT("RootTotem", "Root Totem"),
					LOCTEXT("RootTotemL", "Doesn't move. Doesn't need to. Roots burst where you stand and a thorn ring closes in."),
					EBabelForce::Spirit, EBabelEnemyBody::Totem, Teal * 0.5f + Mudbrick * 0.5f, 60.f, 999.f, 0.f, 900.f, 2);
				E.PoiseDefense = 60.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Rootsnap", "Rootsnap"), M::Barrage, EnemyCircle(165.f), 1.0f, 6, 1, 6, D::Crushing, 0.f, 1600.f, 2.6f, 0.6f, 30.f, 200.f);
					A.Count = 1;
					A.Spread = 0.f;
					E.Attacks.Add(A);
				}
				E.Attacks.Add(Atk(LOCTEXT("ThornRing", "Thorn Ring"), M::Nova, EnemyRing(320.f, 680.f), 1.2f, 6, 1, 6, D::Physical, 250.f, 700.f, 5.5f, 0.8f, 20.f, 250.f));
				L.Add(E);
			}

			// =========================================================================================== NEW: spokes, pulls, callers
			{
				FBabelEnemyDef E = Enemy("SlagGolem", LOCTEXT("SlagGolem", "Slag Golem"),
					LOCTEXT("SlagGolemL", "Kiln waste that learned to stand. It cracks the floor in a cross, then an X."),
					EBabelForce::Neutral, EBabelEnemyBody::Brute, Mudbrick * 0.6f, 70.f, 60.f, 220.f, 260.f, 2);
				E.Scale = 1.2f;
				E.Armor = 30.f;
				E.Stats.Strength = 14;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SlagCross", "Slag Cross"), M::Cross, EnemyLane(620.f, 120.f), 1.1f, 7, 1, 6, D::Crushing, 0.f, 600.f, 5.f, 1.3f, 35.f, 350.f);
					A.Count = 4;
					A.Spread = 0.f;
					A.LingerSeconds = 1.5f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SlagSaltire", "Slag Saltire"), M::Cross, EnemyLane(620.f, 120.f), 1.1f, 7, 1, 6, D::Crushing, 0.f, 600.f, 5.f, 1.3f, 35.f, 350.f);
					A.Count = 4;
					A.Spread = 45.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				E.Attacks.Add(Atk(LOCTEXT("SlagFist", "Slag Fist"), M::Strike, EnemyCircle(170.f), 0.75f, 6, 1, 6, D::Crushing, 0.f, 220.f, 2.5f, 1.f, 30.f, 400.f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("KilnOverseer", LOCTEXT("KilnOverseer", "Kiln Overseer"),
					LOCTEXT("KilnOverseerL", "Cracks the whip and the thralls come running. Kill it first or drown in mudbrick."),
					EBabelForce::Neutral, EBabelEnemyBody::Humanoid, Mudbrick * 1.5f, 120.f, 70.f, 280.f, 480.f, 4);
				E.bElite = true;
				E.Scale = 1.3f;
				E.Armor = 25.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("CrackTheWhip", "Crack the Whip"), M::Summon, EnemyCircle(90.f), 1.0f, 0, 0, 4, D::Physical, 0.f, 2000.f, 11.f, 1.0f);
					A.SummonId = "KilnThrall";
					A.Count = 2;
					A.Weight = 1.5f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("WhipLash", "Whip Lash"), M::Strike, EnemyLane(560.f, 90.f), 0.8f, 7, 1, 6, D::Physical, 0.f, 560.f, 3.f, 1.f, 25.f, -400.f);
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 1.f);
					E.Attacks.Add(A); // the lash drags you in
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("OverseerStomp", "Overseer's Stomp"), M::Nova, EnemyRing(150.f, 420.f), 0.95f, 8, 1, 6, D::Crushing, 0.f, 420.f, 6.f, 1.2f, 40.f, 450.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("CenserBearer", LOCTEXT("CenserBearer", "Censer Bearer"),
					LOCTEXT("CenserBearerL", "Swings holy smoke that drags the faithless toward it. Run, then dodge out as it lands."),
					EBabelForce::Angelic, EBabelEnemyBody::Humanoid, EnemyGold * 0.85f, 55.f, 40.f, 300.f, 380.f, 2);
				E.Ward = 25.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("IncensePull", "Incense Pull"), M::Vortex, EnemyCircle(300.f), 1.3f, 8, 1, 8, D::Mystical, 0.f, 750.f, 7.f, 1.3f, 30.f, 400.f);
					A.Speed = 230.f; // slower than you walk: you can fight it, but not stand still
					E.Attacks.Add(A);
				}
				E.Attacks.Add(Atk(LOCTEXT("CenserSwing", "Censer Swing"), M::Strike, Cone(240.f, 80.f), 0.8f, 5, 1, 6, D::Mystical, 0.f, 260.f, 2.6f, 0.9f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("ThroneWheel", LOCTEXT("ThroneWheel", "Throne Wheel"),
					LOCTEXT("ThroneWheelL", "A wheel within a wheel, rimmed with eyes. Its gaze falls in spokes; stand between them."),
					EBabelForce::Angelic, EBabelEnemyBody::Floater, EnemyGold * 1.2f, 140.f, 80.f, 240.f, 420.f, 4);
				E.bElite = true;
				E.Scale = 1.4f;
				E.Ward = 40.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("WheelOfEyes", "Wheel of Eyes"), M::Cross, EnemyLane(800.f, 140.f), 1.15f, 10, 1, 8, D::Mystical, 0.f, 800.f, 6.f, 1.2f, 35.f, 350.f);
					A.Count = 4;
					A.Spread = 15.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Ophanim", "Ophanim Rain"), M::Barrage, EnemyCircle(170.f), 1.05f, 9, 1, 6, D::Mystical, 300.f, 1400.f, 6.f, 1.0f, 30.f, 300.f);
					A.Count = 3;
					A.Spread = 260.f;
					A.Stagger = 0.3f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("GazeOfJudgement", "Gaze of Judgement"), M::Vortex, EnemyCircle(340.f), 1.3f, 10, 2, 6, D::Mystical, 0.f, 900.f, 9.f, 1.5f, 50.f, 500.f);
					A.Speed = 260.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("Hellhound", LOCTEXT("Hellhound", "Hellhound"),
					LOCTEXT("HellhoundL", "They hunt in packs and lunge in short, fast lines. Fragile: one good hit."),
					EBabelForce::Demonic, EBabelEnemyBody::Beast, EnemyEmber * 0.7f, 22.f, 12.f, 450.f, 300.f, 1);
				E.Scale = 0.85f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Lunge", "Lunge"), M::Charge, EnemyLane(420.f, 110.f), 0.6f, 4, 1, 6, D::Physical, 150.f, 420.f, 2.8f, 0.9f, 15.f, 250.f);
					A.Speed = 2100.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.5f);
					E.Attacks.Add(A);
				}
				E.Attacks.Add(Atk(LOCTEXT("Bite", "Bite"), M::Strike, Cone(160.f, 40.f), 0.5f, 3, 1, 4, D::Physical, 0.f, 180.f, 1.8f, 0.7f, 10.f, 100.f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("PitSummoner", LOCTEXT("PitSummoner", "Pit Summoner"),
					LOCTEXT("PitSummonerL", "Opens little doors in the floor. Imps climb out. Close the summoner, not the doors."),
					EBabelForce::Demonic, EBabelEnemyBody::Humanoid, EnemyEmber * 0.5f, 45.f, 25.f, 280.f, 650.f, 2);
				E.Ward = 20.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("OpenThePit", "Open the Pit"), M::Summon, EnemyCircle(90.f), 1.1f, 0, 0, 4, D::Physical, 200.f, 2000.f, 12.f, 1.0f);
					A.SummonId = "EmberImp";
					A.Count = 2;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Hellbolt", "Hellbolt"), M::Projectile, EnemyLane(1000.f, 30.f), 0.8f, 6, 1, 6, D::Mystical, 250.f, 1200.f, 3.2f, 0.9f, 15.f, 200.f);
					A.Count = 1;
					A.Speed = 1300.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.5f);
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("MireHag", LOCTEXT("MireHag", "Mire Hag"),
					LOCTEXT("MireHagL", "Pulls you into the bog she carries with her, then drops cold mud where you stand."),
					EBabelForce::Spirit, EBabelEnemyBody::Humanoid, Teal * 0.6f, 50.f, 30.f, 280.f, 420.f, 2);
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("DrowningPull", "Drowning Pull"), M::Vortex, EnemyCircle(260.f), 1.2f, 6, 1, 6, D::Mystical, 0.f, 700.f, 7.f, 1.2f, 25.f, 300.f);
					A.Speed = 200.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 1.f);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("BogDrop", "Bog Drop"), M::Barrage, EnemyCircle(140.f), 0.9f, 5, 1, 4, D::Crushing, 0.f, 1000.f, 4.5f, 0.9f, 15.f, 100.f);
					A.Count = 3;
					A.Spread = 200.f;
					A.Stagger = 0.3f;
					A.LingerSeconds = 2.f;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 0.5f);
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("StoneGuardian", LOCTEXT("StoneGuardian", "Stone Guardian"),
					LOCTEXT("StoneGuardianL", "A gate-ward carved with every letter. It writes in spokes: a plus, then an X, then the ground rings."),
					EBabelForce::Spirit, EBabelEnemyBody::Totem, Teal * 0.9f, 170.f, 110.f, 200.f, 300.f, 4);
				E.bElite = true;
				E.Scale = 1.5f;
				E.Armor = 45.f;
				E.PoiseDefense = 40.f;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("GlyphCross", "Glyph Cross"), M::Cross, EnemyLane(900.f, 130.f), 1.1f, 9, 1, 8, D::Crushing, 0.f, 900.f, 5.f, 1.1f, 40.f, 400.f);
					A.Count = 4;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("GlyphSaltire", "Glyph Saltire"), M::Cross, EnemyLane(900.f, 130.f), 1.1f, 9, 1, 8, D::Crushing, 0.f, 900.f, 5.f, 1.1f, 40.f, 400.f);
					A.Count = 4;
					A.Spread = 45.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("GroundRing", "Ground Ring"), M::Nova, EnemyRing(220.f, 620.f), 1.2f, 8, 1, 6, D::Crushing, 0.f, 620.f, 7.f, 1.4f, 40.f, 450.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// =========================================================================================== NEWER DENIZENS
			{
				FBabelEnemyDef E = Enemy("KilnSapper", LOCTEXT("KilnSapper", "Kiln Sapper"),
					LOCTEXT("KilnSapperL", "Tunnellers who carry their own charges. Hurt one badly and it decides to take you with it."),
					EBabelForce::Neutral, EBabelEnemyBody::Humanoid, Mudbrick * 0.9f + FLinearColor(0.2f, 0.1f, 0.f), 30.f, 18.f, 330.f, 260.f, 1);
				E.Scale = 0.85f;
				E.Attacks.Add(Atk(LOCTEXT("PickSwing", "Pick Swing"), M::Strike, Cone(200.f, 45.f), 0.7f, 4, 1, 4, D::Physical, 0.f, 230.f, 2.4f, 0.8f));
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SatchelToss", "Satchel Toss"), M::Barrage, EnemyCircle(130.f), 0.95f, 5, 1, 6, D::Crushing, 300.f, 900.f, 4.5f, 0.9f, 20.f, 300.f);
					A.Count = 1;
					A.Spread = 0.f;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("Penitent", LOCTEXT("Penitent", "Penitent"),
					LOCTEXT("PenitentL", "It whips itself as it walks. When it finally falls, the choir around it is lifted up."),
					EBabelForce::Angelic, EBabelEnemyBody::Humanoid, EnemyGold * 0.6f, 55.f, 35.f, 280.f, 280.f, 2);
				E.Ward = 15.f;
				E.Attacks.Add(Atk(LOCTEXT("Scourge", "Scourge"), M::Strike, EnemyLane(320.f, 100.f), 0.85f, 6, 1, 6, D::Physical, 0.f, 320.f, 3.2f, 0.9f, 25.f, 280.f));
				E.Attacks.Add(Atk(LOCTEXT("PrayerOfAsh", "Prayer of Ash"), M::Nova, EnemyCircle(260.f), 1.1f, 5, 1, 6, D::Mystical, 0.f, 260.f, 5.f, 1.1f, 25.f, 300.f));
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("AshenBrander", LOCTEXT("AshenBrander", "Ashen Brander"),
					LOCTEXT("AshenBranderL", "It marks what it means to own. Everything else in the pit can smell the mark."),
					EBabelForce::Demonic, EBabelEnemyBody::Humanoid, EnemyEmber * 0.7f, 48.f, 28.f, 360.f, 230.f, 2);
				E.Stats.Dexterity = 14;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("BrandLunge", "Brand Lunge"), M::Charge, EnemyLane(440.f, 90.f), 0.75f, 5, 1, 6, D::Physical, 200.f, 480.f, 4.f, 0.9f, 20.f, 250.f);
					A.Speed = 1500.f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SearingPalm", "Searing Palm"), M::Strike, Cone(190.f, 40.f), 0.6f, 4, 1, 4, D::Mystical, 0.f, 220.f, 3.f, 0.8f, 15.f, 200.f);
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Burn, 0.5f);
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			{
				FBabelEnemyDef E = Enemy("EchoWraith", LOCTEXT("EchoWraith", "Echo Wraith"),
					LOCTEXT("EchoWraithL", "A word someone shouted at the Tower long ago. It still hasn't stopped repeating."),
					EBabelForce::Spirit, EBabelEnemyBody::Floater, Teal * 0.8f, 40.f, 25.f, 300.f, 300.f, 2);
				E.Ward = 20.f;
				E.Attacks.Add(Atk(LOCTEXT("GriefArc", "Grief Arc"), M::Strike, Cone(300.f, 50.f), 0.8f, 5, 1, 4, D::Physical, 0.f, 320.f, 3.2f, 0.9f, 20.f, 250.f));
				E.Attacks.Add(Atk(LOCTEXT("HollowToll", "Hollow Toll"), M::Nova, EnemyRing(120.f, 330.f), 0.95f, 5, 1, 6, D::Mystical, 0.f, 360.f, 4.5f, 1.0f, 20.f, 280.f));
				L.Add(E);
			}

			// ---- Strings ----
			LinkString(L, "KilnThrall", 0, 1, FollowWhen::IfClose);    // swipe, then the mould comes down if you stayed
			LinkString(L, "KilnBrute", 0, 1, FollowWhen::Always);      // leap, then the ground cracks in a ring
			LinkString(L, "ChoirLancer", 0, 1, FollowWhen::IfClose);   // the charge, then it turns and thrusts
			LinkString(L, "BrimstoneHulk", 2, 1, FollowWhen::IfClose); // molten charge into the hellfist
			LinkString(L, "ChainFiend", 0, 1, FollowWhen::IfLanded);   // the lash catches, the whirl follows
			LinkString(L, "AncestorShade", 0, 1, FollowWhen::IfMissed);// it blinked in and missed: it wails
			LinkString(L, "SlagGolem", 0, 1, FollowWhen::Always);      // a plus, then an X: step between both
			LinkString(L, "Hellhound", 0, 1, FollowWhen::IfMissed);    // lunge missed: it snaps at you
			LinkString(L, "CenserBearer", 0, 1, FollowWhen::IfClose);  // drag you in, swing the censer
			LinkString(L, "MireHag", 0, 1, FollowWhen::Always);        // pull you into the bog, drop the bog on you
			LinkString(L, "StoneGuardian", 0, 1, FollowWhen::Always);  // glyph plus, glyph X
			LinkString(L, "Penitent", 0, 1, FollowWhen::IfClose);      // the scourge, then the prayer at its feet
			LinkString(L, "AshenBrander", 0, 1, FollowWhen::IfLanded); // branded by the lunge: the palm follows
			LinkString(L, "EchoWraith", 0, 1, FollowWhen::IfClose);    // arc, then toll; both echo
			EnemyGroundZonePass(L);
			return L;
		}();
		return List;
	}

	const FBabelEnemyDef* FindEnemy(FName Id)
	{
		if (const FBabelEnemyDef* E = Enemies().FindByPredicate([Id](const FBabelEnemyDef& D) { return D.Id == Id; }))
		{
			return E;
		}
		if (const FBabelEnemyDef* B = Bosses().FindByPredicate([Id](const FBabelEnemyDef& D) { return D.Id == Id; }))
		{
			return B;
		}
		return MiniBosses().FindByPredicate([Id](const FBabelEnemyDef& D) { return D.Id == Id; });
	}

	int32 BossPhaseFor(float HealthFraction, const TArray<float>& Thresholds)
	{
		int32 Phase = 0;
		for (const float T : Thresholds)
		{
			if (HealthFraction <= T)
			{
				++Phase;
			}
		}
		return Phase;
	}

	const TArray<FBabelEnemyDef>& Bosses()
	{
		static TArray<FBabelEnemyDef> List = []()
		{
			TArray<FBabelEnemyDef> L;

			// =========================================================================================== THE ARCHITECT
			// Judge of the Summit. Measures, plans, builds and unbuilds: every attack is drawn on the floor first
			// like a blueprint, and each phase adds a new kind of geometry to read.
			{
				FBabelEnemyDef E = Enemy("Architect", LOCTEXT("Architect", "The Architect"),
					LOCTEXT("ArchitectL", "Who drew the Tower, and who decides whose tongue it speaks. It does not fight you. It corrects you."),
					EBabelForce::Neutral, EBabelEnemyBody::Floater, EnemyGold * 0.9f, 750.f, 260.f, 240.f, 420.f, 10);
				E.bBoss = true;
				E.bElite = true;
				E.Scale = 2.1f;
				E.Armor = 30.f;
				E.Ward = 30.f;
				E.PoiseDefense = 20.f;
				E.Stats.Strength = 16;
				E.Stats.Intelligence = 18;
				E.PhaseThresholds = { 0.66f, 0.33f };
				E.PhaseLines = {
					LOCTEXT("ArchitectP1", "\"A draft. Let me show you the plan.\""),
					LOCTEXT("ArchitectP2", "\"Then it all comes down, and I begin again.\"") };
				E.PhaseSummonId = "KilnThrall";
				E.PhaseSummonCount = 2;

				// ---- Phase 1: measuring ----
				{
					// A plus of lanes from the Architect: stand between the spokes.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("PlumbLines", "Plumb Lines"), M::Cross, EnemyLane(1100.f, 140.f), 1.1f, 9, 1, 8, D::Mystical, 0.f, 1100.f, 4.5f, 1.2f, 35.f, 350.f);
					A.Count = 4;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SetSquare", "Set Square"), M::Strike, Cone(360.f, 45.f), 0.8f, 10, 1, 6, D::Crushing, 0.f, 360.f, 2.6f, 1.0f, 35.f, 450.f);
					A.TrackFraction = 0.55f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Cornerstone", "Cornerstone"), M::Leap, EnemyCircle(260.f), 1.15f, 12, 1, 8, D::Crushing, 350.f, 1100.f, 6.f, 1.5f, 50.f, 550.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}

				// ---- Phase 2: building ----
				{
					// Three great beams fall: where you stand, then where you ran. Big, slow, deadly if ignored.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("ScaffoldRain", "Scaffold Fall"), M::Barrage, EnemyCircle(210.f), 1.0f, 11, 1, 8, D::Crushing, 0.f, 1400.f, 6.f, 1.2f, 45.f, 450.f);
					A.Count = 3;
					A.Spread = 300.f;
					A.Stagger = 0.35f;
					A.MinPhase = 1;
					E.Attacks.Add(A);
				}
				{
					// The plus turned to an X, wider and heavier: read which way it's drawn, then stand in a gap.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Blueprint", "Blueprint"), M::Cross, EnemyLane(1100.f, 170.f), 1.2f, 12, 1, 8, D::Mystical, 0.f, 1100.f, 7.f, 1.4f, 45.f, 450.f);
					A.Count = 4;
					A.Spread = 45.f;
					A.bHyperArmor = true;
					A.MinPhase = 1;
					E.Attacks.Add(A);
				}
				{
					// It rules a line across the arena and slides down it: sidestep the lane, punish the long recovery.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("RulersEdge", "Ruler's Edge"), M::Charge, EnemyLane(1100.f, 190.f), 1.05f, 12, 1, 8, D::Crushing, 300.f, 1100.f, 6.5f, 1.6f, 50.f, 600.f);
					A.Speed = 1900.f;
					A.bHyperArmor = true;
					A.MinPhase = 1;
					E.Attacks.Add(A);
				}

				// ---- Phase 3: unbuilding ----
				{
					// Everything falls toward it, then the floor bursts: run out before the circle fills.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Collapse", "Collapse"), M::Vortex, EnemyCircle(420.f), 1.4f, 14, 2, 6, D::Crushing, 0.f, 900.f, 9.f, 1.8f, 60.f, 650.f);
					A.Speed = 260.f;
					A.bHyperArmor = true;
					A.MinPhase = 2;
					E.Attacks.Add(A);
				}
				{
					// The floor cracks in a ring with a safe heart: get under it.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Foundations", "Foundations Give Way"), M::Nova, EnemyRing(200.f, 900.f), 1.25f, 11, 1, 8, D::Crushing, 0.f, 900.f, 7.5f, 1.5f, 45.f, 500.f);
					A.bHyperArmor = true;
					A.LingerSeconds = 2.f;
					A.MinPhase = 2;
					E.Attacks.Add(A);
				}
				{
					// It erases itself and redraws behind you: one heavy cut. Turn and dodge on the flash.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Erasure", "Erasure"), M::Blink, Cone(320.f, 60.f), 0.8f, 13, 1, 8, D::Mystical, 400.f, 1400.f, 7.f, 1.4f, 50.f, 500.f);
					A.MinPhase = 2;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			// ---- Strings: the Architect speaks in sentences ----
			LinkString(L, "Architect", 0, 4, FollowWhen::Always);   // plumb lines, then the blueprint over them
			LinkString(L, "Architect", 2, 1, FollowWhen::IfClose);  // the cornerstone lands, the set square follows
			LinkString(L, "Architect", 6, 7, FollowWhen::Always);   // collapse pulls you in, the foundations give way
			return L;
		}();
		return List;
	}

	const TArray<FBabelEnemyDef>& MiniBosses()
	{
		static TArray<FBabelEnemyDef> List = []()
		{
			TArray<FBabelEnemyDef> L;
			// Floor guardians: a boss bar, one phase turn at half health, a signature trait the bar names, a
			// small kit of heavy telegraphed moves, and trophies when they fall. Fewer, bigger, readable.

			// ============================================================================ KILNMOTHER (Kiln, neutral)
			// The furnace that fired the first bricks, walking. Armored until you break her poise once.
			{
				FBabelEnemyDef E = Enemy("Kilnmother", LOCTEXT("Kilnmother", "The Kilnmother"),
					LOCTEXT("KilnmotherL", "The first furnace, risen on legs of slag. Every brick in the Tower was born in her belly."),
					EBabelForce::Neutral, EBabelEnemyBody::Brute, Mudbrick * 1.5f, 420.f, 160.f, 220.f, 300.f, 8);
				E.bBoss = true;
				E.bElite = true;
				E.Scale = 1.7f;
				E.Armor = 25.f;
				E.PoiseDefense = 15.f;
				E.Stats.Strength = 17;
				E.PhaseThresholds = { 0.5f };
				E.PhaseLines = { LOCTEXT("KilnmotherP1", "\"Back into the fire, all of you.\"") };
				E.PhaseSummonId = "KilnThrall";
				E.PhaseSummonCount = 2;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("FurnaceDoor", "Furnace Door"), M::Strike, Cone(340.f, 75.f), 0.9f, 11, 1, 8, D::Crushing, 0.f, 340.f, 3.2f, 1.3f, 50.f, 500.f);
					A.TrackFraction = 0.5f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("SlagLeap", "Slag Leap"), M::Leap, EnemyCircle(290.f), 1.15f, 13, 1, 8, D::Crushing, 400.f, 1100.f, 7.f, 1.6f, 60.f, 600.f);
					A.bHyperArmor = true;
					A.LingerSeconds = 1.5f; // the landing burns
					E.Attacks.Add(A);
				}
				{
					// The ring of heat: get inside it or well outside it.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Bellows", "Bellows"), M::Nova, EnemyRing(210.f, 640.f), 1.2f, 9, 1, 8, D::Mystical, 0.f, 560.f, 6.5f, 1.4f, 40.f, 500.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Avalanche", "Brick Avalanche"), M::Barrage, EnemyCircle(200.f), 1.0f, 10, 1, 6, D::Crushing, 0.f, 1300.f, 7.5f, 1.2f, 40.f, 400.f);
					A.Count = 3;
					A.Spread = 280.f;
					A.Stagger = 0.35f;
					A.MinPhase = 1;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// ============================================================================ CASTELLAN (Angelic)
			// A shield of the choir that never turns its back. Get behind the plate; in its second phase it calls
			// a Halo Warden whose halo hardens it: kill the warden first.
			{
				FBabelEnemyDef E = Enemy("Castellan", LOCTEXT("Castellan", "The Castellan"),
					LOCTEXT("CastellanL", "Keeper of the angelic stair. Its shield is a door that has never once been opened."),
					EBabelForce::Angelic, EBabelEnemyBody::Humanoid, EnemyGold * 1.05f, 380.f, 180.f, 260.f, 260.f, 8);
				E.bBoss = true;
				E.bElite = true;
				E.Scale = 1.5f;
				E.Armor = 30.f;
				E.Ward = 15.f;
				E.Stats.Strength = 15;
				E.Stats.Dexterity = 14;
				E.PhaseThresholds = { 0.5f };
				E.PhaseLines = { LOCTEXT("CastellanP1", "\"Choir. Hold the line.\"") };
				E.PhaseSummonId = "HaloWarden";
				E.PhaseSummonCount = 1;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("ShieldBash", "Shield Bash"), M::Strike, Cone(260.f, 60.f), 0.65f, 8, 1, 6, D::Crushing, 0.f, 260.f, 2.6f, 1.0f, 45.f, 650.f);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Sally", "Sally Forth"), M::Charge, EnemyLane(1000.f, 170.f), 0.95f, 11, 1, 8, D::Physical, 350.f, 1000.f, 5.5f, 1.5f, 50.f, 700.f);
					A.Speed = 1800.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("FourWinds", "Four Winds"), M::Cross, EnemyLane(950.f, 150.f), 1.15f, 10, 1, 8, D::Mystical, 0.f, 950.f, 7.f, 1.4f, 40.f, 450.f);
					A.Count = 4;
					A.Spread = 45.f;
					A.bHyperArmor = true;
					A.MinPhase = 1;
					E.Attacks.Add(A);
				}
				{
					// The one parryable thing it does: a spear of light. Parry it back.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Spearlight", "Spearlight"), M::Projectile, EnemyLane(1000.f, 60.f), 0.85f, 9, 1, 6, D::Mystical, 400.f, 1300.f, 5.f, 1.0f, 30.f, 400.f);
					A.Speed = 1500.f;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// ============================================================================ CHOIRMASTER (Demonic)
			// A hollow conductor whose song drags you in. Heals on every hit it lands: don't trade with it.
			{
				FBabelEnemyDef E = Enemy("Choirmaster", LOCTEXT("Choirmaster", "The Hollow Choirmaster"),
					LOCTEXT("ChoirmasterL", "It conducts the screaming in the pits below. Its baton is a hook, and it is always hungry."),
					EBabelForce::Demonic, EBabelEnemyBody::Floater, EnemyEmber * 0.9f, 360.f, 140.f, 280.f, 380.f, 8);
				E.bBoss = true;
				E.bElite = true;
				E.Scale = 1.5f;
				E.Ward = 25.f;
				E.Stats.Intelligence = 16;
				E.PhaseThresholds = { 0.5f };
				E.PhaseLines = { LOCTEXT("ChoirmasterP1", "\"From the top. Louder.\"") };
				E.PhaseSummonId = "EmberImp";
				E.PhaseSummonCount = 2;
				{
					// The crescendo pulls you in, then bursts: dodge out on the flash.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Crescendo", "Crescendo"), M::Vortex, EnemyCircle(360.f), 1.3f, 12, 1, 8, D::Mystical, 0.f, 800.f, 8.f, 1.6f, 50.f, 550.f);
					A.Speed = 220.f;
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Baton", "Baton Hook"), M::Strike, EnemyLane(380.f, 110.f), 0.7f, 9, 1, 6, D::Physical, 0.f, 380.f, 2.8f, 1.0f, 35.f, -300.f);
					A.TrackFraction = 0.6f;
					E.Attacks.Add(A);
				}
				{
					// It vanishes mid-bar and comes in behind you on the downbeat.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Downbeat", "Downbeat"), M::Blink, Cone(320.f, 60.f), 0.8f, 11, 1, 8, D::Mystical, 300.f, 1300.f, 6.5f, 1.4f, 45.f, 450.f);
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Chorus", "Chorus of Cinders"), M::Barrage, EnemyCircle(180.f), 1.0f, 8, 1, 6, D::Mystical, 0.f, 1300.f, 7.f, 1.2f, 30.f, 300.f);
					A.Count = 3;
					A.Spread = 260.f;
					A.Stagger = 0.3f;
					A.LingerSeconds = 1.5f;
					A.MinPhase = 1;
					E.Attacks.Add(A);
				}
				L.Add(E);
			}

			// ============================================================================ ROOTMOTHER (Spirit)
			// An ancestor grown into the floor. She drifts in and out of phase: strike on her solid beat.
			{
				FBabelEnemyDef E = Enemy("Rootmother", LOCTEXT("Rootmother", "The Rootmother"),
					LOCTEXT("RootmotherL", "The oldest ancestor on the spirit stair. Half of her is still underground, remembering."),
					EBabelForce::Spirit, EBabelEnemyBody::Floater, Teal * 0.9f, 360.f, 150.f, 230.f, 420.f, 8);
				E.bBoss = true;
				E.bElite = true;
				E.Scale = 1.6f;
				E.Ward = 20.f;
				E.Stats.Intelligence = 15;
				E.Stats.Luck = 14;
				E.PhaseThresholds = { 0.5f };
				E.PhaseLines = { LOCTEXT("RootmotherP1", "\"Grow, little ones.\"") };
				E.PhaseSummonId = "RootTotem";
				E.PhaseSummonCount = 1;
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Thornring", "Thornring"), M::Nova, EnemyRing(180.f, 600.f), 1.1f, 9, 1, 8, D::Physical, 0.f, 560.f, 6.f, 1.3f, 35.f, 400.f);
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Bleed, 0.5f);
					E.Attacks.Add(A);
				}
				{
					// One slow seeking seed: dodge through it or parry it home.
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Seedling", "Seedling"), M::Projectile, EnemyLane(900.f, 40.f), 0.8f, 8, 1, 6, D::Mystical, 300.f, 1200.f, 4.5f, 0.9f, 25.f, 300.f);
					A.Speed = 700.f;
					A.HomingRate = 2.f;
					A.ProjectileRadius = 34.f;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Uproot", "Uproot"), M::Leap, EnemyCircle(270.f), 1.1f, 12, 1, 8, D::Crushing, 350.f, 1100.f, 7.f, 1.5f, 55.f, 550.f);
					A.bHyperArmor = true;
					E.Attacks.Add(A);
				}
				{
					FBabelEnemyAttackDef A = Atk(LOCTEXT("Gravefield", "Gravefield"), M::Barrage, EnemyCircle(210.f), 1.05f, 9, 1, 6, D::Mystical, 0.f, 1300.f, 7.5f, 1.2f, 35.f, 300.f);
					A.Count = 3;
					A.Spread = 290.f;
					A.Stagger = 0.35f;
					A.MinPhase = 1;
					A.Hit.OnHitStatus = FBabelStatusApplication::Make(EBabelStatus::Chill, 0.6f);
					E.Attacks.Add(A);
				}
				L.Add(E);
			}
			// ---- Strings ----
			LinkString(L, "Kilnmother", 1, 2, FollowWhen::Always);  // slag leap into the bellows
			LinkString(L, "Castellan", 1, 0, FollowWhen::IfClose);  // sally forth, shield bash
			LinkString(L, "Choirmaster", 0, 1, FollowWhen::IfClose);// the crescendo pulls, the baton hooks
			LinkString(L, "Rootmother", 2, 0, FollowWhen::Always);  // uproot, then the thorns ring out
			return L;
		}();
		return List;
	}

	FName MiniBossForFloor(int32 FloorIndex, int32 NumFloors, EBabelForce Force)
	{
		// Every other floor below the summit: floors 2, 4 and 6 of 8.
		if (FloorIndex <= 0 || FloorIndex >= NumFloors - 2 || FloorIndex % 2 == 0)
		{
			return NAME_None;
		}
		switch (Force)
		{
		case EBabelForce::Angelic: return TEXT("Castellan");
		case EBabelForce::Demonic: return TEXT("Choirmaster");
		case EBabelForce::Spirit: return TEXT("Rootmother");
		default: return TEXT("Kilnmother");
		}
	}

	TArray<FName> PoolForForce(EBabelForce Force)
	{
		TArray<FName> Pool;
		for (const FBabelEnemyDef& E : Enemies())
		{
			// Kiln enemies live everywhere; neutral floors take everything.
			if (Force == EBabelForce::Neutral || E.Force == Force || E.Force == EBabelForce::Neutral)
			{
				Pool.Add(E.Id);
			}
		}
		return Pool;
	}

	TArray<FName> RollWave(EBabelForce Force, int32 ThreatBudget, FRandomStream& Rng)
	{
		const TArray<FName> Pool = PoolForForce(Force);
		TArray<FName> Wave;
		bool bHasElite = false;
		int32 Guard = 0;
		while (ThreatBudget > 0 && Pool.Num() > 0 && ++Guard < 64)
		{
			const FBabelEnemyDef* Def = FindEnemy(Pool[Rng.RandRange(0, Pool.Num() - 1)]);
			if (!Def || Def->Threat > ThreatBudget)
			{
				// Spend the remainder on the cheapest thing in the pool.
				if (ThreatBudget < 2)
				{
					for (const FName& Id : Pool)
					{
						const FBabelEnemyDef* Cheap = FindEnemy(Id);
						if (Cheap && Cheap->Threat <= ThreatBudget)
						{
							Wave.Add(Id);
							ThreatBudget -= Cheap->Threat;
							break;
						}
					}
					break;
				}
				continue;
			}
			if (Def->bElite && (bHasElite || ThreatBudget < 4))
			{
				continue;
			}
			bHasElite |= Def->bElite;
			Wave.Add(Def->Id);
			ThreatBudget -= Def->Threat;
		}
		return Wave;
	}

	FString AffixName(EBabelEliteAffix Affix)
	{
		switch (Affix)
		{
		case EBabelEliteAffix::Molten:     return TEXT("Molten");
		case EBabelEliteAffix::Frozen:     return TEXT("Frozen");
		case EBabelEliteAffix::Vampiric:   return TEXT("Vampiric");
		case EBabelEliteAffix::Hasted:     return TEXT("Hasted");
		case EBabelEliteAffix::Shielded:   return TEXT("Shielded");
		case EBabelEliteAffix::Mortar:     return TEXT("Mortar");
		case EBabelEliteAffix::Teleporter: return TEXT("Teleporter");
		case EBabelEliteAffix::Splitter:   return TEXT("Splitter");
		case EBabelEliteAffix::Vengeful:   return TEXT("Vengeful");
		default:                           return FString();
		}
	}

	FLinearColor AffixColor(EBabelEliteAffix Affix)
	{
		switch (Affix)
		{
		case EBabelEliteAffix::Molten:     return FLinearColor(1.f, 0.4f, 0.1f);
		case EBabelEliteAffix::Frozen:     return FLinearColor(0.55f, 0.85f, 1.f);
		case EBabelEliteAffix::Vampiric:   return FLinearColor(0.85f, 0.1f, 0.2f);
		case EBabelEliteAffix::Hasted:     return FLinearColor(1.f, 1.f, 0.5f);
		case EBabelEliteAffix::Shielded:   return FLinearColor(0.7f, 0.7f, 0.8f);
		case EBabelEliteAffix::Mortar:     return FLinearColor(0.8f, 0.55f, 0.3f);
		case EBabelEliteAffix::Teleporter: return FLinearColor(0.6f, 0.4f, 1.f);
		case EBabelEliteAffix::Splitter:   return FLinearColor(0.5f, 0.9f, 0.5f);
		case EBabelEliteAffix::Vengeful:   return FLinearColor(1.f, 0.2f, 0.6f);
		default:                           return FLinearColor::White;
		}
	}

	TArray<EBabelEliteAffix> RollAffixes(bool bElite, int32 FloorIndex, FRandomStream& Rng, bool bAllowSplitter)
	{
		int32 Num = 0;
		if (bElite)
		{
			Num = FloorIndex >= 4 ? 2 : (FloorIndex >= 1 ? 1 : 0);
		}
		else if (FloorIndex >= 3 && Rng.FRand() < 0.08f + 0.02f * (FloorIndex - 3))
		{
			Num = 1; // a champion of the floor
		}

		TArray<EBabelEliteAffix> Pool;
		for (uint8 i = 1; i < static_cast<uint8>(EBabelEliteAffix::Count); ++i)
		{
			const EBabelEliteAffix A = static_cast<EBabelEliteAffix>(i);
			if (A == EBabelEliteAffix::Splitter && !bAllowSplitter)
			{
				continue;
			}
			Pool.Add(A);
		}
		TArray<EBabelEliteAffix> Out;
		while (Out.Num() < Num && Pool.Num() > 0)
		{
			const int32 Pick = Rng.RandRange(0, Pool.Num() - 1);
			Out.Add(Pool[Pick]);
			Pool.RemoveAtSwap(Pick);
		}
		return Out;
	}

	bool AffixAttack(EBabelEliteAffix Affix, FBabelEnemyAttackDef& Out)
	{
		switch (Affix)
		{
		case EBabelEliteAffix::Mortar:
			Out = Atk(LOCTEXT("AffixMortar", "Mortar"), M::Barrage, EnemyCircle(110.f), 1.0f, 5, 1, 6, D::Crushing, 250.f, 1300.f, 6.f, 0.8f, 15.f, 150.f);
			Out.Count = 3;
			Out.Spread = 200.f;
			Out.Stagger = 0.22f;
			return true;
		case EBabelEliteAffix::Teleporter:
			Out = Atk(LOCTEXT("AffixBlink", "Blink Strike"), M::Blink, Cone(220.f, 60.f), 0.6f, 5, 1, 6, D::Physical, 350.f, 1500.f, 7.f, 1.0f, 20.f, 250.f);
			return true;
		default:
			return false;
		}
	}
}

#undef LOCTEXT_NAMESPACE
