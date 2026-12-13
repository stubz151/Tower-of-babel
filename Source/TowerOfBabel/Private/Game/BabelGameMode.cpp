#include "Game/BabelGameMode.h"

#include "AI/BabelAIController.h"
#include "Characters/BabelPlayerCharacter.h"
#include "Characters/BabelRivalCharacter.h"
#include "Data/BabelCatalog.h"
#include "EngineUtils.h"
#include "Game/BabelArena.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Progression/BabelBuildComponent.h"
#include "TimerManager.h"
#include "TowerOfBabel.h"
#include "UI/BabelHUD.h"

#define LOCTEXT_NAMESPACE "BabelGameMode"

ABabelGameMode::ABabelGameMode()
{
	DefaultPawnClass = ABabelPlayerCharacter::StaticClass();
	HUDClass = ABabelHUD::StaticClass();
	RivalClass = ABabelRivalCharacter::StaticClass();
	ArenaClass = ABabelArena::StaticClass();
	BuildDefaultFloors();
}

void ABabelGameMode::BuildDefaultFloors()
{
	auto Add = [this](const FText& Name, EBabelForce Force, const FText& Rule)
	{
		FBabelFloorDef F;
		F.Name = Name;
		F.Force = Force;
		F.Rule = Rule;
		Floors.Add(F);
	};
	Add(LOCTEXT("F1", "The Foundations"), EBabelForce::Spirit, LOCTEXT("F1R", "Ghosts of the builders reform once unless killed by a crit"));
	Add(LOCTEXT("F2", "The Kilns"), EBabelForce::Demonic, LOCTEXT("F2R", "Fire pools spread when ignored"));
	Add(LOCTEXT("F3", "The Hanging Terraces"), EBabelForce::Spirit, LOCTEXT("F3R", "Plants root anyone standing still"));
	Add(LOCTEXT("F4", "The Hall of Scribes"), EBabelForce::Angelic, LOCTEXT("F4R", "Repeating an ability costs more"));
	Add(LOCTEXT("F5", "The Confusion"), EBabelForce::Demonic, LOCTEXT("F5R", "Telegraphs scramble"));
	Add(LOCTEXT("F6", "The Stair of Stars"), EBabelForce::Angelic, LOCTEXT("F6R", "Light beams sweep the floor"));
	Add(LOCTEXT("F7", "The Unfinished Crown"), EBabelForce::Neutral, LOCTEXT("F7R", "Angels, demons and spirits fight each other"));
	Add(LOCTEXT("F8", "The Summit"), EBabelForce::Neutral, LOCTEXT("F8R", "The Architect watches the last duel"));
}

const FBabelFloorDef& ABabelGameMode::GetFloor() const
{
	static const FBabelFloorDef Empty;
	return Floors.IsValidIndex(FloorIndex) ? Floors[FloorIndex] : Empty;
}

FString ABabelGameMode::GetFloorTitle() const
{
	if (FloorIndex >= Floors.Num() - 1)
	{
		return FString::Printf(TEXT("SUMMIT: %s"), *GetFloor().Name.ToString().ToUpper());
	}
	return FString::Printf(TEXT("FLOOR %d: %s"), FloorIndex + 1, *GetFloor().Name.ToString().ToUpper());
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

void ABabelGameMode::StartPlay()
{
	Super::StartPlay();

	if (RunSeed != 0)
	{
		RunRng.Initialize(RunSeed);
	}
	else
	{
		RunRng.GenerateNewSeed();
	}

	FloorIndex = 0;
	Phase = EBabelRunPhase::Duel;

	// Give the player pawn a moment to spawn and initialize its build.
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::StartDuel, 0.3f, false);
}

