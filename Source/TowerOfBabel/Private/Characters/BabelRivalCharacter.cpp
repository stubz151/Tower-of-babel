#include "Characters/BabelRivalCharacter.h"

#include "AI/BabelAIController.h"
#include "GameFramework/CharacterMovementComponent.h"

ABabelRivalCharacter::ABabelRivalCharacter()
{
	ChampionName = NSLOCTEXT("Babel", "Rival", "Rival Champion");
	Team = 1;

	AIControllerClass = ABabelAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	Stats.Strength = 12;
	Stats.Dexterity = 12;
	Stats.Intelligence = 10;
	Stats.Luck = 10;

	// Wind-ups 40% longer than the numbers below, so the player can read them.
	WindupMultiplier = 1.4f;

	GetCharacterMovement()->MaxWalkSpeed = 360.f;
	// AI steers with AddMovementInput, so let the controller-free orientation do the turning.
	GetCharacterMovement()->bOrientRotationToMovement = true;

	LightAttack.DisplayName = NSLOCTEXT("Babel", "RivalLight", "slashes");
	LightAttack.BaseDamage = 5;
	LightAttack.DiceCount = 1;
	LightAttack.DiceSides = 4;
	LightAttack.DamageType = EBabelDamageType::Physical;
	LightAttack.ScalingStat = EBabelStat::Strength;
	LightAttack.StaminaCost = 20.f;
	LightAttack.Windup = 0.35f;
	LightAttack.Recovery = 0.55f;
	LightAttack.Range = 165.f;

	HeavyAttack.DisplayName = NSLOCTEXT("Babel", "RivalHeavy", "hammers");
	HeavyAttack.BaseDamage = 9;
	HeavyAttack.DiceCount = 1;
	HeavyAttack.DiceSides = 6;
	HeavyAttack.DamageType = EBabelDamageType::Crushing;
	HeavyAttack.ScalingStat = EBabelStat::Strength;
	HeavyAttack.StaminaCost = 32.f;
	HeavyAttack.Windup = 0.7f;
	HeavyAttack.Recovery = 0.8f;
	HeavyAttack.Range = 185.f;
	HeavyAttack.bStaggers = true;
}
