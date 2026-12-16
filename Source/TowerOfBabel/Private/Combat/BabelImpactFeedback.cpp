// Tower of Babel combat demo.

#include "Combat/BabelImpactFeedback.h"
#include "Core/BabelPerf.h"
#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Game/BabelGameMode.h"

// --- Flash actor ------------------------------------------------------------------------------------------------

ABabelImpactFlash::ABabelImpactFlash()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetCanBeDamaged(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetCastShadows(false); // a shadowed light per hit is the expensive part; the flash doesn't need one
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->bUseInverseSquaredFalloff = true;
	Light->SetIntensity(0.f);
	RootComponent = Light;
}

void ABabelImpactFlash::Setup(const FLinearColor& Color, float Intensity, float Radius, float Duration)
{
	PeakIntensity = Intensity;
	Life = FMath::Max(0.03f, Duration);
	Age = 0.f;
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(Radius);
	Light->SetIntensity(PeakIntensity);
}

void ABabelImpactFlash::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Real time, so hit-stop and slow-mo don't freeze a flash on screen.
	const UWorld* World = GetWorld();
	Age += FMath::Min(World ? World->DeltaRealTimeSeconds : DeltaSeconds, 0.05f);
	const float T = FMath::Clamp(Age / Life, 0.f, 1.f);
	// Instant on, quadratic off: the eye reads the peak and the fall as one bright frame.
	Light->SetIntensity(PeakIntensity * FMath::Square(1.f - T));
	if (T >= 1.f)
	{
		Destroy();
	}
}

int32 ABabelImpactFlash::CountLive(const UWorld* World)
{
	int32 Count = 0;
	if (World)
	{
		for (TActorIterator<ABabelImpactFlash> It(const_cast<UWorld*>(World)); It; ++It)
		{
			if (IsValid(*It))
			{
				++Count;
			}
		}
	}
	return Count;
}

// --- Rules ------------------------------------------------------------------------------------------------------

namespace BabelImpact
{
	EBabelImpactKind KindFor(EBabelHitOutcome Outcome, bool bHeavy, bool bCrit)
	{
		switch (Outcome)
		{
		case EBabelHitOutcome::Blocked:     return EBabelImpactKind::Block;
		case EBabelHitOutcome::GuardBroken: return EBabelImpactKind::GuardBreak;
		case EBabelHitOutcome::Parried:     return EBabelImpactKind::Parry;
		case EBabelHitOutcome::Killed:      return EBabelImpactKind::Kill;
		default: break;
		}
		if (bCrit)
		{
			return EBabelImpactKind::Crit;
		}
		return bHeavy || Outcome == EBabelHitOutcome::Staggered || Outcome == EBabelHitOutcome::Riposte
			? EBabelImpactKind::Heavy : EBabelImpactKind::Hit;
	}

	float StrengthFor(EBabelImpactKind Kind, float Damage)
	{
		float Base = 0.6f + Damage / 25.f; // a 10 damage hit is 1.0, a 50 damage heavy is 2.6
		switch (Kind)
		{
		case EBabelImpactKind::Block:      Base = 0.7f; break;  // blocks are about the guard, not the number
		case EBabelImpactKind::Parry:      Base = 1.6f; break;
		case EBabelImpactKind::GuardBreak: Base = 1.8f; break;
		case EBabelImpactKind::Kill:       Base = FMath::Max(Base, 1.4f); break;
		case EBabelImpactKind::PhaseShift: Base = 3.f; break;
		default: break;
		}
		return FMath::Clamp(Base, 0.4f, 3.f);
	}

	FLinearColor FallbackColor(EBabelImpactKind Kind, EBabelDamageType Type)
	{
		switch (Kind)
		{
		case EBabelImpactKind::Block:      return FLinearColor(0.55f, 0.75f, 1.f);
		case EBabelImpactKind::GuardBreak: return FLinearColor(1.f, 0.55f, 0.3f);
		case EBabelImpactKind::Parry:      return FLinearColor(1.f, 0.92f, 0.6f);
		case EBabelImpactKind::Kill:       return FLinearColor(1.f, 0.25f, 0.15f);
		case EBabelImpactKind::PhaseShift: return FLinearColor(1.f, 0.42f, 0.12f);
		case EBabelImpactKind::Slam:       return FLinearColor(1.f, 0.6f, 0.3f);
		default: break;
		}
		switch (Type)
		{
		case EBabelDamageType::Crushing: return FLinearColor(1.f, 0.7f, 0.4f);
		case EBabelDamageType::Mystical: return FLinearColor(0.7f, 0.45f, 1.f);
		default:                         return FLinearColor(1.f, 0.85f, 0.65f);
		}
	}

	bool LeavesDecal(EBabelImpactKind Kind)
	{
		switch (Kind)
		{
		case EBabelImpactKind::Heavy:
		case EBabelImpactKind::Crit:
		case EBabelImpactKind::Kill:
		case EBabelImpactKind::Slam:
		case EBabelImpactKind::PhaseShift:
		case EBabelImpactKind::GuardBreak:
			return true;
		default:
			return false;
		}
	}

