#include "Characters/BabelRivalCharacter.h"

#include "AI/BabelAIController.h"
#include "GameFramework/CharacterMovementComponent.h"

ABabelRivalCharacter::ABabelRivalCharacter()
{
	ChampionName = NSLOCTEXT("Babel", "Rival", "Rival Champion");
	Team = 1;

	AIControllerClass = ABabelAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// A balanced duelist: quicker on its feet than Brawn, less poise.
	Stats.Strength = 12;
	Stats.Dexterity = 13;
	Stats.Intelligence = 10;
	Stats.Luck = 10;
	PhysicalResist = 0.05f;

	// Wind-ups 40% longer than the numbers below, so the player can read them.
	WindupMultiplier = 1.4f;

	GetCharacterMovement()->MaxWalkSpeed = 380.f;

	auto Make = [](const FText& Name, int32 Base, int32 Sides, EBabelDamageType Type, float Cost, float Windup, float Recovery, float Range, float Poise, float Knock)
	{
		FBabelAttack A;
		A.DisplayName = Name;
		A.BaseDamage = Base;
		A.DiceCount = 1;
		A.DiceSides = Sides;
		A.DamageType = Type;
		A.ScalingStat = EBabelStat::Strength;
		A.StaminaCost = Cost;
		A.Windup = Windup;
		A.Recovery = Recovery;
		A.Range = Range;
		A.PoiseDamage = Poise;
		A.Knockback = Knock;
		return A;
	};

	LightCombo.Reset();
	LightCombo.Add(Make(NSLOCTEXT("Babel", "RivalL1", "slashes"), 5, 4, EBabelDamageType::Physical, 20.f, 0.35f, 0.50f, 165.f, 14.f, 110.f));
	LightCombo.Add(Make(NSLOCTEXT("Babel", "RivalL2", "slashes again at"), 5, 4, EBabelDamageType::Physical, 20.f, 0.30f, 0.65f, 165.f, 18.f, 160.f));

	HeavyAttack = Make(NSLOCTEXT("Babel", "RivalHeavy", "hammers"), 9, 6, EBabelDamageType::Crushing, 32.f, 0.70f, 0.85f, 185.f, 40.f, 340.f);
	HeavyAttack.GuardDamage = 1.5f;
	HeavyAttack.bHyperArmor = true;
}
