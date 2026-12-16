// Floor rules: what makes each floor of the Tower fight differently. Part of ABabelGameMode.

#include "Game/BabelGameMode.h"
#include "Engine/World.h"

#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelCharacter.h"
#include "Combat/BabelTelegraphActor.h"
#include "Core/BabelTags.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace
{
	constexpr float RuleTick = 0.25f;
	constexpr int32 MaxEmberPools = 7;
	constexpr float EmberPoolLife = 11.f;
	constexpr float EmberSpreadAfter = 5.f;
	constexpr float RootWarnAfter = 1.0f;
	constexpr float RootAfter = 1.8f;
	constexpr float DecreeLength = 6.f;
	constexpr float DecreeEvery = 14.f;
}

EBabelFloorRule ABabelGameMode::GetFloorRule() const
{
	return GetFloor().RuleId;
}

EBabelDecree ABabelGameMode::GetActiveDecree() const
{
	return (GetWorld() && GetWorld()->GetTimeSeconds() < DecreeUntil) ? ActiveDecree : EBabelDecree::None;
}

float ABabelGameMode::GetDecreeTimeLeft() const
{
	return GetWorld() ? FMath::Max(0.f, DecreeUntil - GetWorld()->GetTimeSeconds()) : 0.f;
}

FString ABabelGameMode::DecreeName(EBabelDecree Decree)
{
	switch (Decree)
	{
	case EBabelDecree::Silence: return TEXT("SILENCE: no arts, skills or ultimates");
	case EBabelDecree::Fervor: return TEXT("FERVOR: every hit +3");
	case EBabelDecree::Stillness: return TEXT("STILLNESS: your dashes are taken");
	case EBabelDecree::Clarity: return TEXT("CLARITY: crit on 15+");
	default: return FString();
	}
}

void ABabelGameMode::StartFloorRule()
{
	GetWorldTimerManager().ClearTimer(FloorRuleTimer);
	for (const FEmberPool& P : EmberPools)
	{
		if (P.Pool.IsValid())
		{
			P.Pool->Destroy();
		}
	}
	EmberPools.Reset();
	StillTime.Reset();
	ActiveDecree = EBabelDecree::None;
	DecreeUntil = 0.f;

	const float Now = GetWorld()->GetTimeSeconds();
	NextHazardTime = Now + 6.f; // let the floor breathe before it bites
	ABabelTelegraphActor::bScrambleStyles = GetFloorRule() == EBabelFloorRule::Scramble;
	if (GetFloorRule() != EBabelFloorRule::None && (!Slice.bEnabled || Slice.bFloorRule))
	{
		GetWorldTimerManager().SetTimer(FloorRuleTimer, this, &ABabelGameMode::TickFloorRule, RuleTick, true);
	}
}

FVector ABabelGameMode::RandomArenaPoint(float MinFromPlayer, float MaxFromPlayer)
{
	const APawn* PlayerPawn = UGameplayStatics::GetPlayerPawn(this, 0);
	const FVector PlayerLoc = PlayerPawn ? PlayerPawn->GetActorLocation() * FVector(1.f, 1.f, 0.f) : FVector::ZeroVector;
	FVector P = PlayerLoc;
	for (int32 Try = 0; Try < 10; ++Try)
	{
		const float Angle = RunRng.FRandRange(0.f, 2.f * PI);
		const float Dist = RunRng.FRandRange(MinFromPlayer, MaxFromPlayer);
		P = PlayerLoc + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Dist;
		if (P.Size2D() < 1000.f) // stay on the arena floor
		{
			break;
		}
	}
	P.Z = 2.f;
	return P;
}

void ABabelGameMode::TickFloorRule()
{
	if (Phase != EBabelRunPhase::Encounter && Phase != EBabelRunPhase::Duel)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	switch (GetFloorRule())
	{
	case EBabelFloorRule::EmberPools:
	{
		EmberPools.RemoveAll([Now](const FEmberPool& P) { return !P.Pool.IsValid() || Now - P.SpawnedAt > EmberPoolLife + 2.f; });
		// Left alone, a pool spreads once to a neighbour.
		const int32 Existing = EmberPools.Num();
		for (int32 i = 0; i < Existing && EmberPools.Num() < MaxEmberPools; ++i)
		{
			FEmberPool& P = EmberPools[i];
			if (!P.bSpread && Now - P.SpawnedAt > EmberSpreadAfter && P.Pool.IsValid())
			{
				P.bSpread = true;
				const float Angle = RunRng.FRandRange(0.f, 2.f * PI);
				FVector At = P.Pool->GetActorLocation() + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 260.f;
				if (At.Size2D() < 1000.f)
				{
					SpawnEmberPool(At);
				}
			}
		}
		if (Now >= NextHazardTime && EmberPools.Num() < MaxEmberPools)
		{
			NextHazardTime = Now + 5.f;
			SpawnEmberPool(RandomArenaPoint(150.f, 700.f));
		}
		break;
	}
	case EBabelFloorRule::Roots:
	{
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* C = *It;
			if (C->IsDead())
			{
				StillTime.Remove(C);
				continue;
			}
			const bool bStill = C->GetVelocity().Size2D() < 30.f && !C->HasStateTag(BabelTags::State_Attacking)
				&& !C->HasStateTag(BabelTags::State_Staggered) && !C->IsTelegraphing();
			float& Time = StillTime.FindOrAdd(C);
			if (!bStill)
			{
				Time = 0.f;
				continue;
			}
			const float Before = Time;
			Time += RuleTick;
			if (Before < RootWarnAfter && Time >= RootWarnAfter)
			{
				ReportHit(C->GetActorLocation() + FVector(0.f, 0.f, 60.f), TEXT("vines stir..."), FString(), FLinearColor(0.35f, 0.7f, 0.3f));
				if (C->IsPlayerControlled())
				{
					UBabelAudioSubsystem::Play(this, EBabelSoundCue::RootsCreak, C->GetActorLocation());
				}
			}
			if (Time >= RootAfter)
			{
				C->ApplyStatus(EBabelStatus::Chill, 1, nullptr);
				ReportHit(C->GetActorLocation() + FVector(0.f, 0.f, 60.f), TEXT("ROOTED"), TEXT("move!"), FLinearColor(0.35f, 0.8f, 0.3f));
				Time = RootWarnAfter; // another stack every 0.8 s you stay put
			}
		}
		break;
	}
	case EBabelFloorRule::Beams:
		if (Now >= NextHazardTime)
		{
			NextHazardTime = Now + (Phase == EBabelRunPhase::Duel ? 8.f : 6.f);
			SpawnBeam();
		}
		break;
	case EBabelFloorRule::Decrees:
		// The Architect speaks over the rival's duel, and over its own judgement.
		if ((Phase == EBabelRunPhase::Duel || bBossFight) && Now >= NextHazardTime)
		{
			NextHazardTime = Now + DecreeEvery;
			SpeakDecree();
		}
		break;
	default:
		break;
	}
}

