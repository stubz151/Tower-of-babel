#include "Game/BabelGameMode.h"

#include "Characters/BabelPlayerCharacter.h"
#include "Characters/BabelRivalCharacter.h"
#include "EngineUtils.h"
#include "Game/BabelArena.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "TowerOfBabel.h"
#include "UI/BabelHUD.h"

ABabelGameMode::ABabelGameMode()
{
	DefaultPawnClass = ABabelPlayerCharacter::StaticClass();
	HUDClass = ABabelHUD::StaticClass();
	RivalClass = ABabelRivalCharacter::StaticClass();
	ArenaClass = ABabelArena::StaticClass();
}

void ABabelGameMode::InitGameState()
{
	Super::InitGameState();

	// Runs before players spawn, so there is ground under them on an empty level.
	if (bSpawnArenaIfMissing && ArenaClass)
	{
		TActorIterator<ABabelArena> It(GetWorld());
		if (!It)
		{
			GetWorld()->SpawnActor<ABabelArena>(ArenaClass, FTransform::Identity);
		}
	}
}

void ABabelGameMode::RestartPlayer(AController* NewPlayer)
{
	TActorIterator<APlayerStart> It(GetWorld());
	if (!It && NewPlayer)
	{
		// Empty level with no Player Start: drop the player near the arena's south edge.
		RestartPlayerAtTransform(NewPlayer, FTransform(FRotator(0.f, 45.f, 0.f), FVector(-400.f, -400.f, 120.f)));
		return;
	}
	Super::RestartPlayer(NewPlayer);
}

void ABabelGameMode::ReportHit(const FVector& WorldLocation, const FString& Headline, const FString& Breakdown, const FLinearColor& Color)
{
	FBabelHitPopup Popup;
	Popup.WorldLocation = WorldLocation;
	Popup.Headline = Headline;
	Popup.Breakdown = Breakdown;
	Popup.Color = Color;
	Popup.Time = GetWorld()->GetTimeSeconds();
	HitPopups.Add(Popup);

	const float Now = Popup.Time;
	HitPopups.RemoveAll([this, Now](const FBabelHitPopup& P) { return Now - P.Time > PopupLifetime; });
}

void ABabelGameMode::StartPlay()
{
	Super::StartPlay();

	Banner.Reset();
	FTimerHandle SpawnTimer;
	GetWorldTimerManager().SetTimer(SpawnTimer, this, &ABabelGameMode::SpawnRivalIfMissing, 0.2f, false);
}

void ABabelGameMode::SpawnRivalIfMissing()
{
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetTeam() != 0)
		{
			return; // one was placed in the level
		}
	}

	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn || !RivalClass)
	{
		UE_LOG(LogBabel, Warning, TEXT("No player pawn yet, cannot place the rival."));
		return;
	}

	const FVector Forward = PlayerPawn->GetActorForwardVector();
	const FVector Location = PlayerPawn->GetActorLocation() + Forward * RivalSpawnDistance;
	const FRotator Rotation = (-Forward).Rotation();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	GetWorld()->SpawnActor<ABabelCharacter>(RivalClass, Location, Rotation, Params);
}

void ABabelGameMode::ReportCombat(const FString& Line)
{
	FBabelCombatLogLine Entry;
	Entry.Text = Line;
	Entry.Time = GetWorld()->GetTimeSeconds();
	CombatLog.Add(Entry);
	while (CombatLog.Num() > MaxLogLines)
	{
		CombatLog.RemoveAt(0);
	}
}

void ABabelGameMode::OnChampionDied(ABabelCharacter* Victim, ABabelCharacter* Killer)
{
	if (!Victim)
	{
		return;
	}
	const bool bPlayerDied = Victim->IsPlayerControlled();
	Banner = bPlayerDied
		? FString::Printf(TEXT("%s has fallen. Restarting..."), *Victim->GetChampionName().ToString())
		: FString::Printf(TEXT("%s wins the duel. Restarting..."), Killer ? *Killer->GetChampionName().ToString() : TEXT("Someone"));
	ReportCombat(Banner);

	GetWorldTimerManager().SetTimer(RestartTimer, this, &ABabelGameMode::RestartDuel, RestartDelay, false);
}

void ABabelGameMode::RestartDuel()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}
