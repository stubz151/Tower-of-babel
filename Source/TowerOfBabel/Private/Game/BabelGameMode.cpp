#include "Game/BabelGameMode.h"
#include "Engine/World.h"
#include "Core/BabelPerf.h"
#include "Magic/BabelSpellbookComponent.h"

#include "AI/BabelAIController.h"
#include "Characters/BabelEnemyCharacter.h"
#include "Characters/BabelPlayerCharacter.h"
#include "Combat/BabelTelegraphActor.h"
#include "Data/BabelEnemyCatalog.h"
#include "Game/BabelEncounter.h"
#include "Data/BabelEconomyCatalog.h"
#include "Data/BabelLoot.h"
#include "Data/BabelConsumables.h"
#include "Data/BabelVault.h"
#include "Data/BabelAugmentTree.h"
#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelRivalCharacter.h"
#include "Data/BabelCatalog.h"
#include "UI/BabelPopupStyle.h"
#include "Data/BabelSkillCatalog.h"
#include "Data/BabelMasteries.h"
#include "EngineUtils.h"
#include "Game/BabelArena.h"
#include "Game/BabelSaveGame.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "HAL/PlatformTime.h"
#include "Progression/BabelBuildComponent.h"
#include "TimerManager.h"
#include "TowerOfBabel.h"
#include "UI/BabelHUD.h"
#include "Combat/BabelDisciplineComponent.h"
#include "Progression/BabelCrossroads.h"
#include "Data/BabelSpellcraft.h"
#include "Progression/BabelIntrinsics.h"

#define LOCTEXT_NAMESPACE "BabelGameMode"

ABabelGameMode::ABabelGameMode()
{
	DefaultPawnClass = ABabelPlayerCharacter::StaticClass();
	// Ticks only to play moments in real time (slow motion must not stretch its own beat).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	HUDClass = ABabelHUD::StaticClass();
	RivalClass = ABabelRivalCharacter::StaticClass();
	EnemyClass = ABabelEnemyCharacter::StaticClass();
	ArenaClass = ABabelArena::StaticClass();
	BuildDefaultFloors();
}

void ABabelGameMode::BuildDefaultFloors()
{
	auto Add = [this](const FText& Name, EBabelForce Force, const FText& Rule, EBabelFloorRule RuleId)
	{
		FBabelFloorDef F;
		F.Name = Name;
		F.Force = Force;
		F.Rule = Rule;
		F.RuleId = RuleId;
		Floors.Add(F);
	};
	Add(LOCTEXT("F1", "The Foundations"), EBabelForce::Spirit, LOCTEXT("F1R", "The dead reform once, unless the killing blow is a crit"), EBabelFloorRule::Reform);
	Add(LOCTEXT("F2", "The Kilns"), EBabelForce::Demonic, LOCTEXT("F2R", "Fire pools rise and spread when left alone"), EBabelFloorRule::EmberPools);
	Add(LOCTEXT("F3", "The Hanging Terraces"), EBabelForce::Spirit, LOCTEXT("F3R", "Vines root anyone standing still"), EBabelFloorRule::Roots);
	Add(LOCTEXT("F4", "The Hall of Scribes"), EBabelForce::Angelic, LOCTEXT("F4R", "Repeating an ability costs more"), EBabelFloorRule::RepeatTax);
	Add(LOCTEXT("F5", "The Confusion"), EBabelForce::Demonic, LOCTEXT("F5R", "Telegraph colours lie: trust the sound"), EBabelFloorRule::Scramble);
	Add(LOCTEXT("F6", "The Stair of Stars"), EBabelForce::Angelic, LOCTEXT("F6R", "Light beams sweep the floor"), EBabelFloorRule::Beams);
	Add(LOCTEXT("F7", "The Unfinished Crown"), EBabelForce::Neutral, LOCTEXT("F7R", "Angels, demons and spirits fight each other"), EBabelFloorRule::ForcesWar);
	Add(LOCTEXT("F8", "The Summit"), EBabelForce::Neutral, LOCTEXT("F8R", "The Architect speaks decrees that bind both duelists"), EBabelFloorRule::Decrees);
}

const FBabelFloorDef& ABabelGameMode::GetFloor() const
{
	static const FBabelFloorDef Empty;
	return Floors.IsValidIndex(FloorIndex) ? Floors[FloorIndex] : Empty;
}

FString ABabelGameMode::GetFloorTitle() const
{
	if (Slice.bEnabled)
	{
		return GetFloor().Name.ToString().ToUpper();
	}
	if (IsSummitFloor())
	{
		return FString::Printf(TEXT("SUMMIT: %s"), *GetFloor().Name.ToString().ToUpper());
	}
	return FString::Printf(TEXT("FLOOR %d: %s"), FloorIndex + 1, *GetFloor().Name.ToString().ToUpper());
}

void ABabelGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// "?Champion=Fizz" picks who climbs (champion select and "climb again" reopen the level with it).
	const FString Champion = UGameplayStatics::ParseOption(Options, TEXT("Champion"));
	if (!Champion.IsEmpty() && BabelCatalog::FindChampion(FName(*Champion)))
	{
		SelectedChampion = FName(*Champion);
	}
	// The vertical slice is the default demo; "?Full=1" plays the whole climb, "?Slice=1" forces the slice.
	if (UGameplayStatics::HasOption(Options, TEXT("Full")))
	{
		Slice.bEnabled = false;
	}
	if (UGameplayStatics::HasOption(Options, TEXT("Slice")))
	{
		Slice.bEnabled = true;
	}
	if (Slice.bEnabled)
	{
		if (SelectedChampion.IsNone() && BabelCatalog::FindChampion(Slice.Champion))
		{
			SelectedChampion = Slice.Champion; // straight into the fight: no champion select in the slice
		}
		if (Floors.IsValidIndex(Slice.FloorIndex))
		{
			const FBabelFloorDef Kept = Floors[Slice.FloorIndex];
			Floors.Reset();
			Floors.Add(Kept);
		}
		Coach.bEnabled = Slice.bCoach;
	}
	const FString Seed = UGameplayStatics::ParseOption(Options, TEXT("Seed"));
	if (!Seed.IsEmpty())
	{
		RunSeed = FCString::Atoi(*Seed);
	}
}

APawn* ABabelGameMode::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
	UClass* PawnClass = GetDefaultPawnClassForController(NewPlayer);
	if (!PawnClass || !PawnClass->IsChildOf(ABabelCharacter::StaticClass()) || SelectedChampion.IsNone())
	{
		return Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, SpawnTransform);
	}
	// Deferred, so the champion id is set before BeginPlay builds the champion.
	ABabelCharacter* Champion = GetWorld()->SpawnActorDeferred<ABabelCharacter>(PawnClass, SpawnTransform, nullptr, GetInstigator(),
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Champion)
	{
		return nullptr;
	}
	Champion->SetChampionId(SelectedChampion);
	Champion->FinishSpawning(SpawnTransform);
	return Champion;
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
	GetWorldTimerManager().SetTimer(CoachTimer, this, &ABabelGameMode::TickCoach, 0.25f, true);
	BabelPerf::ApplyStartupPreset(GetWorld());

	if (UBabelAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBabelAudioSubsystem>())
	{
		Audio->SetSoundSet(SoundSet);
	}

	if (RunSeed != 0)
	{
		RunRng.Initialize(RunSeed);
	}
	else
	{
		RunRng.GenerateNewSeed();
	}

	FloorIndex = 0;
	SaveData = UBabelSaveGame::LoadOrCreate();
	bRunRecorded = false;
	if (bChampionSelect && SelectedChampion.IsNone())
	{
		Phase = EBabelRunPhase::ChampionSelect;
		ChampionSelectIndex = 0;
		Banner = TEXT("CHOOSE WHO CLIMBS");
		return;
	}
	BeginClimb();
}

void ABabelGameMode::BeginClimb()
{
	Phase = EBabelRunPhase::Encounter;
	bClimbStarted = true;
	RunStats = FBabelRunStats();
	RunStats.StartRealTime = static_cast<float>(FPlatformTime::Seconds());
	// Give the player pawn a moment to spawn and initialize its build.
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::StartFloor, 0.3f, false);
}

void ABabelGameMode::OpenClimb(FName Champion, bool bFullTower)
{
	SetPaused(false);
	bPauseMenuOpen = false;
	UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	TArray<FString> Parts;
	if (!Champion.IsNone())
	{
		Parts.Add(FString::Printf(TEXT("Champion=%s"), *Champion.ToString()));
	}
	if (bFullTower || !Slice.bEnabled)
	{
		Parts.Add(TEXT("Full")); // stay in (or move up to) the whole climb across the reload
	}
	const FString Options = FString::Join(Parts, TEXT("?"));
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)), true, Options);
}

void ABabelGameMode::TogglePauseMenu()
{
	if (Phase == EBabelRunPhase::ChampionSelect || Phase == EBabelRunPhase::RunOver || Phase == EBabelRunPhase::Victory)
	{
		return;
	}
	bPauseMenuOpen = !bPauseMenuOpen;
	SetPaused(bPauseMenuOpen);
}

void ABabelGameMode::ChoosePauseOption(int32 Index)
{
	if (!bPauseMenuOpen)
	{
		return;
	}
	const ABabelCharacter* Player = GetPlayerChampion();
	switch (Index)
	{
	case 0:
		TogglePauseMenu();
		break;
	case 1:
		OpenClimb(Player ? Player->GetChampionId() : SelectedChampion);
		break;
	case 2:
		OpenClimb(NAME_None);
		break;
	case 3:
		UKismetSystemLibrary::QuitGame(this, UGameplayStatics::GetPlayerController(this, 0), EQuitPreference::Quit, false);
		break;
	default:
		break;
	}
}

float ABabelGameMode::GetRunSeconds() const
{
	return bClimbStarted ? static_cast<float>(FPlatformTime::Seconds()) - RunStats.StartRealTime : 0.f;
}

void ABabelGameMode::RecordHit(const ABabelCharacter* Attacker, const ABabelCharacter* Victim, int32 Damage, EBabelHitOutcome Outcome, bool bCrit)
{
	const ABabelCharacter* Player = GetPlayerChampion();
	if (!Player || Phase == EBabelRunPhase::ChampionSelect)
	{
		return;
	}
	if (Attacker == Player)
	{
		RunStats.DamageDealt += FMath::Max(0, Damage);
		RunStats.BiggestHit = FMath::Max(RunStats.BiggestHit, Damage);
		RunStats.Crits += bCrit ? 1 : 0;
		RunStats.Ripostes += Outcome == EBabelHitOutcome::Riposte ? 1 : 0;
		if (bCrit && Damage >= 20)
		{
			Bark(EBabelBark::BigCrit);
		}
	}
	else if (Victim == Player)
	{
		if (Outcome == EBabelHitOutcome::Parried)
		{
			++RunStats.Parries;
		}
		else
		{
			RunStats.DamageTaken += FMath::Max(0, Damage);
			if (!Player->IsDead() && Player->GetHealth() < Player->GetMaxHealth() * 0.3f)
			{
				Bark(EBabelBark::LowHealth);
			}
		}
	}
}

void ABabelGameMode::RecordPlayerEvent(const ABabelCharacter* Who, EBabelRunEvent Event)
{
	if (!Who || Who != GetPlayerChampion())
	{
		return;
	}
	switch (Event)
	{
	case EBabelRunEvent::PerfectDodge: ++RunStats.PerfectDodges; Bark(EBabelBark::PerfectDodge); break;
	case EBabelRunEvent::DashStrike: ++RunStats.DashStrikes; break;
	case EBabelRunEvent::Borrowed: ++RunStats.MovesBorrowed; break;
	case EBabelRunEvent::Ultimate: ++RunStats.Ultimates; break;
	default: break;
	}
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
	if (Slice.bEnabled && BabelCatalog::FindChampion(Slice.Rival) && Slice.Rival != PlayerId)
	{
		RivalOrder.Add(Slice.Rival);
		return;
	}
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
// Encounters: the floor's denizens come in waves, then the rival steps forward

void ABabelGameMode::StartFloor()
{
	AttackTokens.Reset();
	AliveEnemies.Reset();
	PendingSpawns = 0;
	PendingIds.Reset();
	WaveReserve.Reset();
	WaveIndex = 0;
	FloorEarnings = 0;
	CurrentFloorMods = NextFloorMods;
	NextFloorMods = FBabelFloorMods();
	CurrentPath = NextPath;
	NextPath = NAME_None;
	bGuardianDone = false;
	bMiniBossFight = false;
	StartFloorRule();

	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		Player->ResetForDuel(true);
		if (CurrentFloorMods.StartHealth < 1.f)
		{
			// The altar's curse: you climb this floor already bleeding.
			const int32 Loss = FMath::RoundToInt(Player->GetMaxHealth() * (1.f - FMath::Clamp(CurrentFloorMods.StartHealth, 0.1f, 1.f)));
			Player->ApplyDirectDamage(Loss, nullptr, TEXT("CURSED"), FLinearColor(0.6f, 0.2f, 0.8f));
		}
	}

	const bool bSummit = IsSummitFloor();
	if (bSummit || !EnemyClass)
	{
		NumWaves = 0;
		StartDuel();
		return;
	}

	Bark(EBabelBark::FloorStart);
	Phase = EBabelRunPhase::Encounter;
	NumWaves = Slice.bEnabled ? Slice.Waves : FMath::Max(1, WavesPerFloor + (FloorIndex >= 4 ? 1 : 0) + CurrentFloorMods.ExtraWaves);
	ReportCombat(FString::Printf(TEXT("%s. %d waves, then a rival."), *GetFloorTitle(), NumWaves));
	if (bMoments)
	{
		// The title card carries the floor's name and rule; the first wave waits for the camera to settle.
		Banner.Reset();
		PlayMoment(EBabelMoment::FloorIntro, GetFloorTitle(), GetFloor().Rule.ToString());
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnWave, 2.8f, false);
	}
	else
	{
		Banner = FString::Printf(TEXT("%s  -  %s"), *GetFloorTitle(), *GetFloor().Rule.ToString());
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnWave, 1.5f, false);
	}
}

