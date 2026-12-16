#include "Combat/BabelProjectile.h"
#include "Engine/World.h"
#include "Audio/BabelAudioSubsystem.h"

#include "Characters/BabelCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/BabelTags.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Game/BabelGameMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Progression/BabelBuildComponent.h"
#include "UObject/ConstructorHelpers.h"

ABabelProjectile::ABabelProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	RootComponent = Orb;
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (Sphere.Succeeded())
	{
		Orb->SetStaticMesh(Sphere.Object);
	}

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Orb);
	Glow->SetIntensityUnits(ELightUnits::Candelas);
	Glow->SetIntensity(12.f);
	Glow->SetAttenuationRadius(350.f);
	Glow->SetCastShadows(false);
}

void ABabelProjectile::Launch(const FBabelAttack& InHit, ABabelCharacter* InSource, int32 InTeam, const FVector& Direction, float InSpeed,
	float InHomingRate, ABabelCharacter* InHomingTarget, float InRadius)
{
	Hit = InHit;
	// The projectile handles parries itself, so the shooter is never staggered from across the room.
	Hit.bUnparryable = true;
	Source = InSource;
	Team = InTeam;
	Speed = InSpeed;
	HomingRate = InHomingRate;
	HomingTarget = InHomingTarget;
	Radius = InRadius;
	Velocity = Direction.GetSafeNormal2D() * Speed;
	SetActorScale3D(FVector(Radius / 50.f));
	SetActorRotation(Velocity.Rotation());
	bLaunched = true;
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::ProjectileFire, GetActorLocation(), FMath::Clamp(InRadius / 30.f, 0.6f, 1.3f));

	SetColor(Hit.DamageType == EBabelDamageType::Mystical ? FLinearColor(1.f, 0.55f, 0.15f) * 8.f : FLinearColor(0.9f, 0.85f, 0.7f) * 4.f);
}

void ABabelProjectile::SetColor(const FLinearColor& Color)
{
	if (UMaterialInterface* Base = Orb->GetMaterial(0))
	{
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		Orb->SetMaterial(0, MID);
	}
	Glow->SetLightColor(Color.GetClamped(0.f, 1.f));
}

void ABabelProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bLaunched)
	{
		return;
	}

	Age += DeltaSeconds;
	if (Age > Lifetime)
	{
		Pop();
		return;
	}

	// Homing: turn toward the target at a fixed rate, and stop turning when close so it can be sidestepped.
	if (HomingRate > 0.f && HomingTarget.IsValid() && !HomingTarget->IsDead())
	{
		const FVector To = HomingTarget->GetActorLocation() - GetActorLocation();
		if (To.Size2D() > HomingCutoffDistance)
		{
			const float CurrentYaw = Velocity.Rotation().Yaw;
			const float DesiredYaw = To.Rotation().Yaw;
			const float Delta = FMath::Clamp(FMath::FindDeltaAngleDegrees(CurrentYaw, DesiredYaw), -HomingRate * DeltaSeconds, HomingRate * DeltaSeconds);
			Velocity = FRotator(0.f, CurrentYaw + Delta, 0.f).Vector() * Speed;
		}
	}

	const FVector Start = GetActorLocation();
	const FVector End = Start + Velocity * DeltaSeconds;

	// Walls and pillars stop it.
	FHitResult WallHit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BabelProjectile), false, this);
	if (Source.IsValid())
	{
		Params.AddIgnoredActor(Source.Get());
	}
	if (GetWorld()->SweepSingleByChannel(WallHit, Start, End, FQuat::Identity, ECC_WorldStatic, FCollisionShape::MakeSphere(Radius * 0.5f), Params))
	{
		SetActorLocation(WallHit.Location);
		Pop();
		return;
	}
	SetActorLocation(End);
	SetActorRotation(Velocity.Rotation());

	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Victim = *It;
		if (Victim->IsDead() || Victim->GetTeam() == Team || PassedThrough.Contains(Victim))
		{
			continue;
		}
		const float Reach = Radius + Victim->GetCapsuleComponent()->GetScaledCapsuleRadius();
		if (FVector::DistSquared2D(Victim->GetActorLocation(), End) > FMath::Square(Reach))
		{
			continue;
		}

		const FVector ToProjectile = (End - Victim->GetActorLocation()).GetSafeNormal2D();
		const bool bFrontal = FVector::DotProduct(Victim->GetActorForwardVector(), ToProjectile) > 0.25f;

		// Dodged through: it keeps flying (and the dodge may count as perfect).
		if (Victim->HasStateTag(BabelTags::State_Invulnerable))
		{
			PassedThrough.Add(Victim);
			Victim->ReceiveHit(Source.IsValid() ? Source.Get() : Victim, Hit, &End);
			continue;
		}

		// Parried: destroyed, or with Mirror Ward, sent back.
		if (bFrontal && Victim->HasStateTag(BabelTags::State_Parrying))
		{
			if (Victim->GetBuild() && Victim->GetBuild()->HasAugment(EBabelAugmentEffect::MirrorWard) && !bReflected)
			{
				Reflect(Victim);
			}
			else
			{
				if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
				{
					GM->ReportHit(End + FVector(0.f, 0.f, 60.f), TEXT("DEFLECTED"), FString(), FLinearColor(0.85f, 0.9f, 1.f));
				}
				Pop();
			}
			return;
		}

		if (Source.IsValid())
		{
			Victim->ReceiveHit(Source.Get(), Hit, &End);
		}
		Pop();
		return;
	}
}

void ABabelProjectile::Reflect(ABabelCharacter* Parrier)
{
	bReflected = true;
	ABabelCharacter* Shooter = Source.Get();
	Team = Parrier->GetTeam();
	Source = Parrier;
	HomingTarget = Shooter;
	HomingRate = 360.f;
	Speed *= 1.4f;
	Age = 0.f;
	PassedThrough.Reset();

	// Mirror Ward: double damage on the way back.
	Hit.BaseDamage *= 2;
	Hit.DiceCount = FMath::Max(1, Hit.DiceCount) * 2;
	Hit.DisplayName = NSLOCTEXT("Babel", "Reflected", "Reflected bolt");

	const FVector Back = Shooter ? (Shooter->GetActorLocation() - GetActorLocation()) : -Velocity;
	Velocity = Back.GetSafeNormal2D() * Speed;
	SetColor(FLinearColor(0.3f, 0.65f, 1.f) * 8.f);

	if (ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		GM->ReportHit(GetActorLocation() + FVector(0.f, 0.f, 60.f), TEXT("MIRROR WARD"), TEXT("reflected x2"), FLinearColor(0.5f, 0.8f, 1.f));
	}
}

void ABabelProjectile::Pop()
{
	bLaunched = false;
	Destroy();
}