	FVector2D FlashShape(EBabelImpactKind Kind)
	{
		switch (Kind)
		{
		case EBabelImpactKind::Block:      return FVector2D(180.f, 260.f);
		case EBabelImpactKind::Parry:      return FVector2D(900.f, 420.f);
		case EBabelImpactKind::Crit:       return FVector2D(700.f, 380.f);
		case EBabelImpactKind::Heavy:      return FVector2D(500.f, 360.f);
		case EBabelImpactKind::GuardBreak: return FVector2D(650.f, 380.f);
		case EBabelImpactKind::Kill:       return FVector2D(600.f, 400.f);
		case EBabelImpactKind::Slam:       return FVector2D(900.f, 700.f);
		case EBabelImpactKind::PhaseShift: return FVector2D(2400.f, 1400.f);
		default:                           return FVector2D(260.f, 280.f);
		}
	}

	float FlashDuration(EBabelImpactKind Kind)
	{
		switch (Kind)
		{
		case EBabelImpactKind::PhaseShift: return 0.45f;
		case EBabelImpactKind::Slam:       return 0.2f;
		case EBabelImpactKind::Parry:      return 0.14f;
		default:                           return 0.08f;
		}
	}

	namespace
	{
		const UBabelImpactSet* FindImpactSet(const UWorld* World)
		{
			const ABabelGameMode* GM = World ? Cast<ABabelGameMode>(World->GetAuthGameMode()) : nullptr;
			return GM ? GM->ImpactSet.Get() : nullptr;
		}

		FVector ImpactFloorPoint(UWorld* World, const FVector& From)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(BabelImpactFloor), false);
			if (World->LineTraceSingleByChannel(Hit, From + FVector(0.f, 0.f, 50.f), From - FVector(0.f, 0.f, 400.f), ECC_WorldStatic, Params))
			{
				return Hit.ImpactPoint;
			}
			return FVector::ZeroVector;
		}
	}

	void Play(const UObject* WorldContext, const FBabelImpactRequest& Request)
	{
		SCOPE_CYCLE_COUNTER(STAT_BabelImpact);
		TRACE_CPUPROFILER_EVENT_SCOPE(BabelImpact_Play);

		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		if (!World || World->IsNetMode(NM_DedicatedServer))
		{
			return;
		}

		const UBabelImpactSet* Set = FindImpactSet(World);
		const FBabelImpactLook* Look = Set ? Set->Find(Request.Kind) : nullptr;
		const float Strength = FMath::Clamp(Request.Strength, 0.3f, 3.f);
		const FVector Dir = Request.Direction.GetSafeNormal();
		const FRotator Facing = Dir.IsNearlyZero() ? FRotator::ZeroRotator : Dir.Rotation();

		// Spark: the damage type's own burst for plain and heavy hits, the kind's burst for everything else.
		UNiagaraSystem* Spark = Look ? Look->Spark.Get() : nullptr;
		if (Set && (Request.Kind == EBabelImpactKind::Hit || Request.Kind == EBabelImpactKind::Heavy || Request.Kind == EBabelImpactKind::Crit))
		{
			if (const TObjectPtr<UNiagaraSystem>* ByType = Set->DamageTypeSparks.Find(Request.DamageType))
			{
				if (*ByType && (!Spark || Request.Kind != EBabelImpactKind::Crit))
				{
					Spark = ByType->Get();
				}
			}
		}
		if (Spark)
		{
			const float Scale = (Look ? Look->SparkScale : 1.f) * FMath::Lerp(0.8f, 1.4f, (Strength - 0.3f) / 2.7f);
			UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, Spark, Request.Location, Facing, FVector(Scale),
				true, true, ENCPoolMethod::AutoRelease);
		}

		// Decal: only for blows that should leave a mark.
		if (Look && Look->Decal && LeavesDecal(Request.Kind))
		{
			const FVector Floor = !Request.Floor.IsNearlyZero() ? Request.Floor : ImpactFloorPoint(World, Request.Location);
			if (!Floor.IsNearlyZero())
			{
				const float Radius = Look->DecalRadius * FMath::Sqrt(Strength);
				// Decals project along their X axis: point it down, spin it randomly so repeats don't tile.
				const FRotator Down(-90.f, FMath::FRandRange(0.f, 360.f), 0.f);
				UGameplayStatics::SpawnDecalAtLocation(World, Look->Decal, FVector(40.f, Radius, Radius), Floor, Down, Look->DecalLifetime);
			}
		}

		// Extra sound layer.
		if (Look && Look->Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(World, Look->Sound, Request.Location, FMath::Clamp(0.6f + 0.25f * Strength, 0.5f, 1.4f));
		}

		// Flash: always available, capped.
		const bool bFlash = Look ? Look->bFlash : true;
		const int32 Cap = Set ? Set->MaxLiveFlashes : 6;
		if (bFlash && Cap > 0 && ABabelImpactFlash::CountLive(World) < Cap)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector At = Request.Location - Dir * 25.f + FVector(0.f, 0.f, 20.f);
			if (ABabelImpactFlash* Flash = World->SpawnActor<ABabelImpactFlash>(At, FRotator::ZeroRotator, Params))
			{
				const FLinearColor Color = Look && Look->FlashColor != FLinearColor::Black ? Look->FlashColor : FallbackColor(Request.Kind, Request.DamageType);
				const FVector2D Shape = FlashShape(Request.Kind);
				Flash->Setup(Color, Shape.X * Strength, Shape.Y * FMath::Sqrt(Strength), FlashDuration(Request.Kind));
			}
		}
	}
}