FVector ABabelGameMode::PickSpawnPoint()
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	FVector Best = FVector(600.f, 0.f, 0.f);
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const float Angle = RunRng.FRandRange(0.f, 2.f * PI);
		const float Radius = RunRng.FRandRange(400.f, 1050.f);
		const FVector P(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
		Best = P;
		// Never on top of the player, never on top of another spawn.
		if (FVector::Dist2D(P, PlayerLoc) < 450.f)
		{
			continue;
		}
		bool bCrowded = false;
		for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
		{
			if (E.IsValid() && FVector::Dist2D(E->GetActorLocation(), P) < 200.f)
			{
				bCrowded = true;
				break;
			}
		}
		if (!bCrowded)
		{
			break;
		}
	}
	return Best;
}

void ABabelGameMode::SpawnWave()
{
	if (Phase != EBabelRunPhase::Encounter)
	{
		return;
	}
	const int32 Budget = BaseWaveThreat + FloorIndex + WaveIndex;
	// The slice plays its hand-built lessons; everything else plans by threat budget.
	WaveReserve = Slice.AuthoredWave(WaveIndex);
	if (WaveReserve.Num() == 0)
	{
		WaveReserve = BabelEncounter::PlanWave(GetFloor().Force, Budget, RunRng);
		Slice.FilterWave(WaveReserve, RunRng);
	}

	Banner = FString::Printf(TEXT("WAVE %d / %d"), WaveIndex + 1, NumWaves);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::WaveStart, FVector::ZeroVector, 1.f);
	FTimerHandle ClearBanner;
	GetWorldTimerManager().SetTimer(ClearBanner, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (Phase == EBabelRunPhase::Encounter)
		{
			Banner.Reset();
		}
	}), 2.f, false);

	if (WaveReserve.Num() == 0)
	{
		OnEnemyDied(nullptr);
		return;
	}

	// The opening group: a couple of bodies that fit the field, rippling in. The rest wait in reserve.
	const int32 Cap = FMath::Max(1, FMath::RoundToInt(BabelEncounter::FieldThreatCap(FloorIndex) * FieldThreatScale));
	const int32 Opening = BabelEncounter::OpeningGroupSize(FloorIndex);
	for (int32 n = 0; n < Opening; ++n)
	{
		const int32 Index = BabelEncounter::PickNextReinforcement(WaveReserve, GetFieldRoles(), GetFieldThreat(), Cap);
		if (Index == INDEX_NONE)
		{
			break;
		}
		const FName Id = WaveReserve[Index];
		WaveReserve.RemoveAt(Index);
		const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
		const EBabelEnemyRole Role = Def ? BabelEncounter::RoleOf(*Def) : EBabelEnemyRole::Brute;
		PendingIds.Add(Id);
		QueueSpawn(Id, PickSpawnPointForRole(Role), SpawnWarningTime + n * 0.6f, false);
	}
	NextReinforceTime = GetWorld()->GetTimeSeconds() + SpawnWarningTime + BabelEncounter::ReinforceInterval(FloorIndex);
	GetWorldTimerManager().SetTimer(DirectorTimer, this, &ABabelGameMode::TickDirector, 0.5f, true);
}

void ABabelGameMode::TickDirector()
{
	SCOPE_CYCLE_COUNTER(STAT_BabelDirector);
	TRACE_CPUPROFILER_EVENT_SCOPE(STAT_BabelDirector);
	if (Phase != EBabelRunPhase::Encounter || WaveReserve.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(DirectorTimer);
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	// The last one or two on the field: don't leave the player waiting on an empty arena.
	const bool bThin = GetEnemiesOnField() <= 1;
	if (Now < NextReinforceTime && !bThin)
	{
		return;
	}
	const int32 Cap = FMath::Max(1, FMath::RoundToInt(BabelEncounter::FieldThreatCap(FloorIndex) * FieldThreatScale));
	const int32 Index = BabelEncounter::PickNextReinforcement(WaveReserve, GetFieldRoles(), GetFieldThreat(), Cap);
	if (Index != INDEX_NONE)
	{
		SendReinforcement(Index);
		NextReinforceTime = Now + BabelEncounter::ReinforceInterval(FloorIndex);
	}
}

void ABabelGameMode::SendReinforcement(int32 Index)
{
	if (!WaveReserve.IsValidIndex(Index))
	{
		return;
	}
	const FName Id = WaveReserve[Index];
	WaveReserve.RemoveAt(Index);
	const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id);
	const EBabelEnemyRole Role = Def ? BabelEncounter::RoleOf(*Def) : EBabelEnemyRole::Brute;
	PendingIds.Add(Id);
	QueueSpawn(Id, PickSpawnPointForRole(Role), SpawnWarningTime, false);
	if (Def && Def->bElite)
	{
		ReportCombat(FString::Printf(TEXT("%s joins the fight."), *Def->Name.ToString()));
	}
}

TArray<EBabelEnemyRole> ABabelGameMode::GetFieldRoles() const
{
	TArray<EBabelEnemyRole> Roles;
	auto AddId = [&Roles](FName Id)
	{
		if (const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id))
		{
			Roles.Add(BabelEncounter::RoleOf(*Def));
		}
	};
	for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
	{
		if (E.IsValid() && !E->IsDead() && !E->IsSummoned())
		{
			AddId(E->GetEnemyId());
		}
	}
	for (const FName& Id : PendingIds)
	{
		AddId(Id);
	}
	return Roles;
}

int32 ABabelGameMode::GetFieldThreat() const
{
	int32 Threat = 0;
	int32 SummonCount = 0;
	for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
	{
		if (!E.IsValid() || E->IsDead())
		{
			continue;
		}
		if (E->IsSummoned())
		{
			++SummonCount;
			continue;
		}
		if (const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(E->GetEnemyId()))
		{
			Threat += Def->Threat;
		}
	}
	for (const FName& Id : PendingIds)
	{
		if (const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Id))
		{
			Threat += Def->Threat;
		}
	}
	return Threat + (SummonCount + 1) / 2;
}

int32 ABabelGameMode::GetEnemiesOnField() const
{
	int32 Count = PendingSpawns;
	for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
	{
		if (E.IsValid() && !E->IsDead())
		{
			++Count;
		}
	}
	return Count;
}

float ABabelGameMode::GetCombatIntensity() const
{
	const ABabelCharacter* Player = GetPlayerChampion();
	const float HealthFrac = Player ? Player->GetHealth() / FMath::Max(1.f, Player->GetMaxHealth()) : 1.f;
	const int32 Cap = FMath::Max(1, FMath::RoundToInt(BabelEncounter::FieldThreatCap(FloorIndex) * FieldThreatScale));
	return BabelAudio::CombatIntensity(Phase == EBabelRunPhase::Encounter, Phase == EBabelRunPhase::Duel && CurrentRival.IsValid(),
		GetFieldThreat(), Cap, HealthFrac);
}

FVector ABabelGameMode::PickSpawnPointForRole(EBabelEnemyRole Role)
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	const FVector2D Band = BabelEncounter::SpawnDistanceBand(Role);
	const float Limit = 1150.f; // inside the arena walls
	for (int32 Try = 0; Try < 16; ++Try)
	{
		const float Angle = RunRng.FRandRange(0.f, 2.f * PI);
		const float Radius = RunRng.FRandRange(Band.X, Band.Y);
		const FVector P(PlayerLoc.X + FMath::Cos(Angle) * Radius, PlayerLoc.Y + FMath::Sin(Angle) * Radius, 0.f);
		if (FMath::Abs(P.X) > Limit || FMath::Abs(P.Y) > Limit)
		{
			continue;
		}
		bool bCrowded = false;
		for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
		{
			if (E.IsValid() && FVector::Dist2D(E->GetActorLocation(), P) < 220.f)
			{
				bCrowded = true;
				break;
			}
		}
		if (!bCrowded)
		{
			return P;
		}
	}
	return PickSpawnPoint();
}

void ABabelGameMode::QueueSpawn(FName EnemyId, FVector Location, float Delay, bool bSummoned)
{
	++PendingSpawns;
	// A violet circle warns where it will rise.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (ABabelTelegraphActor* Marker = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), Location + FVector(0.f, 0.f, 2.f), FRotator::ZeroRotator, Params))
	{
		FBabelShapeParams Shape;
		Shape.Shape = EBabelTelegraphShape::Circle;
		Shape.Radius = 90.f;
		Marker->Setup(Shape, Delay, FBabelAttack(), nullptr, -1, EBabelTelegraphStyle::Spawn);
	}
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::SpawnRise, Location, 0.8f);
	FTimerHandle SpawnTimer;
	GetWorldTimerManager().SetTimer(SpawnTimer, FTimerDelegate::CreateWeakLambda(this, [this, EnemyId, Location, bSummoned]()
	{
		SpawnEnemyAt(EnemyId, Location, bSummoned);
	}), FMath::Max(0.05f, Delay), false);
}

bool ABabelGameMode::SummonEnemy(FName EnemyId, FVector Location, float Delay)
{
	if (Phase != EBabelRunPhase::Encounter || !BabelEnemyCatalog::FindEnemy(EnemyId) || GetEnemiesOnField() >= MaxAliveEnemies)
	{
		return false;
	}
	QueueSpawn(EnemyId, Location, Delay + SpawnWarningTime * 0.6f, true);
	return true;
}

void ABabelGameMode::SpawnEnemyAt(FName EnemyId, FVector Location, bool bSummoned)
{
	PendingSpawns = FMath::Max(0, PendingSpawns - 1);
	if (!bSummoned)
	{
		PendingIds.RemoveSingle(EnemyId);
	}
	if (Phase != EBabelRunPhase::Encounter || !EnemyClass)
	{
		return;
	}

	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector Face = PlayerPawn ? (PlayerPawn->GetActorLocation() - Location).GetSafeNormal2D() : FVector::ForwardVector;
	const FTransform Xf(Face.Rotation(), Location + FVector(0.f, 0.f, 100.f));

	ABabelEnemyCharacter* Enemy = GetWorld()->SpawnActorDeferred<ABabelEnemyCharacter>(EnemyClass, Xf, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return;
	}
	Enemy->SetEnemyId(EnemyId);
	Enemy->SetSummoned(bSummoned);
	const FBabelEnemyDef* SpawnDef = BabelEnemyCatalog::FindEnemy(EnemyId);
	const bool bIsBoss = SpawnDef && SpawnDef->bBoss;
	if (!bSummoned && !bIsBoss)
	{
		Enemy->SetAffixes(BabelEnemyCatalog::RollAffixes(SpawnDef && SpawnDef->bElite, FloorIndex, RunRng));
	}
	// Each floor: +15% health and +1 damage every two floors. Bosses are tuned at their catalog health.
	Enemy->SetFloorScale(bIsBoss ? 1.f : 1.f + 0.15f * FloorIndex, FloorIndex / 2);
	UGameplayStatics::FinishSpawningActor(Enemy, Xf);
	if (GetFloorRule() == EBabelFloorRule::ForcesWar)
	{
		// Each force on its own side: their slams and volleys catch each other too.
		if (const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(EnemyId))
		{
			Enemy->SetTeam(2 + static_cast<int32>(Def->Force));
		}
	}
	AliveEnemies.Add(Enemy);
	if (bIsBoss)
	{
		Boss = Enemy;
	}
}

