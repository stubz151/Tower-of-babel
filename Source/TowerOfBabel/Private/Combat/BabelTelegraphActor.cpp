#include "Combat/BabelTelegraphActor.h"
#include "Core/BabelPerf.h"
#include "Audio/BabelAudioSubsystem.h"
#include "Combat/BabelTelegraphRead.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "Components/CapsuleComponent.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "Progression/BabelBuildComponent.h"

TArray<TWeakObjectPtr<ABabelTelegraphActor>> ABabelTelegraphActor::Active;
bool ABabelTelegraphActor::bScrambleStyles = false;

ABabelTelegraphActor::ABabelTelegraphActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// Telegraphs keep filling during the player's hit-stop and the global slow-mo: that's the point of slow-mo.
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Outline = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Outline"));
	Outline->SetupAttachment(Root);
	Outline->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Outline->SetCastShadow(false);
	Outline->SetRelativeLocation(FVector(0.f, 0.f, 2.f));

	Fill = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Fill"));
	Fill->SetupAttachment(Root);
	Fill->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fill->SetCastShadow(false);
	Fill->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
}

void ABabelTelegraphActor::BeginPlay()
{
	Super::BeginPlay();
	Active.Add(this);

	// Unlit vertex colour reads best on a dark floor; fall back to the lit basic shape material.
	BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineDebugMaterials/VertexColorMaterial.VertexColorMaterial"));
	if (!BaseMaterial)
	{
		BaseMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (BaseMaterial)
	{
		OutlineMID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
		FillMID = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	}
}

void ABabelTelegraphActor::EndPlay(const EEndPlayReason::Type Reason)
{
	Active.RemoveAll([this](const TWeakObjectPtr<ABabelTelegraphActor>& T) { return !T.IsValid() || T.Get() == this; });
	Super::EndPlay(Reason);
}

void ABabelTelegraphActor::Setup(const FBabelShapeParams& InShape, float InDuration, const FBabelAttack& InHit, ABabelCharacter* InSource,
	int32 InOwnerTeam, EBabelTelegraphStyle InStyle, bool bInAutoDetonate, float InLingerSeconds)
{
	Shape = InShape;
	Duration = FMath::Max(0.05f, InDuration);
	Hit = InHit;
	Source = InSource;
	OwnerTeam = InOwnerTeam;
	// The Confusion lies about half the enemy telegraphs. Player zones and harmless markers stay honest.
	bScrambled = bScrambleStyles && InOwnerTeam != 0 && (InStyle == EBabelTelegraphStyle::Danger || InStyle == EBabelTelegraphStyle::Unblockable)
		&& FMath::RandBool();
	Style = InStyle;
	bAutoDetonate = bInAutoDetonate;
	LingerSeconds = InLingerSeconds;
	Elapsed = 0.f;
	bSetup = true;
	// Lingering ground with an element is a combo field, whoever laid it.
	// (The floor's own hazards set theirs in SetEnvironmental, which may come first.)
	if (!bEnvironmental)
	{
		ComboField = LingerSeconds > 0.f ? BabelCombo::FieldFromHit(Hit) : EBabelComboField::None;
	}

	if (Style == EBabelTelegraphStyle::Danger && Hit.bUnblockable)
	{
		Style = EBabelTelegraphStyle::Unblockable;
	}
	bLocked = true; // anything not aimed is committed from the start
	LastOutlineStep = -1;
	RebuildOutline();
	RebuildMesh(Fill, 0.f, StyleColor(), 0);

	// Each danger level has its own sound: you can hear an orange slam coming behind you.
	if (Style == EBabelTelegraphStyle::Unblockable)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::TelegraphUnblockable, GetActorLocation());
	}
	else if (Style == EBabelTelegraphStyle::Danger && Duration >= 0.3f)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::TelegraphDanger, GetActorLocation(), 0.8f);
	}
}

float ABabelTelegraphActor::GetFill() const
{
	return FMath::Clamp(Elapsed / Duration, 0.f, 1.f);
}

FLinearColor ABabelTelegraphActor::StyleColor() const
{
	EBabelTelegraphStyle Shown = Style;
	if (bScrambled)
	{
		Shown = Style == EBabelTelegraphStyle::Danger ? EBabelTelegraphStyle::Unblockable : EBabelTelegraphStyle::Danger;
	}
	return BabelTelegraphRead::StyleColor(Shown);
}

void ABabelTelegraphActor::SetTracking(bool bOn)
{
	bLocked = !bOn;
	LastOutlineStep = -1;
	RebuildOutline();
}

void ABabelTelegraphActor::MarkLocked()
{
	if (bLocked || bDetonated)
	{
		return;
	}
	bLocked = true;
	LastOutlineStep = -1;
	RebuildOutline();
}