ABabelCharacter* ABabelGameMode::GetPlayerChampion() const
{
	return Cast<ABabelCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void ABabelGameMode::PickRivalOrder()
{
	const ABabelCharacter* Player = GetPlayerChampion();
	const FName PlayerId = Player ? Player->GetChampionId() : FName(TEXT("Brawn"));

	RivalOrder.Reset();
	for (const FBabelChampionDef& Def : BabelCatalog::Champions())
	{
		if (Def.Id != PlayerId)
		{
			RivalOrder.Add(Def.Id);
		}
	}
	// Shuffle with the run's seed.
	for (int32 i = RivalOrder.Num() - 1; i > 0; --i)
	{
		RivalOrder.Swap(i, RunRng.RandRange(0, i));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Duels

void ABabelGameMode::StartDuel()
{
	Phase = EBabelRunPhase::Duel;
	if (RivalOrder.Num() == 0)
	{
		PickRivalOrder();
	}
	Banner = FString::Printf(TEXT("%s  -  %s"), *GetFloorTitle(), *GetFloor().Rule.ToString());

	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		Player->ResetForDuel();
		// Seraph's Vigil (2): heal 1d4 x5 after a duel is folded into the full heal here; it matters once rest events exist.
	}

	if (CurrentRival.IsValid())
	{
		CurrentRival->Destroy();
	}
	SpawnRival();

	FTimerHandle ClearBanner;
	GetWorldTimerManager().SetTimer(ClearBanner, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (Phase == EBabelRunPhase::Duel)
		{
			Banner.Reset();
		}
	}), 3.f, false);
}

void ABabelGameMode::SpawnRival()
{
	APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!PlayerPawn || !RivalClass || RivalOrder.Num() == 0)
	{
		UE_LOG(LogBabel, Warning, TEXT("Cannot place the rival yet."));
		return;
	}

	// Opposite the player, toward the arena's centre.
	const FVector PlayerLoc = PlayerPawn->GetActorLocation();
	FVector ToCenter = (-PlayerLoc).GetSafeNormal2D();
	if (ToCenter.IsNearlyZero())
	{
		ToCenter = PlayerPawn->GetActorForwardVector();
	}
	const FVector Location = PlayerLoc + ToCenter * RivalSpawnDistance + FVector(0.f, 0.f, 20.f);
	const FTransform SpawnTransform((-ToCenter).Rotation(), Location);

	const bool bSummit = FloorIndex >= Floors.Num() - 1;
	const FName ChampionId = RivalOrder[FloorIndex % RivalOrder.Num()];

	ABabelCharacter* Rival = GetWorld()->SpawnActorDeferred<ABabelCharacter>(RivalClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Rival)
	{
		return;
	}
	Rival->SetChampionId(ChampionId);
	// Wind-ups get a little sharper each floor, but stay readable.
	Rival->SetWindupMultiplier(FMath::Max(1.1f, 1.4f - 0.05f * FloorIndex));
	UGameplayStatics::FinishSpawningActor(Rival, SpawnTransform);

	// Scale the rival: a level per floor (+2 at the summit), augments from the floor's force, extra gear.
	if (UBabelBuildComponent* Build = Rival->GetBuild())
	{
		const int32 Levels = FloorIndex + (bSummit ? 2 : 0);
		for (int32 i = 0; i < Levels; ++i)
		{
			Build->GainLevel();
		}
		Build->AutoSpendStatPoints();

		const int32 NumAugments = FMath::Min(FloorIndex + (bSummit ? 2 : 0), 8);
		for (int32 i = 0; i < NumAugments; ++i)
		{
			const TArray<FName> Choices = Build->RollAugmentChoices(1, GetFloor().Force, RunRng);
			if (Choices.Num())
			{
				Build->AddAugment(Choices[0]);
			}
		}

		const int32 NumGear = FloorIndex >= 4 ? 2 : (FloorIndex >= 2 ? 1 : 0);
		for (int32 i = 0; i < NumGear; ++i)
		{
			const TArray<FName> Gear = Build->RollGearChoices(1, RunRng);
			if (Gear.Num())
			{
				Build->GiveItem(Gear[0], true);
			}
		}
	}
	Rival->ResetForDuel();

	if (ABabelAIController* AI = Cast<ABabelAIController>(Rival->GetController()))
	{
		AI->SetDifficulty(FMath::Clamp(FloorIndex / float(FMath::Max(1, Floors.Num() - 1)), 0.f, 1.f));
	}

	CurrentRival = Rival;
	ReportCombat(FString::Printf(TEXT("%s, level %d, steps forward."), *Rival->GetChampionName().ToString(),
		Rival->GetBuild() ? Rival->GetBuild()->GetLevel() : 1));
}