int32 ABabelGameMode::GetEnemiesRemaining() const
{
	return GetEnemiesOnField() + WaveReserve.Num();
}

void ABabelGameMode::OnEnemyDied(ABabelEnemyCharacter* Enemy)
{
	if (Enemy)
	{
		ReleaseAttackToken(Enemy);
		Enemy->SetLifeSpan(3.f);
		if (!Enemy->IsSummoned())
		{
			++RunStats.Kills;
			RunStats.EliteKills += Enemy->IsElite() ? 1 : 0;
			NoteKillForCallout(Enemy->GetActorLocation());
			if (!Enemy->IsBoss())
			{
				Bark(Enemy->IsElite() ? EBabelBark::EliteKill : EBabelBark::Kill);
			}
		}
		if (ABabelCharacter* Player = GetPlayerChampion())
		{
			if (UBabelBuildComponent* Build = Player->GetBuild())
			{
				const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(Enemy->GetEnemyId());
				const int32 Bounty = BabelEconomy::KillBounty(Def ? Def->Threat : 1, Enemy->IsElite(), Enemy->IsSummoned(),
					Build->GetKillStreak(), Build->SumAugment(EBabelAugmentEffect::Bounty), Build->GetGoldFindPct());
				PayPlayer(Bounty, FString(), false);
				// Elites sometimes leave a bottle behind: straight onto the belt if there's room.
				if (Enemy->IsElite() && !Enemy->IsSummoned())
				{
					const FName Drop = BabelConsumables::RollEliteDrop(FloorIndex, RunRng);
					if (const FBabelConsumableDef* DropDef = BabelConsumables::Find(Drop))
					{
						if (Build->AddConsumable(Drop))
						{
							ReportHit(Enemy->GetActorLocation() + FVector(0.f, 0.f, 180.f), DropDef->Name.ToString().ToUpper(), TEXT("on your belt"),
								FLinearColor(0.6f, 0.9f, 0.6f));
						}
						else
						{
							ReportCombat(FString::Printf(TEXT("The elite dropped %s, but your belt is full."), *DropDef->Name.ToString()));
						}
					}
				}
						ReportHit(Enemy->GetActorLocation() + FVector(0.f, 0.f, 140.f), FString::Printf(TEXT("+%d gold"), Bounty),
					Build->GetKillStreak() >= 3 ? FString::Printf(TEXT("streak %d"), Build->GetKillStreak()) : FString(), FLinearColor(1.f, 0.8f, 0.25f));
			}
		}
		ReportCombat(FString::Printf(TEXT("%s is destroyed."), *Enemy->GetChampionName().ToString()));
	}
	AliveEnemies.RemoveAll([](const TWeakObjectPtr<ABabelEnemyCharacter>& E) { return !E.IsValid() || E->IsDead(); });

	if (Phase != EBabelRunPhase::Encounter)
	{
		return;
	}
	if (bBossFight)
	{
		if (Enemy && Enemy->IsBoss())
		{
			bBossBeaten = true;
			bBossFight = false;
			// Its works crumble with it.
			for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
			{
				if (E.IsValid() && !E->IsDead())
				{
					E->SetLifeSpan(0.6f);
					E->SetActorHiddenInGame(true);
				}
			}
			AliveEnemies.Reset();
			TriggerSlowMo(0.25f, 1.2f);
			Banner = TEXT("THE ARCHITECT FALLS.");
			GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::WinRun, 2.5f, false);
		}
		return; // a boss fight has no waves to count
	}
	if (bMiniBossFight)
	{
		if (Enemy && Enemy->GetEnemyId() == MiniBossId)
		{
			bMiniBossFight = false;
			// Its summons go with it; the floor is yours.
			for (const TWeakObjectPtr<ABabelEnemyCharacter>& E : AliveEnemies)
			{
				if (E.IsValid() && !E->IsDead())
				{
					E->SetLifeSpan(0.6f);
					E->SetActorHiddenInGame(true);
				}
			}
			AliveEnemies.Reset();
			Boss.Reset();
			TriggerSlowMo(0.3f, 0.9f);
			Banner = FString::Printf(TEXT("%s FALLS"), *Enemy->GetChampionName().ToString().ToUpper());
			PayPlayer(60 + 20 * FloorIndex, TEXT("Guardian bounty"), true);
			if (ABabelCharacter* Player = GetPlayerChampion())
			{
				Player->Heal(Player->GetMaxHealth() * 0.3f);
			}
			PendingTrophyFrom = MiniBossId;
			Bark(EBabelBark::EliteKill);
			GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::BeginSkillShrine, 2.2f, false);
		}
		return; // its adds don't count as a wave
	}
	if (GetEnemiesRemaining() > 0)
	{
		if (WaveReserve.Num() > 0 && GetEnemiesOnField() == 0)
		{
			TickDirector(); // nothing left on the field: the next one comes now
		}
		return;
	}

	GetWorldTimerManager().ClearTimer(DirectorTimer);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::WaveClear, FVector::ZeroVector, 1.f);
	PayPlayer(BabelEconomy::WaveBounty(FloorIndex, 0.f), TEXT("Wave cleared"), true);
	if (WaveIndex + 1 < NumWaves)
	{
		++WaveIndex;
		Banner = TEXT("WAVE CLEARED");
		PlayMoment(EBabelMoment::WaveClear, Banner, FString::Printf(TEXT("%d of %d"), WaveIndex, NumWaves), Enemy);
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnWave, WaveBreather, false);
		return;
	}

	// Floor cleared: a breather, then the rival.
	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		Player->Heal(Player->GetMaxHealth() * WaveClearHealFraction);
	}
	// Floors 2, 4 and 6: the stair has a guardian.
	const FName Guardian = Slice.bEnabled ? NAME_None : BabelEnemyCatalog::MiniBossForFloor(FloorIndex, Floors.Num(), GetFloor().Force);
	if (!Guardian.IsNone() && !bGuardianDone)
	{
		bGuardianDone = true;
		Banner = TEXT("SOMETHING GUARDS THE STAIR.");
		GetWorldTimerManager().SetTimer(PhaseTimer, FTimerDelegate::CreateWeakLambda(this, [this, Guardian]() { BeginMiniBoss(Guardian); }), 1.8f, false);
		return;
	}
	Banner = TEXT("THE FLOOR FALLS SILENT.");
	PlayMoment(EBabelMoment::WaveClear, TEXT("THE FLOOR FALLS SILENT"), TEXT("the rival is coming"), Enemy);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::BeginSkillShrine, 1.6f, false);
}

void ABabelGameMode::BeginMiniBoss(FName GuardianId)
{
	const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(GuardianId);
	if (!Def || Phase != EBabelRunPhase::Encounter)
	{
		BeginSkillShrine();
		return;
	}
	MiniBossId = GuardianId;
	bMiniBossFight = true;
	AttackTokens.Reset();
	Banner = FString::Printf(TEXT("%s"), *Def->Name.ToString().ToUpper());
	ReportCombat(FString::Printf(TEXT("%s: %s"), *Def->Name.ToString(), *Def->Lore.ToString()));
	if (UBabelAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBabelAudioSubsystem>())
	{
		Audio->DuckMusic(0.7f, 2.f);
	}
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::BossRoar, FVector::ZeroVector, 0.9f);
	GetWorldTimerManager().SetTimer(BarkTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Bark(EBabelBark::BossMeet); }), 2.5f, false);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnMiniBoss, 1.2f, false);
}

void ABabelGameMode::SpawnMiniBoss()
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	FVector Away = -PlayerLoc.GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = FVector::ForwardVector;
	}
	QueueSpawn(MiniBossId, Away * 550.f, 1.5f, false);
}

bool ABabelGameMode::RequestAttackToken(AActor* Attacker, bool bPriority)
{
	AttackTokens.RemoveAll([](const TWeakObjectPtr<AActor>& A)
	{
		const ABabelCharacter* C = Cast<ABabelCharacter>(A.Get());
		return !C || C->IsDead();
	});
	if (AttackTokens.Contains(Attacker))
	{
		return true;
	}
	const int32 Limit = MaxAttackTokens + (FloorIndex >= 4 ? 1 : 0);
	if (bPriority || AttackTokens.Num() < Limit)
	{
		AttackTokens.Add(Attacker);
		return true;
	}
	return false;
}

void ABabelGameMode::ReleaseAttackToken(AActor* Attacker)
{
	AttackTokens.Remove(Attacker);
}

void ABabelGameMode::TriggerSlowMo(float Dilation, float RealSeconds)
{
	UGameplayStatics::SetGlobalTimeDilation(this, Dilation);
	// Timers run on dilated time, so scale the wait to get real seconds.
	GetWorldTimerManager().SetTimer(SlowMoTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}), FMath::Max(0.01f, RealSeconds * Dilation), false);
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
	GetWorldTimerManager().SetTimer(BarkTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Bark(EBabelBark::RivalMeet); }), 1.2f, false);
	Banner = FString::Printf(TEXT("%s  -  %s"), *GetFloorTitle(), *GetFloor().Rule.ToString());

	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		// Health carries over from the waves; stamina, poise and once-per-duel effects refresh.
		Player->ResetForDuel(false);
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

	const bool bSummit = IsSummitFloor();
	// The last champion to beat you waits at the Summit, and remembers how.
	const FName PlayerId = GetPlayerChampion() ? GetPlayerChampion()->GetChampionId() : NAME_None;
	const FName Conqueror = SaveData ? SaveData->GetConqueror() : NAME_None;
	const bool bConquerorRival = bSummit && !Conqueror.IsNone() && Conqueror != PlayerId && BabelCatalog::FindChampion(Conqueror) != nullptr;
	const FName ChampionId = bConquerorRival ? Conqueror : RivalOrder[FloorIndex % RivalOrder.Num()];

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
		const int32 Levels = FloorIndex + (bSummit ? 2 : 0) + (bConquerorRival ? 1 : 0) + CurrentFloorMods.RivalLevels + (Slice.bEnabled ? Slice.RivalLevels : 0);
		for (int32 i = 0; i < Levels; ++i)
		{
			Build->GainLevel();
		}
		Build->AutoSpendStatPoints();
		Build->AutoTakeCrossroads(RunRng);

		// Rivals climbed too: one skill pick per floor behind them, like the player.
		Build->AutoAdvanceSkills(FloorIndex + (bSummit ? 1 : 0) + (Slice.bEnabled ? Slice.RivalSkills : 0), GetFloor().Force, RunRng);
		Build->AutoSpellcraft(FloorIndex, RunRng);

		const int32 NumAugments = FMath::Min(FloorIndex + (bSummit ? 2 : 0) + (Slice.bEnabled ? Slice.RivalAugments : 0), 8);
		for (int32 i = 0; i < NumAugments; ++i)
		{
			const TArray<FName> Choices = Build->RollAugmentChoices(1, GetFloor().Force, RunRng, FloorIndex);
			if (Choices.Num())
			{
				Build->AddAugment(Choices[0]);
			}
		}

		// Rivals shop at the Broker too, and the later ones carry an ultimate.
		Build->AutoBuyTalismans(45 * FloorIndex, RunRng);
		if (Build->GetLevel() >= BabelEconomy::UltimateLevel)
		{
			const TArray<FName> Ults = Build->RollUltimateChoices(1, RunRng);
			if (Ults.Num())
			{
				Build->SetUltimate(Ults[0]);
			}
		}

		const int32 NumGear = FloorIndex >= 4 ? 2 : (FloorIndex >= 2 ? 1 : 0);
		for (int32 i = 0; i < NumGear; ++i)
		{
			// Rivals wear forged gear too: affixes, and on high floors a legendary power.
			const FName Uid = Build->ForgeDrop(FloorIndex, 0.3f, RunRng);
			if (!Uid.IsNone())
			{
				Build->GiveItem(Uid, true);
			}
		}
	}
	Rival->ResetForDuel();

	if (ABabelAIController* AI = Cast<ABabelAIController>(Rival->GetController()))
	{
		const float Ramp = FloorIndex / float(FMath::Max(1, Floors.Num() - 1));
		AI->SetDifficulty(FMath::Clamp(Slice.bEnabled ? Slice.RivalDifficulty : Ramp, 0.f, 1.f));
	}

	CurrentRival = Rival;
	ReportCombat(FString::Printf(TEXT("%s, level %d, steps forward."), *Rival->GetChampionName().ToString(),
		Rival->GetBuild() ? Rival->GetBuild()->GetLevel() : 1));

	// The entrance: the rival holds still while its name card plays, then the duel begins.
	if (bMoments)
	{
		const FBabelChampionDef* Def = BabelCatalog::FindChampion(ChampionId);
		const FString Sub = Def ? FString::Printf(TEXT("%s  -  %s"), *Def->Role.ToString(), *Def->Culture.ToString()) : FString();
		PlayMoment(EBabelMoment::RivalEntrance, Rival->GetChampionName().ToString().ToUpper(), Sub, Rival);
		if (ABabelAIController* HoldAI = Cast<ABabelAIController>(Rival->GetController()))
		{
			HoldAI->HoldFor(BabelMoments::Duration(EBabelMoment::RivalEntrance) * 0.6f);
		}
		if (const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0))
		{
			Rival->SetActorRotation((PlayerPawn->GetActorLocation() - Rival->GetActorLocation()).GetSafeNormal2D().Rotation());
		}
	}
}

