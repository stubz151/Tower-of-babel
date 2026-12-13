#include "Characters/BabelRivalCharacter.h"

#include "AI/BabelAIController.h"
#include "GameFramework/CharacterMovementComponent.h"

ABabelRivalCharacter::ABabelRivalCharacter()
{
	// Which champion this rival is gets set by the game mode before BeginPlay (SpawnActorDeferred).
	// Its stats, weapon, gear and augments then come from the build component, exactly like the player's.
	ChampionId = TEXT("Silhouette");
	ChampionName = NSLOCTEXT("Babel", "Rival", "Rival Champion");
	Team = 1;

	AIControllerClass = ABabelAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Wind-ups 40% longer than the weapon's numbers, so the player can read them.
	WindupMultiplier = 1.4f;

	GetCharacterMovement()->MaxWalkSpeed = 380.f;
}