void ABabelGameMode::OnChampionDied(ABabelCharacter* Victim, ABabelCharacter* Killer)
{
	if (!Victim)
	{
		return;
	}

	if (Victim->IsPlayerControlled())
	{
		Phase = EBabelRunPhase::RunOver;
		Banner = FString::Printf(TEXT("%s has fallen on %s.   [1] Climb again"),
			*Victim->GetChampionName().ToString(), *GetFloor().Name.ToString());
		ReportCombat(Banner);
		return;
	}

	Victim->SetLifeSpan(4.f);
	ReportCombat(FString::Printf(TEXT("%s falls."), *Victim->GetChampionName().ToString()));
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::EndDuelWon, 1.5f, false);
}

void ABabelGameMode::EndDuelWon()
{
	if (FloorIndex >= Floors.Num() - 1)
	{
		Phase = EBabelRunPhase::Victory;
		Banner = TEXT("The Architect hears your tongue. The Tower is yours.   [1] Climb again");
		return;
	}
	BeginRewards();
}

// ---------------------------------------------------------------------------------------------------------------------
// Rewards

void ABabelGameMode::BeginRewards()
{
	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	if (!Build)
	{
		FinishRewards();
		return;
	}

	Build->GainLevel();
	RewardQueue.Reset();

	if (Build->GetUnspentStatPoints() > 0)
	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::StatPoint;
		RewardQueue.Add(Step);
	}

	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Augment;
		Step.Options = Build->RollAugmentChoices(3, GetFloor().Force, RunRng);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}

	{
		// A rival duel drops gear: pick one of two, or leave both.
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Gear;
		Step.Options = Build->RollGearChoices(2, RunRng);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}

	if (RewardQueue.Num() == 0)
	{
		FinishRewards();
		return;
	}

	Phase = EBabelRunPhase::Reward;
	Banner = FString::Printf(TEXT("Level %d!"), Build->GetLevel());
	SetPaused(true);
}

void ABabelGameMode::ChooseOption(int32 Index)
{
	if (Phase == EBabelRunPhase::RunOver || Phase == EBabelRunPhase::Victory)
	{
		if (Index == 0)
		{
			SetPaused(false);
			UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
		}
		return;
	}
	if (Phase != EBabelRunPhase::Reward || RewardQueue.Num() == 0)
	{
		return;
	}

	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	if (!Build)
	{
		return;
	}

	const FBabelRewardStep Step = RewardQueue[0];
	bool bAccepted = false;
	switch (Step.Kind)
	{
	case EBabelRewardKind::StatPoint:
		if (Index >= 0 && Index < 4)
		{
			bAccepted = Build->SpendStatPoint(static_cast<EBabelStat>(Index));
		}
		break;

	case EBabelRewardKind::Augment:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = Build->AddAugment(Step.Options[Index]);
			if (const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Step.Options[Index]))
			{
				ReportCombat(FString::Printf(TEXT("Augment: %s"), *Def->Name.ToString()));
			}
		}
		break;

	case EBabelRewardKind::Gear:
		if (Step.Options.IsValidIndex(Index))
		{
			Build->GiveItem(Step.Options[Index], true);
			bAccepted = true;
		}
		else if (Index == Step.Options.Num())
		{
			bAccepted = true; // leave it
		}
		break;
	}

	if (!bAccepted)
	{
		return;
	}

	if (Step.Kind == EBabelRewardKind::StatPoint && Build->GetUnspentStatPoints() > 0)
	{
		return; // still points to place
	}

	RewardQueue.RemoveAt(0);
	if (RewardQueue.Num() == 0)
	{
		FinishRewards();
	}
}

void ABabelGameMode::FinishRewards()
{
	SetPaused(false);
	RewardQueue.Reset();
	++FloorIndex;
	StartDuel();
}

void ABabelGameMode::SetPaused(bool bPaused)
{
	UGameplayStatics::SetGamePaused(this, bPaused);
}

// ---------------------------------------------------------------------------------------------------------------------
// Reporting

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

#undef LOCTEXT_NAMESPACE