void ABabelGameMode::OnChampionDied(ABabelCharacter* Victim, ABabelCharacter* Killer)
{
	if (!Victim)
	{
		return;
	}

	if (Victim->IsPlayerControlled())
	{
		GetWorldTimerManager().ClearTimer(PhaseTimer);
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		Phase = EBabelRunPhase::RunOver;
		RunStats.EndRealTime = static_cast<float>(FPlatformTime::Seconds());
		Banner = FString::Printf(TEXT("%s has fallen on %s."),
			*Victim->GetChampionName().ToString(), *GetFloor().Name.ToString());
		ReportCombat(Banner);
		Bark(EBabelBark::Death);
		RecordRunEnd(false, Killer);
		PlayMoment(EBabelMoment::Fallen, FString(), FString(), Victim);
		return;
	}

	if (ABabelEnemyCharacter* Enemy = Cast<ABabelEnemyCharacter>(Victim))
	{
		OnEnemyDied(Enemy);
		return;
	}

	Victim->SetLifeSpan(4.f);
	PlayMoment(EBabelMoment::FinishingBlow, FString(), FString(), Victim);
	ReportCombat(FString::Printf(TEXT("%s falls."), *Victim->GetChampionName().ToString()));
	Bark(EBabelBark::RivalBeaten);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::EndDuelWon, 1.5f, false);
}

void ABabelGameMode::RecordRunEnd(bool bWon, ABabelCharacter* Killer)
{
	if (bRunRecorded || !SaveData)
	{
		return;
	}
	bRunRecorded = true;
	if (Slice.bEnabled)
	{
		return; // the demo slice never touches the real climb's records or the conqueror
	}
	const ABabelCharacter* Player = GetPlayerChampion();
	const FName PlayerId = Player ? Player->GetChampionId() : SelectedChampion;
	// Only a rival champion can take your hall; waves and hazards just end the climb.
	const bool bRivalKill = Killer && !Cast<ABabelEnemyCharacter>(Killer) && !Killer->IsPlayerControlled();
	const FName PreviousConqueror = SaveData->GetConqueror();
	SaveData->RecordRun(PlayerId, FloorIndex + 1, bWon, bRivalKill ? Killer->GetChampionId() : NAME_None);
	SaveData->Save();

	if (bWon && !PreviousConqueror.IsNone())
	{
		ReportCombat(TEXT("Your banner flies over the hall again."));
	}
	else if (!bWon && SaveData->GetConqueror() != PreviousConqueror && !SaveData->GetConqueror().IsNone())
	{
		ReportCombat(FString::Printf(TEXT("%s's colours now fly over your hall."), *Killer->GetChampionName().ToString()));
	}
}

void ABabelGameMode::EndDuelWon()
{
	++RunStats.RivalsBeaten;
	PayPlayer(BabelEconomy::RivalBounty(FloorIndex, 0.f), TEXT("The rival's purse"), true);
	if (Slice.bEnabled)
	{
		// The slice ends on the duel (or, with the flag, the Architect).
		if (Slice.bBoss && !bBossBeaten && EnemyClass && BabelEnemyCatalog::FindEnemy(TEXT("Architect")))
		{
			BeginArchitect();
			return;
		}
		WinRun();
		return;
	}
	if (IsSummitFloor())
	{
		// The rival was only the last voice in the way. Now the judge itself.
		if (!bBossBeaten && EnemyClass && BabelEnemyCatalog::FindEnemy(TEXT("Architect")))
		{
			BeginArchitect();
			return;
		}
		WinRun();
		return;
	}
	BeginRewards();
}

void ABabelGameMode::FilterRewardsForSlice()
{
	RewardQueue.RemoveAll([this](const FBabelRewardStep& Step) { return !Slice.Allows(Step.Kind); });
}

void ABabelGameMode::WinRun()
{
	Phase = EBabelRunPhase::Victory;
	RunStats.EndRealTime = static_cast<float>(FPlatformTime::Seconds());
	Banner = Slice.bEnabled && !bBossBeaten ? FString(TEXT("The Kilns fall quiet. The Tower waits above."))
		: FString(TEXT("The Architect hears your tongue. The Tower is yours."));
	RecordRunEnd(true, nullptr);
	Bark(EBabelBark::Victory);
	PlayMoment(EBabelMoment::Victory);
}

// ---------------------------------------------------------------------------------------------------------------------
// Moments

void ABabelGameMode::PlayMoment(EBabelMoment Kind, const FString& Title, const FString& Subtitle, AActor* Focus)
{
	if (!bMoments && Kind != EBabelMoment::Fallen && Kind != EBabelMoment::Victory)
	{
		return;
	}
	// A wave clear never cuts off a bigger beat already playing.
	if (Kind == EBabelMoment::WaveClear && IsMomentActive() && Moment.Kind != EBabelMoment::WaveClear)
	{
		return;
	}
	Moment.Kind = Kind;
	Moment.StartReal = GetWorld()->GetRealTimeSeconds();
	Moment.Title = Title;
	Moment.Subtitle = Subtitle;
	Moment.Focus = Focus;
	if (Kind == EBabelMoment::FinishingBlow || Kind == EBabelMoment::WaveClear)
	{
		if (ABabelPlayerCharacter* Player = Cast<ABabelPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			Player->AddTrauma(Kind == EBabelMoment::FinishingBlow ? 0.55f : 0.3f);
		}
	}
	if (Kind == EBabelMoment::FinishingBlow)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::CritSting, Focus ? Focus->GetActorLocation() : FVector::ZeroVector, 1.2f);
	}
}

float ABabelGameMode::GetMomentElapsed() const
{
	return Moment.Elapsed(GetWorld()->GetRealTimeSeconds());
}

bool ABabelGameMode::IsMomentActive() const
{
	return Moment.IsActive(GetWorld()->GetRealTimeSeconds());
}

bool ABabelGameMode::IsMomentLockingInput() const
{
	return IsMomentActive() && BabelMoments::LocksInput(Moment.Kind, GetMomentElapsed());
}

void ABabelGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Moment.Kind == EBabelMoment::None)
	{
		return;
	}
	const float T = GetMomentElapsed();
	const float Want = IsMomentActive() ? BabelMoments::Dilation(Moment.Kind, T) : 1.f;
	if (Want < 0.999f)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, Want);
		bMomentOwnsDilation = true;
	}
	else if (bMomentOwnsDilation)
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		bMomentOwnsDilation = false;
	}
}

void ABabelGameMode::BeginArchitect()
{
	Phase = EBabelRunPhase::Encounter;
	bBossFight = true;
	AliveEnemies.Reset();
	AttackTokens.Reset();
	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		Player->Heal(Player->GetMaxHealth()); // a breath before the judgement
	}
	Banner = TEXT("THE ARCHITECT DESCENDS");
	ReportCombat(TEXT("The Summit's floor rearranges itself. Something measures you."));
	GetWorldTimerManager().SetTimer(BarkTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Bark(EBabelBark::BossMeet); }), 3.8f, false);
	if (UBabelAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBabelAudioSubsystem>())
	{
		Audio->DuckMusic(0.8f, 2.5f);
	}
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::BossDescend, FVector::ZeroVector, 1.f);
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnArchitect, 2.f, false);
}

void ABabelGameMode::SpawnArchitect()
{
	// Opposite the player, at the far side of the arena centre.
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() : FVector::ZeroVector;
	FVector Away = -PlayerLoc.GetSafeNormal2D();
	if (Away.IsNearlyZero())
	{
		Away = FVector::ForwardVector;
	}
	const FVector Spot = Away * 500.f;
	QueueSpawn(TEXT("Architect"), Spot, 1.5f, false);
}

void ABabelGameMode::AnnounceBossPhase(ABabelEnemyCharacter* Who, const FString& Line)
{
	if (!Who)
	{
		return;
	}
	Banner = Line.IsEmpty() ? FString::Printf(TEXT("%s CHANGES"), *Who->GetChampionName().ToString().ToUpper()) : Line;
	ReportCombat(FString::Printf(TEXT("%s: %s"), *Who->GetChampionName().ToString(), Line.IsEmpty() ? TEXT("...") : *Line));
	if (UBabelAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBabelAudioSubsystem>())
	{
		Audio->DuckMusic(0.6f, 1.5f);
	}
	// Your champion answers once the line has landed.
	GetWorldTimerManager().SetTimer(BarkTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { Bark(EBabelBark::BossPhase); }), 1.8f, false);
}

void ABabelGameMode::Bark(EBabelBark Moment)
{
	const ABabelCharacter* Player = GetPlayerChampion();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Player || !BarkGate.CanSpeak(Moment, Now) || RunRng.FRand() > FBabelBarkGate::ChanceFor(Moment))
	{
		return;
	}
	const FString Line = BabelBarks::Pick(Player->GetChampionId(), Moment, RunRng, BarkLastIndex[static_cast<int32>(Moment)]);
	if (Line.IsEmpty())
	{
		return;
	}
	BarkGate.NoteSpoken(Moment, Now);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::VoiceMurmur, Player->GetActorLocation(), 1.f, Player->GetChampionId() == TEXT("Lizard") ? 0.7f : 1.f);
	BarkText = FString::Printf(TEXT("%s:  \"%s\""), *Player->GetChampionName().ToString(), *Line);
	// Long enough to read: a second plus a bit per word.
	BarkUntil = Now + 1.6f + 0.06f * Line.Len();
}

