#include "Game/BabelGameMode.h"

#include "AI/BabelAIController.h"
#include "Characters/BabelEnemyCharacter.h"
#include "Characters/BabelPlayerCharacter.h"
#include "Combat/BabelTelegraphActor.h"
#include "Data/BabelEnemyCatalog.h"
#include "Game/BabelEncounter.h"
#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelRivalCharacter.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelSkillCatalog.h"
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
	EnemyClass = ABabelEnemyCharacter::StaticClass();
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
	Phase = EBabelRunPhase::Encounter;

	// Give the player pawn a moment to spawn and initialize its build.
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::StartFloor, 0.3f, false);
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
// Encounters: the floor's denizens come in waves, then the rival steps forward

void ABabelGameMode::StartFloor()
{
	AttackTokens.Reset();
	AliveEnemies.Reset();
	PendingSpawns = 0;
	PendingIds.Reset();
	WaveReserve.Reset();
	WaveIndex = 0;

	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		Player->ResetForDuel(true);
	}

	const bool bSummit = FloorIndex >= Floors.Num() - 1;
	if (bSummit || !EnemyClass)
	{
		NumWaves = 0;
		StartDuel();
		return;
	}

	Phase = EBabelRunPhase::Encounter;
	NumWaves = WavesPerFloor + (FloorIndex >= 4 ? 1 : 0);
	Banner = FString::Printf(TEXT("%s  -  %s"), *GetFloorTitle(), *GetFloor().Rule.ToString());
	ReportCombat(FString::Printf(TEXT("%s. %d waves, then a rival."), *GetFloorTitle(), NumWaves));
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnWave, 1.5f, false);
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
	WaveReserve = BabelEncounter::PlanWave(GetFloor().Force, Budget, RunRng);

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
	if (!bSummoned)
	{
		const FBabelEnemyDef* Def = BabelEnemyCatalog::FindEnemy(EnemyId);
		Enemy->SetAffixes(BabelEnemyCatalog::RollAffixes(Def && Def->bElite, FloorIndex, RunRng));
	}
	// Each floor: +15% health and +1 damage every two floors.
	Enemy->SetFloorScale(1.f + 0.15f * FloorIndex, FloorIndex / 2);
	UGameplayStatics::FinishSpawningActor(Enemy, Xf);
	AliveEnemies.Add(Enemy);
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
		ReportCombat(FString::Printf(TEXT("%s is destroyed."), *Enemy->GetChampionName().ToString()));
	}
	AliveEnemies.RemoveAll([](const TWeakObjectPtr<ABabelEnemyCharacter>& E) { return !E.IsValid() || E->IsDead(); });

	if (Phase != EBabelRunPhase::Encounter)
	{
		return;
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
	if (WaveIndex + 1 < NumWaves)
	{
		++WaveIndex;
		Banner = TEXT("WAVE CLEARED");
		GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::SpawnWave, WaveBreather, false);
		return;
	}

	// Floor cleared: a breather, then the rival.
	if (ABabelCharacter* Player = GetPlayerChampion())
	{
		Player->Heal(Player->GetMaxHealth() * WaveClearHealFraction);
	}
	Banner = TEXT("THE FLOOR FALLS SILENT.");
	GetWorldTimerManager().SetTimer(PhaseTimer, this, &ABabelGameMode::BeginSkillShrine, 1.6f, false);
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

		// Rivals climbed too: one skill pick per floor behind them, like the player.
		Build->AutoAdvanceSkills(FloorIndex + (bSummit ? 1 : 0), GetFloor().Force, RunRng);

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
		GetWorldTimerManager().ClearTimer(PhaseTimer);
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
		Phase = EBabelRunPhase::RunOver;
		Banner = FString::Printf(TEXT("%s has fallen on %s.   [1] Climb again"),
			*Victim->GetChampionName().ToString(), *GetFloor().Name.ToString());
		ReportCombat(Banner);
		return;
	}

	if (ABabelEnemyCharacter* Enemy = Cast<ABabelEnemyCharacter>(Victim))
	{
		OnEnemyDied(Enemy);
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

	QueueRuneIfPending(Build, RewardQueue.Num());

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
		FBabelRewardStep Step;
		Step.Kind = EBabelRewardKind::Skill;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Add(Step);
		}
	}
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
		Step.Options = Build->RollAugmentChoices(3, GetFloor().Force, RunRng);
		break;
	case EBabelRewardKind::Gear:
		Step.Options = Build->RollGearChoices(2, RunRng);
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
	if (Phase != EBabelRunPhase::Reward || RewardQueue.Num() == 0 || RerollsLeft <= 0)
	{
		return false;
	}
	const EBabelRewardKind Kind = RewardQueue[0].Kind;
	return Kind == EBabelRewardKind::Augment || Kind == EBabelRewardKind::Skill || Kind == EBabelRewardKind::Gear;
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