void ABabelTelegraphActor::RebuildOutline()
{
	// The outline only changes in 12 brightness steps (and amber ones pulse), so this rarely rebuilds.
	EBabelTelegraphStyle Shown = Style;
	if (bScrambled)
	{
		Shown = Style == EBabelTelegraphStyle::Danger ? EBabelTelegraphStyle::Unblockable : EBabelTelegraphStyle::Danger;
	}
	const float Brightness = BabelTelegraphRead::OutlineBrightness(Shown, bLocked, Elapsed);
	const int32 Step = FMath::RoundToInt(Brightness * 12.f);
	if (Step == LastOutlineStep)
	{
		return;
	}
	LastOutlineStep = Step;
	const FLinearColor Edge = bHyperArmorRim && bLocked ? FLinearColor(1.f, 0.85f, 0.35f) : StyleColor();
	RebuildMesh(Outline, 1.f, Edge * (0.2f + 0.5f * Step / 12.f), 0);
}

void ABabelTelegraphActor::RebuildMesh(UProceduralMeshComponent* Mesh, float FillAmount, const FLinearColor& Color, int32 Section)
{
	if (!Mesh)
	{
		return;
	}
	TArray<FVector> Verts;
	TArray<int32> Tris;
	BabelShapes::BuildMesh(Shape, FillAmount, Verts, Tris);
	if (Verts.Num() == 0)
	{
		Mesh->ClearAllMeshSections();
		return;
	}

	TArray<FVector> Normals;
	Normals.Init(FVector::UpVector, Verts.Num());
	TArray<FVector2D> UV0;
	UV0.Init(FVector2D::ZeroVector, Verts.Num());
	TArray<FLinearColor> Colors;
	Colors.Init(Color, Verts.Num());
	TArray<FProcMeshTangent> Tangents;
	Tangents.Init(FProcMeshTangent(1.f, 0.f, 0.f), Verts.Num());

	Mesh->CreateMeshSection_LinearColor(Section, Verts, Tris, Normals, UV0, Colors, Tangents, /*bCreateCollision*/ false);

	UMaterialInstanceDynamic* MID = Mesh == Outline ? OutlineMID.Get() : FillMID.Get();
	if (MID)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color); // only the BasicShapeMaterial fallback reads this
		Mesh->SetMaterial(Section, MID);
	}
}

void ABabelTelegraphActor::Tick(float DeltaSeconds)
{
	SCOPE_CYCLE_COUNTER(STAT_BabelTelegraphTick);
	TRACE_CPUPROFILER_EVENT_SCOPE(STAT_BabelTelegraphTick);
	Super::Tick(DeltaSeconds);
	if (!bSetup)
	{
		return;
	}

	if (bDetonated)
	{
		if (FlashLeft > 0.f)
		{
			FlashLeft -= DeltaSeconds;
			if (FlashLeft <= 0.f && LingerSeconds <= 0.f)
			{
				Destroy();
				return;
			}
			if (FlashLeft <= 0.f)
			{
				// Becomes a smouldering hazard.
				RebuildMesh(Fill, 1.f, FLinearColor(0.8f, 0.2f, 0.02f) * 0.6f, 0);
				Outline->ClearAllMeshSections();
			}
		}
		else
		{
			TickLinger(DeltaSeconds);
		}
		return;
	}

	Elapsed += DeltaSeconds;
	const float Alpha = GetFill();
	RebuildOutline();

	// Rebuild the fill mesh in 40 steps, not every frame. Ease-in so the last moment reads as "now".
	const float Eased = Alpha * Alpha * (3.f - 2.f * Alpha);
	const int32 Step = FMath::RoundToInt(Eased * 40.f);
	if (Step != LastBuiltFillStep)
	{
		LastBuiltFillStep = Step;
		// Last 15% flashes toward white: the cue to dodge.
		const FLinearColor Color = BabelTelegraphRead::FillColor(StyleColor(), Alpha);
		RebuildMesh(Fill, Step / 40.f, Color * (Style == EBabelTelegraphStyle::Aim ? 0.6f : 0.9f), 0);
	}

#if ENABLE_DRAW_DEBUG
	// Crisp outline on top until real decals exist.
	const FVector O = GetActorLocation() + FVector(0.f, 0.f, 6.f);
	// Dim while the attacker still aims, bright once it commits (amber pulses).
	const FColor Edge = ((bHyperArmorRim ? FLinearColor(1.f, 0.8f, 0.25f) : StyleColor())
		* FMath::Max(0.3f, BabelTelegraphRead::OutlineBrightness(Style, bLocked, Elapsed))).ToFColor(true);
	const FVector Fwd = GetActorForwardVector();
	const FVector Right = GetActorRightVector();
	switch (Shape.Shape)
	{
	case EBabelTelegraphShape::Circle:
		DrawDebugCircle(GetWorld(), O, Shape.Radius, 48, Edge, false, -1.f, 0, 3.f, FVector::ForwardVector, FVector::RightVector, false);
		break;
	case EBabelTelegraphShape::Ring:
		DrawDebugCircle(GetWorld(), O, Shape.Radius, 64, Edge, false, -1.f, 0, 3.f, FVector::ForwardVector, FVector::RightVector, false);
		DrawDebugCircle(GetWorld(), O, Shape.InnerRadius, 48, FColor(120, 255, 160), false, -1.f, 0, 3.f, FVector::ForwardVector, FVector::RightVector, false);
		break;
	case EBabelTelegraphShape::Cone:
	{
		const FVector L = Fwd.RotateAngleAxis(-Shape.ConeHalfAngle, FVector::UpVector) * Shape.Radius;
		const FVector R = Fwd.RotateAngleAxis(Shape.ConeHalfAngle, FVector::UpVector) * Shape.Radius;
		DrawDebugLine(GetWorld(), O, O + L, Edge, false, -1.f, 0, 3.f);
		DrawDebugLine(GetWorld(), O, O + R, Edge, false, -1.f, 0, 3.f);
		break;
	}
	case EBabelTelegraphShape::Line:
	{
		const FVector W = Right * Shape.Width * 0.5f;
		const FVector L = Fwd * Shape.Length;
		DrawDebugLine(GetWorld(), O - W, O - W + L, Edge, false, -1.f, 0, 3.f);
		DrawDebugLine(GetWorld(), O + W, O + W + L, Edge, false, -1.f, 0, 3.f);
		DrawDebugLine(GetWorld(), O - W + L, O + W + L, Edge, false, -1.f, 0, 3.f);
		break;
	}
	}
#endif

	if (bAutoDetonate && Elapsed >= Duration)
	{
		Detonate();
	}
}