float ABabelGameMode::GetBarkAlpha() const
{
	if (BarkText.IsEmpty())
	{
		return 0.f;
	}
	const float Left = BarkUntil - GetWorld()->GetTimeSeconds();
	return FMath::Clamp(Left / 0.5f, 0.f, 1.f);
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
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::LevelUp, FVector::ZeroVector);
	RewardQueue.Reset();
	// A rival beaten is a second look earned.
	RerollsLeft = (RerollsLeft < 0 ? StartingRerolls(Build->GetFinalStats().Luck) : RerollsLeft) + 1;

	if (Build->GetUnspentStatPoints() > 0)
	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::StatPoint;
		RewardQueue.Add(Step);
	}

	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Augment;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}

	if (CurrentFloorMods.bBonusAugment)
	{
		// The Gauntlet Stair pays out: a second augment.
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Augment;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}

	QueueRuneIfPending(Build, RewardQueue.Num());
	QueueMasteryIfPending(Build, RewardQueue.Num());

	// A fork in the road: the champion's own talent choice comes first, before anything else this level.
	if (Build->GetPendingCrossroad() != INDEX_NONE)
	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Crossroad;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Insert(Step, 0);
		}
	}

	if (Build->GetLevel() >= BabelEconomy::UltimateLevel && Build->GetUltimate().IsNone())
	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Ultimate;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Insert(Step, 0);
		}
	}

	{
		// A rival duel drops gear: pick one of two, or leave both.
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Gear;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}

	// Last stop before the next floor: the Broker. Savings earn interest first.
	{
		LastInterest = BabelEconomy::Interest(Build->GetGold(), Build->GetInterestCap());
		if (LastInterest > 0)
		{
			PayPlayer(LastInterest, TEXT("Interest"), false);
		}
		ShopRerolls = 0;
		ShopTheme = BabelEconomy::RollBrokerTheme(FloorIndex, Build->GetFinalStats().Luck, ShopTheme, RunRng);
		RollShopOffers(Build);
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Shop;
		RewardQueue.Add(Step);
	}

	// Then the stairs: choose how you climb to the next floor.
	if (FloorIndex + 1 < Floors.Num())
	{
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Path;
		BabelPaths::Roll(FloorIndex + 1, FloorIndex + 1 >= Floors.Num() - 1, 3, RunRng, Step.Options);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}

	FilterRewardsForSlice();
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
	if (Phase == EBabelRunPhase::Reward)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector);
	}
	if (Phase == EBabelRunPhase::RunOver || Phase == EBabelRunPhase::Victory)
	{
		const ABabelCharacter* Player = GetPlayerChampion();
		if (Index == 0)
		{
			OpenClimb(Player ? Player->GetChampionId() : SelectedChampion); // same champion, fresh climb
		}
		else if (Index == 1)
		{
			// From the slice, the second choice is the whole tower; otherwise back to champion select.
			OpenClimb(NAME_None, Slice.bEnabled);
		}
		return;
	}
	if (Phase == EBabelRunPhase::ChampionSelect)
	{
		const int32 Num = BabelCatalog::Champions().Num();
		if (Num == 0)
		{
			return;
		}
		switch (Index)
		{
		case 0: ChampionSelectIndex = (ChampionSelectIndex + Num - 1) % Num; break;
		case 1: ChampionSelectIndex = (ChampionSelectIndex + 1) % Num; break;
		case 2: OpenClimb(BabelCatalog::Champions()[ChampionSelectIndex].Id); break;
		case 3:
			ChampionSelectIndex = FMath::RandRange(0, Num - 1);
			OpenClimb(BabelCatalog::Champions()[ChampionSelectIndex].Id);
			break;
		default: break;
		}
		UBabelAudioSubsystem::Play(this, Index <= 1 ? EBabelSoundCue::MenuMove : EBabelSoundCue::StairStep, FVector::ZeroVector, 0.8f);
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
				const FBabelAugmentDef* Old = BabelCatalog::FindAugment(Build->GetLastReplacedAugment());
				ReportCombat(Old
					? FString::Printf(TEXT("Augment: %s (replaces %s)"), *Def->Name.ToString(), *Old->Name.ToString())
					: FString::Printf(TEXT("Augment: %s"), *Def->Name.ToString()));
			}
		}
		break;

	case EBabelRewardKind::Gear:
		if (Step.Options.IsValidIndex(Index))
		{
			const FName Uid = Step.Options[Index];
			const bool bWorn = Build->GiveItem(Uid, true) && Build->GetEquippedFor(Uid) == Uid;
			const EBabelRarity Rarity = Build->GetItemRarity(Uid);
			ReportCombat(Build->GetLastOverflowNote().IsEmpty()
				? FString::Printf(TEXT("%s %s: %s."), *BabelLoot::RarityName(Rarity).ToUpper(), *Build->GetItemName(Uid), bWorn ? TEXT("wearing it") : TEXT("in your pack"))
				: Build->GetLastOverflowNote());
			if (Rarity == EBabelRarity::Legendary)
			{
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 1.3f);
			}
			bAccepted = true;
		}
		else if (Index == Step.Options.Num())
		{
			bAccepted = true; // leave it
		}
		break;

	case EBabelRewardKind::Skill:
		if (Step.Options.IsValidIndex(Index))
		{
			const bool bKnown = Build->FindLearnedSkill(Step.Options[Index]) != nullptr;
			bAccepted = Build->AdvanceSkill(Step.Options[Index]);
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Step.Options[Index]);
			if (bAccepted && Def)
			{
				const FBabelLearnedSkill* Learned = Build->FindLearnedSkill(Def->Id);
				ReportCombat(bKnown
					? FString::Printf(TEXT("%s rises to rank %d."), *Def->GetName().ToString(), Learned ? Learned->Rank : 0)
					: FString::Printf(TEXT("Learned %s."), *Def->GetName().ToString()));
			}
		}
		break;

	case EBabelRewardKind::Ultimate:
		if (Step.Options.IsValidIndex(Index))
		{
			Build->SetUltimate(Step.Options[Index]);
			bAccepted = true;
			if (const FBabelUltimateDef* Def = BabelEconomyCatalog::FindUltimate(Step.Options[Index]))
			{
				ReportCombat(FString::Printf(TEXT("Ultimate: %s. Fill your Wrath to use it (F)."), *Def->GetName().ToString()));
			}
		}
		break;

	case EBabelRewardKind::Shop:
	{
		// 1 / 3 walk the cursor, 2 takes what it's on, 4 leaves. Selling is on H (see ShopSellCurrent).
		if (Index == 3)
		{
			bAccepted = true; // leave the Broker
			break;
		}
		if (Index == 0 || Index == 2)
		{
			MoveShopCursor(Index == 0 ? -1 : 1);
			return;
		}
		const int32 PackIndex = ShopCursor - ShopOffers.Num();
		if (PackIndex >= 0)
		{
			// On your pack: 2 wears a packed item. (Talismans in the pack are only sold.)
			if (Build->GetBag().IsValidIndex(PackIndex))
			{
				const FName Id = Build->GetBag()[PackIndex];
				FString Reason;
				if (Build->EquipFromBag(PackIndex))
				{
					ReportCombat(FString::Printf(TEXT("Wearing %s."), *Build->GetItemName(Id)));
				}
				else if (!Build->CanEquip(Id, Reason))
				{
					ReportCombat(FString::Printf(TEXT("Can't wear %s: %s."), *Build->GetItemName(Id), *Reason));
				}
				if (!Build->GetLastOverflowNote().IsEmpty())
				{
					ReportCombat(Build->GetLastOverflowNote());
				}
			}
			return;
		}
		if (BuyShopOffer(ShopCursor, Build, Player))
		{
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::ShopBuy, FVector::ZeroVector, 0.9f);
			// Stay in the shop: buy as much as you can afford. A tome opens the stat screen first.
			if (Build->GetUnspentStatPoints() > 0)
			{
				FBabelRewardStep Points;
				Points.Kind = EBabelRewardKind::StatPoint;
				RewardQueue.Insert(Points, 0);
			}
			QueueRuneIfPending(Build, 0);
			QueueMasteryIfPending(Build, 0);
		}
		return;
	}

	case EBabelRewardKind::Path:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = ApplyPath(Step.Options[Index], Build, Player);
		}
		break;

	case EBabelRewardKind::Trophy:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = Build->AddAugment(Step.Options[Index]);
			if (const FBabelAugmentDef* Def = BabelCatalog::FindAugment(Step.Options[Index]); bAccepted && Def)
			{
				ReportCombat(FString::Printf(TEXT("TROPHY  %s: %s"), *Def->Name.ToString(), *Def->Description.ToString()));
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 1.2f);
			}
		}
		break;

	case EBabelRewardKind::SpellSchool:
	case EBabelRewardKind::Spell:
		if (Step.Options.IsValidIndex(Index) && Player->GetSpellbook())
		{
			bAccepted = Player->GetSpellbook()->ApplyOption(Step.Options[Index], RunRng);
			if (bAccepted)
			{
				EBabelSpellSchool School;
				EBabelSpellPerk Perk;
				FName Word;
				BabelSpells::ParseOption(Step.Options[Index], School, Perk, Word);
				const FName Inflect = BabelSpells::ParseInflectOption(Step.Options[Index]);
				const FBabelImbueDef* Imbue = BabelImbues::FindById(BabelSpells::ParseImbueOption(Step.Options[Index]));
				if (!Inflect.IsNone())
				{
					ReportCombat(FString::Printf(TEXT("INFLECTION  %s: %s"), *BabelSpells::InflectionName(Inflect).ToString(), *BabelSpells::InflectionDescription(Inflect).ToString()));
				}
				else if (Imbue)
				{
					const int32 Rank = Player->GetSpellbook()->GetLoadout().RankOf(Imbue->Imbue);
					ReportCombat(FString::Printf(TEXT("IMBUE  %s %d (%s): %s"), *Imbue->Name.ToString(), Rank, *BabelImbues::SlotName(Imbue->Slot), *BabelImbues::Describe(Imbue->Imbue, Rank)));
				}
				else if (School != EBabelSpellSchool::None)
				{
					ReportCombat(FString::Printf(TEXT("SCHOOL  %s. %s"), *BabelSpells::School(School).Name.ToString(), *BabelSpells::School(School).Rule.ToString()));
				}
				else if (const FBabelPerkDef* P = BabelSpells::FindPerk(Perk))
				{
					ReportCombat(FString::Printf(TEXT("SPELLCRAFT  %s: %s"), *P->Name.ToString(), *P->Description.ToString()));
				}
				else if (const FBabelSpellWord* W = BabelSpells::FindWord(Word))
				{
					ReportCombat(FString::Printf(TEXT("NEW WORD  %s: %s"), *W->Name.ToString(), *W->Description.ToString()));
				}
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::BuffCast, FVector::ZeroVector, 1.f);
			}
		}
		break;

	case EBabelRewardKind::Discipline:
		if (Step.Options.IsValidIndex(Index) && Player->GetDiscipline())
		{
			UBabelDisciplineComponent* Way = Player->GetDiscipline();
			bAccepted = Way->ApplyOption(Step.Options[Index]);
			if (bAccepted)
			{
				EBabelForm Form;
				EBabelTechnique Technique;
				EBabelVow Vow;
				BabelDiscipline::ParseOption(Step.Options[Index], Form, Technique, Vow);
				const FBabelDisciplineLoadout& L = Way->GetLoadout();
				if (const FBabelFormDef* F = BabelDiscipline::Find(Form))
				{
					ReportCombat(FString::Printf(TEXT("FORM  %s %d: %s"), *F->Name.ToString(), L.FormRank, *BabelDiscipline::DescribeForm(Form, L.FormRank)));
				}
				else if (const FBabelTechniqueDef* T = BabelDiscipline::Find(Technique))
				{
					ReportCombat(FString::Printf(TEXT("TECHNIQUE  %s %d (block + light, %d breath): %s"), *T->Name.ToString(), L.TechniqueRank,
						FMath::RoundToInt(Way->GetTechniqueCost()), *BabelDiscipline::DescribeTechnique(Technique, L.TechniqueRank)));
				}
				else if (const FBabelVowDef* V = BabelDiscipline::Find(Vow))
				{
					ReportCombat(FString::Printf(TEXT("VOW  %s: %s"), *V->Name.ToString(), *V->Description.ToString()));
				}
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 1.1f);
			}
		}
		break;

	case EBabelRewardKind::Spellcraft:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = Build->ApplySpellcraftOption(Step.Options[Index]);
			FName Link, Skill, Key;
			BabelSpellcraft::ParseOption(Step.Options[Index], Link, Skill, Key);
			if (bAccepted)
			{
				if (const FBabelKeystoneDef* K = BabelSpellcraft::FindKeystone(Key))
				{
					ReportCombat(FString::Printf(TEXT("KEYSTONE  %s: %s"), *K->Name.ToString(), *K->Description.ToString()));
				}
				else if (const FBabelLinkDef* L = BabelSpellcraft::FindLink(Link))
				{
					const FBabelSkillDef* S = BabelSkillCatalog::FindSkill(Skill);
					ReportCombat(FString::Printf(TEXT("LINK  %s on %s: %s"), *L->Name.ToString(), S ? *S->GetName().ToString() : *Skill.ToString(), *L->Description.ToString()));
				}
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 1.05f);
			}
		}
		break;

	case EBabelRewardKind::Crossroad:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = Build->TakeCrossroad(Step.Options[Index]);
			if (const FBabelCrossroadDef* Road = BabelCrossroads::Find(Step.Options[Index]); bAccepted && Road)
			{
				ReportCombat(FString::Printf(TEXT("CROSSROAD  %s: %s"), *Road->Name.ToString(), *Road->Description.ToString()));
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 1.15f);
			}
		}
		break;

	case EBabelRewardKind::Mastery:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = Build->ChooseMastery(Step.Subject, Step.Options[Index]);
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Step.Subject);
			const FBabelSkillRune* Mastery = BabelMasteries::Find(Step.Options[Index]);
			if (bAccepted && Def && Mastery)
			{
				ReportCombat(FString::Printf(TEXT("MASTERY  %s: %s."), *Def->GetName().ToString(), *Mastery->Name.ToString()));
				UBabelAudioSubsystem::Play(this, EBabelSoundCue::ShopBuy, FVector::ZeroVector, 1.1f);
			}
		}
		break;

	case EBabelRewardKind::Rune:
		if (Step.Options.IsValidIndex(Index))
		{
			bAccepted = Build->ChooseRune(Step.Subject, Index);
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Step.Subject);
			if (bAccepted && Def && Def->Runes.IsValidIndex(Index))
			{
				ReportCombat(FString::Printf(TEXT("%s: %s."), *Def->GetName().ToString(), *Def->Runes[Index].Name.ToString()));
			}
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
	if (Step.Kind == EBabelRewardKind::Skill)
	{
		// Rank 3 just happened: choose the rune right away, while the choice is fresh.
		QueueRuneIfPending(Build, 0);
		QueueMasteryIfPending(Build, 0);
	}
	if (RewardQueue.Num() == 0)
	{
		FinishRewards();
	}
}