void ABabelGameMode::SpawnEmberPool(const FVector& At)
{
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), FVector(At.X, At.Y, 2.f),
		FRotator::ZeroRotator, Params);
	if (!T)
	{
		return;
	}
	FBabelShapeParams Shape;
	Shape.Shape = EBabelTelegraphShape::Circle;
	Shape.Radius = 150.f;
	// Rises over 1.5 s (orange: get out), lands for 5, then burns for the rest of its life.
	T->SetEnvironmental(5, 2, EBabelStatus::Burn, 1, TEXT("KILN FIRE"));
	T->Setup(Shape, 1.5f, FBabelAttack(), nullptr, -1, EBabelTelegraphStyle::Unblockable, true, EmberPoolLife);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::EmberIgnite, At, 0.9f);
	FEmberPool Pool;
	Pool.Pool = T;
	Pool.SpawnedAt = GetWorld()->GetTimeSeconds();
	EmberPools.Add(Pool);
}

void ABabelGameMode::SpawnBeam()
{
	// A lane of starlight across the whole arena, through a point near the player, at a random angle.
	const FVector Through = RandomArenaPoint(0.f, 250.f);
	const float Yaw = RunRng.FRandRange(0.f, 360.f);
	const FVector Dir = FRotator(0.f, Yaw, 0.f).Vector();
	const float Length = 2400.f;
	const FVector Start = Through - Dir * Length * 0.5f;

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), FVector(Start.X, Start.Y, 2.f),
		FRotator(0.f, Yaw, 0.f), Params);
	if (!T)
	{
		return;
	}
	FBabelShapeParams Shape;
	Shape.Shape = EBabelTelegraphShape::Line;
	Shape.Length = Length;
	Shape.Width = 170.f;
	T->SetEnvironmental(10 + 2 * FloorIndex, 0, EBabelStatus::None, 0, TEXT("STARLIGHT"));
	T->Setup(Shape, 1.4f, FBabelAttack(), nullptr, -1, EBabelTelegraphStyle::Unblockable, true, 0.f);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::BeamCharge, Through, 1.f);
}

void ABabelGameMode::SpeakDecree()
{
	const EBabelDecree Options[] = { EBabelDecree::Silence, EBabelDecree::Fervor, EBabelDecree::Stillness, EBabelDecree::Clarity };
	constexpr int32 NumOptions = UE_ARRAY_COUNT(Options);
	EBabelDecree Pick = Options[RunRng.RandRange(0, NumOptions - 1)];
	if (Pick == ActiveDecree)
	{
		Pick = Options[static_cast<int32>(Pick) % NumOptions]; // never the same twice running
	}
	ActiveDecree = Pick;
	DecreeUntil = GetWorld()->GetTimeSeconds() + DecreeLength;

	// Bind both duelists alike.
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* C = *It;
		if (C->IsDead())
		{
			continue;
		}
		FBabelMoveBuff Buff;
		Buff.Duration = DecreeLength;
		switch (Pick)
		{
		case EBabelDecree::Fervor:
			Buff.Label = NSLOCTEXT("Babel", "Fervor", "Fervor");
			Buff.FlatDamage = 3;
			C->AddBuff(Buff);
			break;
		case EBabelDecree::Clarity:
			Buff.Label = NSLOCTEXT("Babel", "Clarity", "Clarity");
			Buff.CritThresholdDrop = 5;
			C->AddBuff(Buff);
			break;
		case EBabelDecree::Stillness:
			C->DrainDashCharges();
			break;
		default:
			break;
		}
	}
	Banner = FString::Printf(TEXT("THE ARCHITECT DECREES  -  %s"), *DecreeName(Pick));
	ReportCombat(Banner);
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::DecreeToll, FVector::ZeroVector, 1.f);
	if (UBabelAudioSubsystem* Audio = GetWorld()->GetSubsystem<UBabelAudioSubsystem>())
	{
		Audio->DuckMusic(0.5f, 1.f);
	}
}