int32 ABabelTelegraphActor::Detonate()
{
	if (bDetonated)
	{
		return 0;
	}
	bDetonated = true;
	FlashLeft = ImpactFlashTime;
	RebuildMesh(Fill, 1.f, FLinearColor(1.f, 0.95f, 0.85f), 0);

	int32 NumHit = 0;
	const bool bHarmless = Style == EBabelTelegraphStyle::Spawn || Style == EBabelTelegraphStyle::Aim;
	ABabelCharacter* Attacker = Source.Get();
	if (bEnvironmental && !bHarmless)
	{
		NumHit = HitEnvironmental(EnvDamage, true);
	}
	else if (!bHarmless && Attacker && (!Attacker->IsDead() || bOutlivesSource))
	{
		const FVector Origin = GetActorLocation();
		const FVector Forward = GetActorForwardVector();
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Victim = *It;
			if (Victim->IsDead() || Victim->GetTeam() == OwnerTeam)
			{
				continue;
			}
			const float BodyRadius = Victim->GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.6f;
			if (BabelShapes::IsInside(Shape, Origin, Forward, Victim->GetActorLocation(), BodyRadius))
			{
				// Area hits come from the shape's centre: block facing the slam, not the slammer.
				if (Victim->ReceiveHit(Attacker, Hit, &Origin))
				{
					++NumHit;
				}
			}
		}
	}
	// Big areas boom whether they hit or not: a miss should still feel like a near miss.
	const float Size = FMath::Max(Shape.Radius, Shape.Length * 0.5f);
	if (!bHarmless && Size >= 180.f)
	{
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::Explosion, GetActorLocation(), FMath::Clamp(Size / 320.f, 0.5f, 1.4f));
	}
	OnLanded.Broadcast(NumHit);
	return NumHit;
}