void ABabelGameMode::FinishRewards()
{
	SetPaused(false);
	RewardQueue.Reset();
	if (bDuelAfterRewards)
	{
		bDuelAfterRewards = false;
		Phase = EBabelRunPhase::Encounter;
		Banner = TEXT("A RIVAL STEPS FORWARD.");
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::StartDuel, 1.2f, false);
		return;
	}
	++FloorIndex;
	StartFloor();
}

void ABabelGameMode::BeginSkillShrine()
{
	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	RewardQueue.Reset();
	if (Build)
	{
		if (RerollsLeft < 0)
		{
			RerollsLeft = StartingRerolls(Build->GetFinalStats().Luck);
		}
		QueueRuneIfPending(Build, 0);
		QueueMasteryIfPending(Build, 0);
		if (!PendingTrophyFrom.IsNone())
		{
			// A fallen guardian's trophies come first: the payoff for the fight.
			FBabelRewardStep Trophy;
			Trophy.Kind = EBabelRewardKind::Trophy;
			Trophy.Subject = PendingTrophyFrom;
			for (const FName& Id : BabelCatalog::TrophiesFor(PendingTrophyFrom))
			{
				if (!Build->GetAugments().Contains(Id))
				{
					Trophy.Options.Add(Id);
				}
			}
			PendingTrophyFrom = NAME_None;
			if (Trophy.Options.Num() > 0)
			{
				RewardQueue.Insert(Trophy, 0);
			}
		}
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Skill;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
		// Spellcraft: a link for a skill you carry, or the keystone your bar has earned.
		{
			FBabelRewardStep Craft;
			Craft.Kind = EBabelRewardKind::Spellcraft;
			RollStepOptions(Craft, Build);
			if (Craft.Options.Num())
			{
				RewardQueue.Add(Craft);
			}
		}
		// Magic: the first shrine asks how you'll speak; every shrine after teaches your school something.
		if (const UBabelSpellbookComponent* Book = Player->GetSpellbook())
		{
			FBabelRewardStep Spell;
			Spell.Kind = Book->HasMagic() ? EBabelRewardKind::Spell : EBabelRewardKind::SpellSchool;
			RollStepOptions(Spell, Build);
			if (Spell.Options.Num())
			{
				RewardQueue.Add(Spell);
			}
		}
		// The body's path: a Form to end your chains, a Technique to spend breath, a Vow to live by.
		if (Player->GetDiscipline())
		{
			FBabelRewardStep Way;
			Way.Kind = EBabelRewardKind::Discipline;
			RollStepOptions(Way, Build);
			if (Way.Options.Num())
			{
				RewardQueue.Add(Way);
			}
		}
	}
	if (Build && Slice.bEnabled)
	{
		// The slice has no level-up screens after the duel, so the shrine carries its build choices.
		if (Slice.bAugments)
		{
			FBabelRewardStep Aug;
			Aug.Kind = EBabelRewardKind::Augment;
			RollStepOptions(Aug, Build);
			if (Aug.Options.Num())
			{
				RewardQueue.Add(Aug);
			}
		}
		if (Slice.bShop)
		{
			ShopRerolls = 0;
			ShopTheme = BabelEconomy::RollBrokerTheme(FloorIndex, Build->GetFinalStats().Luck, ShopTheme, RunRng);
			RollShopOffers(Build);
			FBabelRewardStep Shop;
			Shop.Kind = EBabelRewardKind::Shop;
			RewardQueue.Add(Shop);
		}
	}
	FilterRewardsForSlice();
	if (RewardQueue.Num() == 0)
	{
		StartDuel();
		return;
	}
	bDuelAfterRewards = true;
	Phase = EBabelRunPhase::Reward;
	Banner = TEXT("THE TOWER TEACHES YOU");
	SetPaused(true);
}

void ABabelGameMode::QueueRuneIfPending(UBabelBuildComponent* Build, int32 InsertAt)
{
	const FName Pending = Build ? Build->GetSkillAwaitingRune() : NAME_None;
	const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Pending);
	if (!Def || RewardQueue.ContainsByPredicate([Pending](const FBabelRewardStep& S) { return S.Kind == EBabelRewardKind::Rune && S.Subject == Pending; }))
	{
		return;
	}
	FBabelRewardStep Step;
	Step.Kind = EBabelRewardKind::Rune;
	Step.Subject = Pending;
	for (const FBabelSkillRune& Rune : Def->Runes)
	{
		Step.Options.Add(Rune.Id);
	}
	RewardQueue.Insert(Step, FMath::Clamp(InsertAt, 0, RewardQueue.Num()));
}

void ABabelGameMode::QueueMasteryIfPending(UBabelBuildComponent* Build, int32 InsertAt)
{
	const FName Pending = Build ? Build->GetSkillAwaitingMastery() : NAME_None;
	const FBabelLearnedSkill* Learned = Build ? Build->FindLearnedSkill(Pending) : nullptr;
	if (!Learned || RewardQueue.ContainsByPredicate([Pending](const FBabelRewardStep& S) { return S.Kind == EBabelRewardKind::Mastery && S.Subject == Pending; }))
	{
		return;
	}
	FBabelRewardStep Step;
	Step.Kind = EBabelRewardKind::Mastery;
	Step.Subject = Pending;
	Step.Options = BabelMasteries::OptionsFor(*Learned);
	if (Step.Options.Num() == 0)
	{
		return;
	}
	RewardQueue.Insert(Step, FMath::Clamp(InsertAt, 0, RewardQueue.Num()));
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

void ABabelGameMode::ReportHit(const FVector& WorldLocation, const FString& Headline, const FString& Breakdown, const FLinearColor& Color,
	float Magnitude, uint8 Style)
{
	FBabelHitPopup Popup;
	Popup.Magnitude = Magnitude;
	Popup.Style = Style;
	Popup.Seed = ++PopupSeed;
	Popup.WorldLocation = WorldLocation;
	Popup.Headline = Headline;
	Popup.Breakdown = Breakdown;
	Popup.Color = Color;
	Popup.Time = GetWorld()->GetTimeSeconds();
	HitPopups.Add(Popup);

	const float Now = Popup.Time;
	HitPopups.RemoveAll([this, Now](const FBabelHitPopup& P) { return Now - P.Time > FMath::Max(PopupLifetime, 1.4f); });
}

void ABabelGameMode::NoteKillForCallout(const FVector& Where)
{
	const float Now = GetWorld()->GetTimeSeconds();
	RecentKills.RemoveAll([Now](float T) { return Now - T > BabelPopups::MultikillWindow; });
	RecentKills.Add(Now);
	const int32 Count = RecentKills.Num();
	const FString Name = BabelPopups::MultikillName(Count);
	if (Name.IsEmpty())
	{
		return;
	}
	CalloutText = Name;
	CalloutTime = Now;
	CalloutCount = Count;
	// The chain pays: only the new step's share, so a TRIPLE after a DOUBLE pays the difference.
	const int32 Gold = BabelPopups::MultikillGold(Count) - BabelPopups::MultikillGold(Count - 1);
	if (Gold > 0)
	{
		PayPlayer(Gold, FString(), false);
		ReportHit(Where + FVector(0.f, 0.f, 210.f), FString::Printf(TEXT("%s  +%d"), *Name, Gold), FString(), FLinearColor(1.f, 0.75f, 0.2f));
	}
	UBabelAudioSubsystem::Play(this, Count >= 3 ? EBabelSoundCue::CritSting : EBabelSoundCue::RewardPick, Where, FMath::Min(1.4f, 0.8f + 0.15f * Count));
	if (Count >= 3 && !IsMomentActive())
	{
		TriggerSlowMo(0.35f, 0.25f); // a breath, so you see what you did
	}
}

#undef LOCTEXT_NAMESPACE

// ---------------------------------------------------------------------------------------------------------------------
// Reward options and rerolls

void ABabelGameMode::RollStepOptions(FBabelRewardStep& Step, UBabelBuildComponent* Build)
{
	Step.Options.Reset();
	if (!Build)
	{
		return;
	}
	switch (Step.Kind)
	{
	case EBabelRewardKind::Augment:
		Step.Options = Build->RollAugmentChoices(3, GetFloor().Force, RunRng, FloorIndex);
		break;
	case EBabelRewardKind::Gear:
	{
		// The rival's spoils: two forged pieces, rolled a step rarer than a shelf (a rival is worth it).
		Build->PruneForged(OfferedForgedIds());
		Step.Options.Reset();
		for (int32 i = 0; i < 2; ++i)
		{
			const FName Uid = Build->ForgeDrop(FloorIndex, 0.6f, RunRng, 20);
			if (!Uid.IsNone())
			{
				Step.Options.Add(Uid);
			}
		}
		break;
	}
	case EBabelRewardKind::Ultimate:
		Step.Options = Build->RollUltimateChoices(3, RunRng);
		break;
	case EBabelRewardKind::SpellSchool:
		Step.Options = UBabelSpellbookComponent::SchoolOptions();
		break;
	case EBabelRewardKind::Spellcraft:
		Step.Options = Build->RollSpellcraftOptions(3, RunRng);
		break;
	case EBabelRewardKind::Crossroad:
		Step.Options = BabelCrossroads::RoadsAt(BabelIntrinsics::ForChampion(Build->GetChampionId()), Build->GetPendingCrossroad());
		break;
	case EBabelRewardKind::Spell:
		if (const ABabelCharacter* Player = GetPlayerChampion(); Player && Player->GetSpellbook())
		{
			Step.Options = Player->GetSpellbook()->RollRewardOptions(4, RunRng);
		}
		break;
	case EBabelRewardKind::Discipline:
		if (const ABabelCharacter* Player = GetPlayerChampion(); Player && Player->GetDiscipline())
		{
			Step.Options = Player->GetDiscipline()->RollRewardOptions(4, RunRng);
		}
		break;
	case EBabelRewardKind::Skill:
	{
		// Quick Study shows one more (the cards only go up to 4).
		const int32 Count = FMath::Clamp(SkillChoices + (Build->HasAugment(EBabelAugmentEffect::QuickStudy) ? 1 : 0), 1, 4);
		Step.Options = Build->RollSkillChoices(Count, GetFloor().Force, RunRng);
		break;
	}
	default:
		break;
	}
}

int32 ABabelGameMode::StartingRerolls(int32 Luck)
{
	return 1 + FMath::Max(0, FBabelStats::Modifier(Luck));
}

bool ABabelGameMode::CanRerollCurrent() const
{
	if (Phase != EBabelRunPhase::Reward || RewardQueue.Num() == 0)
	{
		return false;
	}
	if (RewardQueue[0].Kind == EBabelRewardKind::Shop)
	{
		const ABabelCharacter* Player = GetPlayerChampion();
		const UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
		return Build && Build->GetGold() >= GetShopRerollPrice();
	}
	if (RerollsLeft <= 0)
	{
		return false;
	}
	const EBabelRewardKind Kind = RewardQueue[0].Kind;
	return Kind == EBabelRewardKind::Augment || Kind == EBabelRewardKind::Skill || Kind == EBabelRewardKind::Gear
		|| Kind == EBabelRewardKind::Discipline || Kind == EBabelRewardKind::Spellcraft;
}

void ABabelGameMode::RerollCurrent()
{
	if (!CanRerollCurrent())
	{
		return;
	}
	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	if (!Build)
	{
		return;
	}
	if (RewardQueue[0].Kind == EBabelRewardKind::Shop)
	{
		// The Broker's table costs gold to turn over, more each time this visit.
		if (Build->SpendGold(GetShopRerollPrice()))
		{
			++ShopRerolls;
			RollShopOffers(Build);
			UBabelAudioSubsystem::Play(this, EBabelSoundCue::DiceRoll, FVector::ZeroVector);
		}
		return;
	}
	const TArray<FName> Before = RewardQueue[0].Options;
	RollStepOptions(RewardQueue[0], Build);
	if (RewardQueue[0].Options.Num() == 0)
	{
		RewardQueue[0].Options = Before; // nothing else to offer: keep what was there, keep the reroll
		return;
	}
	--RerollsLeft;
	ReportCombat(FString::Printf(TEXT("Rerolled. %d left."), RerollsLeft));
}

// ---------------------------------------------------------------------------------------------------------------------
// The demo coach

void ABabelGameMode::OfferTip(EBabelTip Tip)
{
	Coach.Offer(Tip, GetWorld()->GetRealTimeSeconds());
}

float ABabelGameMode::GetCoachAlpha() const
{
	return Coach.GetAlpha(GetWorld()->GetRealTimeSeconds());
}

void ABabelGameMode::TickCoach()
{
	// Real time: tips keep their pace through slow-mo and the reward screens.
	const float Now = GetWorld()->GetRealTimeSeconds();
	Coach.Tick(Now);
	if (!Coach.bEnabled)
	{
		return;
	}
	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	if (!Player || !Build || Player->IsDead())
	{
		return;
	}

	if (Player->GetComboFieldUnderfoot() != EBabelComboField::None)
	{
		Coach.Offer(EBabelTip::OwnField, Now);
	}
	for (const TWeakObjectPtr<ABabelTelegraphActor>& Weak : ABabelTelegraphActor::GetActive())
	{
		const ABabelTelegraphActor* T = Weak.Get();
		if (!T || T->GetOwnerTeam() == Player->GetTeam() || T->IsEnvironmental())
		{
			continue;
		}
		if (T->IsComboFieldLive())
		{
			Coach.Offer(EBabelTip::EnemyField, Now);
		}
		else if (!T->HasDetonated() && (T->GetStyle() == EBabelTelegraphStyle::Danger || T->GetStyle() == EBabelTelegraphStyle::Unblockable))
		{
			Coach.Offer(EBabelTip::FirstTelegraph, Now);
		}
	}
	if (Player->GetHealth() < Player->GetMaxHealth() * 0.35f && !Build->GetBestDraught().IsNone())
	{
		Coach.Offer(EBabelTip::LowHealth, Now);
	}
	if (!Build->GetLastOverflowNote().IsEmpty())
	{
		Coach.Offer(EBabelTip::BackpackFull, Now);
	}
	for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
	{
		if (It->GetEnemyState() == EBabelEnemyState::PhaseShift)
		{
			Coach.Offer(EBabelTip::BossPhase, Now);
		}
	}

	// The reward screens.
	if (const FBabelRewardStep* Step = GetCurrentReward())
	{
		switch (Step->Kind)
		{
		case EBabelRewardKind::Shop:
			Coach.Offer(EBabelTip::Broker, Now);
			break;
		case EBabelRewardKind::Augment:
			for (const FName& Id : Step->Options)
			{
				if (BabelAugmentTree::Prerequisites(Id).Num() > 0 || BabelAugmentTree::Opens(Id).Num() > 0)
				{
					Coach.Offer(EBabelTip::AugmentTree, Now);
				}
			}
			break;
		case EBabelRewardKind::Skill:
			for (const FName& Id : Step->Options)
			{
				FBabelLearnedSkill Offered;
				Offered.Id = Id;
				Offered.Rank = 1;
				FBabelWeaponArt OfferedMove;
				BabelSkills::BuildMove(Offered, OfferedMove);
				for (const FBabelLearnedSkill& Owned : Build->GetSkills())
				{
					FBabelWeaponArt OwnedMove;
					BabelSkills::BuildMove(Owned, OwnedMove);
					if (Owned.Id != Id && !BabelCombo::PairName(OfferedMove, OwnedMove).IsEmpty())
					{
						Coach.Offer(EBabelTip::SkillCombo, Now);
					}
				}
			}
			break;
		default:
			break;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Gold and the Broker

void ABabelGameMode::PayPlayer(int32 BaseAmount, const FString& Reason, bool bApplyGoldFind)
{
	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	if (!Build || BaseAmount <= 0)
	{
		return;
	}
	const int32 Amount = bApplyGoldFind
		? FMath::RoundToInt(BaseAmount * (1.f + Build->GetGoldFindPct() / 100.f) * CurrentFloorMods.GoldScale)
		: BaseAmount;
	Build->AddGold(Amount);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::GoldCoins, Player->GetActorLocation(), FMath::Clamp(Amount / 30.f, 0.5f, 1.2f));
	FloorEarnings += Amount;
	RunStats.GoldEarned += Amount;
	if (!Reason.IsEmpty())
	{
		ReportCombat(FString::Printf(TEXT("%s: +%d gold (%d)."), *Reason, Amount, Build->GetGold()));
	}
}

int32 ABabelGameMode::ShopPrice(int32 BasePrice, const UBabelBuildComponent* Build) const
{
	return Build ? FMath::Max(1, FMath::RoundToInt(BasePrice * Build->GetShopPriceScale())) : BasePrice;
}

TArray<FName> ABabelGameMode::OfferedForgedIds() const
{
	TArray<FName> Keep;
	for (const FBabelShopOffer& Offer : ShopOffers)
	{
		if (Offer.Kind == EBabelShopKind::Gear || Offer.Kind == EBabelShopKind::BlindLot)
		{
			Keep.Add(Offer.Id);
		}
	}
	for (const FBabelRewardStep& Step : RewardQueue)
	{
		if (Step.Kind == EBabelRewardKind::Gear)
		{
			Keep.Append(Step.Options);
		}
	}
	return Keep;
}

void ABabelGameMode::RollShopOffers(UBabelBuildComponent* Build)
{
	ShopCursor = 0;
	// Forged items from the last table are gone with it (anything you bought is in your pack or on you).
	ShopOffers.Reset();
	if (!Build)
	{
		return;
	}
	TArray<FName> Keep;
	for (const FBabelRewardStep& Step : RewardQueue)
	{
		if (Step.Kind == EBabelRewardKind::Gear)
		{
			Keep.Append(Step.Options);
		}
	}
	Build->PruneForged(Keep);

	auto Add = [this](EBabelShopKind Kind, EBabelShelf Shelf, FName Id, int32 Price)
	{
		FBabelShopOffer Offer;
		Offer.Kind = Kind;
		Offer.Shelf = Shelf;
		Offer.Id = Id;
		Offer.Price = Price;
		ShopOffers.Add(Offer);
	};

	// Each keeper stocks deep on one shelf and thin on the rest: no visit has everything.
	const EBabelBrokerTheme Theme = ShopTheme;
	const int32 Luck = Build->GetFinalStats().Luck;
	// LUCK is the quality of the stock: rarer forged pieces, more blind lots, a better chance at the vault.
	const float LuckQuality = FMath::Clamp(0.03f * (Luck - 10), -0.15f, 0.45f);
	const int32 ArmsCount = Theme == EBabelBrokerTheme::ArmsDealer ? 4 : (Theme == EBabelBrokerTheme::Reliquary ? 2 : 1);
	const bool bBlindLot = Theme == EBabelBrokerTheme::ArmsDealer || RunRng.FRand() < 0.2f + LuckQuality;
	const int32 TalismanCount = Theme == EBabelBrokerTheme::Charmwright ? 4 : 1;
	const int32 SupplyCount = Theme == EBabelBrokerTheme::Apothecary ? 5 : 1; // the first is always a draught
	const int32 RelicCount = Theme == EBabelBrokerTheme::Reliquary ? 2 : (RunRng.FRand() < 0.2f + LuckQuality ? 1 : 0);

	// ---- Arms: forged pieces (after the first, never Common), and maybe the blind lot ----
	for (int32 i = 0; i < ArmsCount; ++i)
	{
		const float Bias = (i == 0 ? 0.f : 0.35f) + (Theme == EBabelBrokerTheme::Reliquary ? 0.6f : 0.f) + LuckQuality;
		FName Uid = Build->ForgeDrop(FloorIndex, Bias, RunRng, 25);
		if (i >= 1)
		{
			// The second rack piece is never Common: reroll it once if it came up plain.
			const FBabelForgedItem* Item = Build->FindForged(Uid);
			if (Item && Item->Rarity == EBabelRarity::Common)
			{
				Uid = Build->ForgeDrop(FloorIndex, 1.f, RunRng, 25);
			}
		}
		const FBabelItemDef* Base = Build->ResolveItem(Uid);
		const FBabelForgedItem* Item = Build->FindForged(Uid);
		if (Base && Item)
		{
			Add(EBabelShopKind::Gear, EBabelShelf::Arms, Uid, ShopPrice(BabelLoot::BuyPrice(*Base, *Item), Build));
		}
	}
	if (bBlindLot)
	{
		const FName Uid = Build->ForgeDrop(FloorIndex, 1.2f + LuckQuality, RunRng, 20);
		if (Build->FindForged(Uid))
		{
			Build->Identify(Uid, false);
			Add(EBabelShopKind::BlindLot, EBabelShelf::Arms, Uid, ShopPrice(BabelLoot::BlindLotPrice(FloorIndex), Build));
		}
	}

	// ---- Talismans: something that finishes what you started, and a component (or a second finished one late) ----
	{
		TArray<FName> Upgrades, Finished, Components;
		for (const FBabelTalismanDef& T : BabelEconomyCatalog::Talismans())
		{
			if (Build->GetTalismans().Contains(T.Id))
			{
				continue;
			}
			if (T.Tier == EBabelTalismanTier::Component)
			{
				Components.Add(T.Id);
				continue;
			}
			Finished.Add(T.Id);
			for (const FName& C : T.Components)
			{
				if (Build->GetTalismans().Contains(C))
				{
					Upgrades.AddUnique(T.Id);
				}
			}
		}
		TArray<FName> Taken;
		auto TakeFrom = [&](const TArray<FName>& From)
		{
			for (int32 Try = 0; Try < 8 && From.Num(); ++Try)
			{
				const FName Id = From[RunRng.RandRange(0, From.Num() - 1)];
				if (!Taken.Contains(Id))
				{
					Add(EBabelShopKind::Talisman, EBabelShelf::Talismans, Id, ShopPrice(Build->GetTalismanPrice(Id), Build));
					Taken.Add(Id);
					return;
				}
			}
		};
		// First: something that finishes what you started. The Charmwright then lays out upgrades, finished pieces
		// and components; anyone else adds nothing more.
		TakeFrom(Upgrades.Num() ? Upgrades : Finished);
		for (int32 i = 1; i < TalismanCount; ++i)
		{
			const bool bFinished = Upgrades.Num() > Taken.Num() || (FloorIndex >= 3 && RunRng.FRand() < 0.5f);
			TakeFrom(bFinished ? (Upgrades.Num() > Taken.Num() ? Upgrades : Finished) : Components);
		}
	}

	// ---- Supplies: always a draught; the Apothecary lays out the whole shelf ----
	for (const FName& Id : BabelConsumables::RollStock(SupplyCount, FloorIndex, RunRng))
	{
		if (const FBabelConsumableDef* Def = BabelConsumables::Find(Id))
		{
			Add(EBabelShopKind::Supply, EBabelShelf::Supplies, Id, ShopPrice(BabelConsumables::Price(*Def, FloorIndex, Build->GetDraughtsBought()), Build));
		}
	}

	// ---- Services: one of the physician, a tome, a lesson, a blessing, an ultimate ----
	{
		TArray<FBabelShopOffer> Services;
		const ABabelCharacter* Player = Cast<ABabelCharacter>(Build->GetOwner());
		FBabelShopOffer O;
		O.Shelf = EBabelShelf::Services;
		if (Player && Player->GetHealth() < Player->GetMaxHealth() * 0.8f)
		{
			O.Kind = EBabelShopKind::Draught;
			O.Price = BabelEconomy::DraughtPrice(FloorIndex);
			Services.Add(O);
		}
		O.Kind = EBabelShopKind::Tome;
		O.Id = NAME_None;
		O.Price = BabelEconomy::TomePrice(Build->GetTomesBought());
		Services.Add(O);
		if (Build->GetSkills().Num() > 0)
		{
			const FBabelLearnedSkill& S = Build->GetSkills()[RunRng.RandRange(0, Build->GetSkills().Num() - 1)];
			if (S.Rank < BabelSkills::MaxRank && Build->GetSkillAwaitingRune().IsNone())
			{
				O.Kind = EBabelShopKind::Lesson;
				O.Id = S.Id;
				O.Price = BabelEconomy::LessonPrice(FloorIndex);
				Services.Add(O);
			}
		}
		const TArray<FName> Augs = Build->RollAugmentChoices(1, GetFloor().Force, RunRng, FloorIndex);
		if (Augs.Num() && Theme != EBabelBrokerTheme::Temple)
		{
			const FBabelAugmentDef* AugDef = BabelCatalog::FindAugment(Augs[0]);
			O.Kind = EBabelShopKind::Blessing;
			O.Id = Augs[0];
			O.Price = AugDef ? BabelEconomy::BlessingPriceForTier(static_cast<int32>(BabelAugmentTree::Tier(*AugDef)), FloorIndex)
				: BabelEconomy::BlessingPrice(FloorIndex);
			Services.Add(O);
		}
		if (!Build->GetUltimate().IsNone())
		{
			const TArray<FName> Ults = Build->RollUltimateChoices(1, RunRng);
			if (Ults.Num() && Build->QualifiesForUltimate(Ults[0]))
			{
				O.Kind = EBabelShopKind::Ultimate;
				O.Id = Ults[0];
				O.Price = 120 + 10 * FloorIndex;
				Services.Add(O);
			}
		}
		if (Services.Num())
		{
			FBabelShopOffer Pick = Services[RunRng.RandRange(0, Services.Num() - 1)];
			Pick.Price = ShopPrice(Pick.Price, Build);
			ShopOffers.Add(Pick);
		}

		// The Temple: one blessing from each tier you can reach, priced by rarity. The god's mood is the floor.
		if (Theme == EBabelBrokerTheme::Temple)
		{
			for (EBabelRarity Tier : { EBabelRarity::Common, EBabelRarity::Rare, EBabelRarity::Epic, EBabelRarity::Legendary })
			{
				if (FloorIndex < BabelAugmentTree::FirstFloor(Tier))
				{
					continue;
				}
				const FName Id = Build->RollAugmentOfTier(Tier, GetFloor().Force, RunRng);
				if (!Id.IsNone())
				{
					Add(EBabelShopKind::Blessing, EBabelShelf::Services, Id,
						ShopPrice(BabelEconomy::BlessingPriceForTier(static_cast<int32>(Tier), FloorIndex), Build));
				}
			}
		}

		// Fate: every keeper sells a reroll, dearer each time this run.
		Add(EBabelShopKind::FateToken, EBabelShelf::Services, NAME_None, ShopPrice(BabelEconomy::FateTokenPrice(FateTokensBought), Build));
	}

	// ---- The vault: the Reliquary opens it wide; anyone else only sometimes has one relic out ----
	{
		TArray<FName> Shown = Build->GetRelics();
		for (int32 i = 0; i < RelicCount; ++i)
		{
			const FName Relic = BabelVault::Roll(Shown, Build->GetFinalStats(), RunRng);
			if (const FBabelRelicDef* Def = BabelVault::Find(Relic))
			{
				Add(EBabelShopKind::Relic, EBabelShelf::Vault, Relic, ShopPrice(BabelVault::Price(*Def, FloorIndex), Build));
				Shown.Add(Relic);
			}
		}
	}
}

bool ABabelGameMode::BuyShopOffer(int32 Index, UBabelBuildComponent* Build, ABabelCharacter* Player)
{
	if (!Build || !ShopOffers.IsValidIndex(Index) || ShopOffers[Index].bSold)
	{
		return false;
	}
	FBabelShopOffer& Offer = ShopOffers[Index];
	if (Build->GetGold() < Offer.Price && Offer.Kind != EBabelShopKind::Talisman)
	{
		ReportCombat(FString::Printf(TEXT("The Broker wants %d gold. You have %d."), Offer.Price, Build->GetGold()));
		return false;
	}
	switch (Offer.Kind)
	{
	case EBabelShopKind::Talisman:
	{
		// Talisman prices depend on what you carry: recheck at the till, then hand back the discount.
		const int32 Full = Build->GetTalismanPrice(Offer.Id);
		Offer.Price = ShopPrice(Full, Build);
		if (Build->GetGold() < Offer.Price || !Build->BuyTalisman(Offer.Id))
		{
			return false;
		}
		if (Full > Offer.Price)
		{
			Build->AddGold(Full - Offer.Price);
		}
		const FBabelTalismanDef* Def = BabelEconomyCatalog::FindTalisman(Offer.Id);
		ReportCombat(FString::Printf(TEXT("Bought %s for %d gold."), Def ? *Def->Name.ToString() : *Offer.Id.ToString(), Offer.Price));
		break;
	}
	case EBabelShopKind::Gear:
	case EBabelShopKind::BlindLot:
	{
		// Refuse before taking the money if it could only be sold straight back.
		FString Reason;
		const bool bBlind = Offer.Kind == EBabelShopKind::BlindLot;
		if (!bBlind && !Build->CanEquip(Offer.Id, Reason) && !Build->HasBackpackRoom())
		{
			ReportCombat(FString::Printf(TEXT("You can't wear it (%s) and your pack is full (%d/%d). Sell something first (H)."),
				*Reason, Build->GetBag().Num(), Build->GetBackpackCapacity()));
			return false;
		}
		if (bBlind && !Build->HasBackpackRoom())
		{
			ReportCombat(TEXT("The blind lot goes in your pack, and your pack is full. Sell something first (H)."));
			return false;
		}
		if (!Build->SpendGold(Offer.Price))
		{
			return false;
		}
		const FBabelForgedItem* Item = Build->FindForged(Offer.Id);
		const EBabelRarity Rarity = Item ? Item->Rarity : EBabelRarity::Common;
		// The blind lot is packed, not worn: look before you wear it.
		Build->GiveItem(Offer.Id, !bBlind);
		const FString Name = Build->GetItemName(Offer.Id);
		ReportCombat(bBlind
			? FString::Printf(TEXT("The lot unwraps: %s %s! It's in your pack."), *BabelLoot::RarityName(Rarity).ToUpper(), *Name)
			: FString::Printf(TEXT("Bought %s for %d gold."), *Name, Offer.Price));
		if (bBlind && Player)
		{
			Player->ShowPopup(BabelLoot::RarityName(Rarity).ToUpper(), Name, BabelLoot::RarityColor(Rarity));
		}
		if (!Build->GetLastOverflowNote().IsEmpty())
		{
			ReportCombat(Build->GetLastOverflowNote());
		}
		break;
	}
	case EBabelShopKind::Supply:
	{
		const FBabelConsumableDef* Def = BabelConsumables::Find(Offer.Id);
		if (!Def || !Build->CanCarry(Offer.Id))
		{
			ReportCombat(FString::Printf(TEXT("No room on your belt (%d slots)."), Build->GetBeltCapacity()));
			return false;
		}
		if (!Build->SpendGold(Offer.Price))
		{
			return false;
		}
		Build->AddConsumable(Offer.Id);
		if (Def->IsHealing())
		{
			Build->NotifyDraughtBought();
		}
		ReportCombat(FString::Printf(TEXT("%s on your belt (%d)."), *Def->Name.ToString(), Build->CountConsumable(Offer.Id)));
		// Supplies stay on the shelf: buy another if you can carry it. Draughts get dearer each time.
		if (Build->CanCarry(Offer.Id))
		{
			Offer.Price = ShopPrice(BabelConsumables::Price(*Def, FloorIndex, Build->GetDraughtsBought()), Build);
			for (FBabelShopOffer& Other : ShopOffers)
			{
				const FBabelConsumableDef* OtherDef = Other.Kind == EBabelShopKind::Supply ? BabelConsumables::Find(Other.Id) : nullptr;
				if (OtherDef && OtherDef->IsHealing())
				{
					Other.Price = ShopPrice(BabelConsumables::Price(*OtherDef, FloorIndex, Build->GetDraughtsBought()), Build);
				}
			}
			return true;
		}
		break;
	}
	case EBabelShopKind::FateToken:
	{
		if (!Build->SpendGold(Offer.Price))
		{
			return false;
		}
		RerollsLeft = (RerollsLeft < 0 ? StartingRerolls(Build->GetFinalStats().Luck) : RerollsLeft) + 1;
		++FateTokensBought;
		ReportCombat(FString::Printf(TEXT("A fate token: %d rerolls left."), RerollsLeft));
		if (Player)
		{
			Player->ShowPopup(TEXT("+1 REROLL"), FString::Printf(TEXT("%d left"), RerollsLeft), FLinearColor(0.75f, 0.6f, 1.f));
		}
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::DiceRoll, FVector::ZeroVector, 1.1f);
		// Fate stays on the table, dearer every time.
		Offer.Price = ShopPrice(BabelEconomy::FateTokenPrice(FateTokensBought), Build);
		return true;
	}
	case EBabelShopKind::Relic:
	{
		const FBabelRelicDef* Def = BabelVault::Find(Offer.Id);
		if (!Def || !Build->QualifiesForRelic(Offer.Id))
		{
			ReportCombat(FString::Printf(TEXT("The vault stays shut: you need %s."), Def ? *Def->Requirement.DescribeMissing(Build->GetFinalStats()) : TEXT("more")));
			return false;
		}
		if (!Build->BuyRelic(Offer.Id, Offer.Price))
		{
			return false;
		}
		ReportCombat(FString::Printf(TEXT("RELIC  %s: %s"), *Def->Name.ToString(), *Def->Description.ToString()));
		if (Player)
		{
			Player->ShowPopup(Def->Name.ToString().ToUpper(), TEXT("from the vault"), FLinearColor(1.f, 0.75f, 0.3f));
		}
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 1.25f);
		break;
	}
	default:
	{
		if (Offer.Kind == EBabelShopKind::Blessing && !Build->Qualifies(Offer.Id))
		{
			ReportCombat(TEXT("That blessing isn't for you yet."));
			return false;
		}
		if (!Build->SpendGold(Offer.Price))
		{
			return false;
		}
		switch (Offer.Kind)
		{
		case EBabelShopKind::Draught:
			if (Player)
			{
				Player->Heal(Player->GetMaxHealth() * 0.5f);
			}
			ReportCombat(TEXT("The physician's draught: half your health back."));
			break;
		case EBabelShopKind::Tome:
			Build->BuyTome();
			ReportCombat(TEXT("A tome of mastery: +1 stat point."));
			break;
		case EBabelShopKind::Lesson:
			Build->AdvanceSkill(Offer.Id);
			ReportCombat(TEXT("A lesson: your skill grows."));
			break;
		case EBabelShopKind::Blessing:
			Build->AddAugment(Offer.Id);
			ReportCombat(TEXT("A blessing bought."));
			break;
		case EBabelShopKind::Ultimate:
			Build->SetUltimate(Offer.Id);
			ReportCombat(TEXT("A new ultimate."));
			break;
		default:
			break;
		}
		break;
	}
	}
	Offer.bSold = true;
	// Prices of other talismans may change now (components bought or used up).
	for (FBabelShopOffer& Other : ShopOffers)
	{
		if (!Other.bSold && Other.Kind == EBabelShopKind::Talisman)
		{
			Other.Price = ShopPrice(Build->GetTalismanPrice(Other.Id), Build);
		}
	}
	return true;
}

bool ABabelGameMode::IsShopOpen() const
{
	return Phase == EBabelRunPhase::Reward && RewardQueue.Num() > 0 && RewardQueue[0].Kind == EBabelRewardKind::Shop;
}

int32 ABabelGameMode::GetShopCursorStops() const
{
	const ABabelCharacter* Player = GetPlayerChampion();
	const UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	return ShopOffers.Num() + (Build ? Build->GetBag().Num() + Build->GetTalismans().Num() : 0);
}

void ABabelGameMode::MoveShopCursor(int32 Delta)
{
	const int32 Stops = GetShopCursorStops();
	if (Stops <= 0)
	{
		ShopCursor = 0;
		return;
	}
	ShopCursor = ((ShopCursor + Delta) % Stops + Stops) % Stops;
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::RewardPick, FVector::ZeroVector, 0.4f);
}