void ABabelTelegraphActor::TickLinger(float DeltaSeconds)
{
	LingerElapsed += DeltaSeconds;
	if (LingerElapsed >= LingerSeconds)
	{
		Destroy();
		return;
	}

	// Pulse so it reads as alive.
	const float Pulse = 0.45f + 0.15f * FMath::Sin(LingerElapsed * 8.f);
	if (FMath::RoundToInt(LingerElapsed * 10.f) % 2 == 0)
	{
		// Enemy hazards burn ember; a player's zone keeps its own colour.
		// Smouldering ground is a dull ember, never the bright red of a live wind-up.
		// A combo field wears its element's colour, dimmed, so you can read what a finisher would make of it.
		const FLinearColor Base = ComboField != EBabelComboField::None ? BabelCombo::FieldColor(ComboField) * (Style == EBabelTelegraphStyle::Ally ? 1.f : 0.6f)
			: (Style == EBabelTelegraphStyle::Ally ? StyleColor() : FLinearColor(0.55f, 0.16f, 0.03f));
		RebuildMesh(Fill, 1.f, Base * Pulse, 0);
	}

	if (LingerElapsed < NextLingerTick)
	{
		return;
	}
	NextLingerTick = LingerElapsed + LingerTickInterval;

	if (bEnvironmental)
	{
		const int32 NumBurned = HitEnvironmental(EnvLingerDamage, EnvStacks > 0 && FMath::RandBool());
		if (NumBurned > 0)
		{
			OnLingerTick.Broadcast(NumBurned);
		}
		return;
	}
	ABabelCharacter* Attacker = Source.Get();
	if (!Attacker || (Attacker->IsDead() && !bOutlivesSource))
	{
		return;
	}

	// Burn: a third of the hit, no poise, no push, can't be blocked or parried. Hazard Walker is immune.
	FBabelAttack Burn = Hit;
	if (bCustomLingerHit)
	{
		Burn = LingerHit;
	}
	else
	{
		Burn.DisplayName = NSLOCTEXT("Babel", "Burning", "Burning ground");
		Burn.BaseDamage = FMath::Max(1, Hit.BaseDamage / 3);
		Burn.DiceCount = 0;
		Burn.PoiseDamage = 0.f;
		Burn.Knockback = 0.f;
		Burn.bUnblockable = true;
		Burn.bUnparryable = true;
	}
	Burn.StunSeconds = 0.f; // the landing stuns; the ground after it never does
	Burn.bNoHitStop = true;
	int32 NumHit = 0;

	const FVector Origin = GetActorLocation();
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Victim = *It;
		if (Victim->IsDead() || Victim->GetTeam() == OwnerTeam)
		{
			continue;
		}
		if (Victim->GetBuild() && Victim->GetBuild()->HasAugment(EBabelAugmentEffect::HazardWalker))
		{
			continue;
		}
		if (BabelShapes::IsInside(Shape, Origin, GetActorForwardVector(), Victim->GetActorLocation(), 0.f))
		{
			if (Victim->ReceiveHit(Attacker, Burn, &Origin))
			{
				++NumHit;
			}
		}
	}
	if (NumHit > 0)
	{
		OnLingerTick.Broadcast(NumHit);
	}
}

void ABabelTelegraphActor::SetLingerHit(const FBabelAttack& InLingerHit)
{
	LingerHit = InLingerHit;
	bCustomLingerHit = true;
}

void ABabelTelegraphActor::Cancel()
{
	if (bDetonated)
	{
		return;
	}
	bDetonated = true;
	Destroy();
}

void ABabelTelegraphActor::SetEnvironmental(int32 InDamage, int32 InLingerDamage, EBabelStatus InStatus, int32 InStacks, const FString& InLabel)
{
	bEnvironmental = true;
	bOutlivesSource = true;
	EnvDamage = FMath::Max(0, InDamage);
	EnvLingerDamage = FMath::Max(0, InLingerDamage);
	EnvStatus = InStatus;
	EnvStacks = FMath::Max(0, InStacks);
	EnvLabel = InLabel;
	// The floor's own hazards are fields too, and anyone may use them: ember pools turn your leap into a comet.
	FBabelAttack AsHit;
	AsHit.OnHitStatus = FBabelStatusApplication::Make(InStatus, 1.f, 1);
	ComboField = InStatus != EBabelStatus::None ? BabelCombo::FieldFromHit(AsHit) : EBabelComboField::None;
}

void ABabelTelegraphActor::EndLinger()
{
	if (LingerSeconds > 0.f)
	{
		LingerSeconds = FMath::Min(LingerSeconds, LingerElapsed + 0.05f);
		ComboField = EBabelComboField::None;
	}
}

int32 ABabelTelegraphActor::HitEnvironmental(int32 Damage, bool bWithStatus)
{
	int32 NumHit = 0;
	const FVector Origin = GetActorLocation();
	const FVector Forward = GetActorForwardVector();
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		ABabelCharacter* Victim = *It;
		if (Victim->IsDead() || Victim->HasStateTag(BabelTags::State_Invulnerable))
		{
			continue;
		}
		if (Victim->GetBuild() && Victim->GetBuild()->HasAugment(EBabelAugmentEffect::HazardWalker))
		{
			continue;
		}
		const float BodyRadius = Victim->GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.6f;
		if (!BabelShapes::IsInside(Shape, Origin, Forward, Victim->GetActorLocation(), BodyRadius))
		{
			continue;
		}
		if (Damage > 0)
		{
			Victim->ApplyDirectDamage(Damage, nullptr, FString::Printf(TEXT("%d %s"), Damage, *EnvLabel), FLinearColor(1.f, 0.55f, 0.2f));
		}
		if (bWithStatus && EnvStatus != EBabelStatus::None && EnvStacks > 0 && !Victim->IsDead())
		{
			Victim->ApplyStatus(EnvStatus, EnvStacks, nullptr);
		}
		++NumHit;
	}
	return NumHit;
}