bool ABabelGameMode::ShopSellCurrent()
{
	ABabelCharacter* Player = GetPlayerChampion();
	UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	if (!IsShopOpen() || !Build)
	{
		return false;
	}
	const int32 PackIndex = ShopCursor - ShopOffers.Num();
	if (PackIndex < 0)
	{
		return false;
	}
	int32 Paid = 0;
	FString Name;
	if (Build->GetBag().IsValidIndex(PackIndex))
	{
		Name = Build->GetItemName(Build->GetBag()[PackIndex]);
		Paid = Build->SellBagItem(PackIndex);
	}
	else
	{
		const int32 TalismanIndex = PackIndex - Build->GetBag().Num();
		if (!Build->GetTalismans().IsValidIndex(TalismanIndex))
		{
			return false;
		}
		const FBabelTalismanDef* Def = BabelEconomyCatalog::FindTalisman(Build->GetTalismans()[TalismanIndex]);
		Name = Def ? Def->Name.ToString() : FString();
		Paid = Build->SellTalisman(TalismanIndex);
	}
	ReportCombat(FString::Printf(TEXT("Sold %s for %d gold (%d)."), *Name, Paid, Build->GetGold()));
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::GoldCoins, FVector::ZeroVector, 0.8f);
	// Selling a component changes recipe prices on the shelf.
	for (FBabelShopOffer& Other : ShopOffers)
	{
		if (!Other.bSold && Other.Kind == EBabelShopKind::Talisman)
		{
			Other.Price = ShopPrice(Build->GetTalismanPrice(Other.Id), Build);
		}
	}
	ShopCursor = FMath::Clamp(ShopCursor, 0, FMath::Max(0, GetShopCursorStops() - 1));
	return true;
}
