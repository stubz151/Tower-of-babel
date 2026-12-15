#include "Animation/BabelProceduralAnimComponent.h"

#include "GameFramework/Actor.h"

void FBabelSpring::Step(float Target, float InStiffness, float DampingRatio, float DeltaSeconds)
{
	// Semi-implicit Euler in small sub-steps: stable at low frame rates and during hit-stop dilation.
	const float Damping = 2.f * DampingRatio * FMath::Sqrt(InStiffness);
	float Remaining = FMath::Min(DeltaSeconds, 0.1f);
	while (Remaining > 0.f)
	{
		const float Dt = FMath::Min(Remaining, 1.f / 120.f);
		const float Accel = InStiffness * (Target - Value) - Damping * Velocity;
		Velocity += Accel * Dt;
		Value += Velocity * Dt;
		Remaining -= Dt;
	}
}

UBabelProceduralAnimComponent::UBabelProceduralAnimComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UBabelProceduralAnimComponent::SetTarget(USceneComponent* InTarget)
{
	Target = InTarget;
	if (InTarget)
	{
		BasePose = InTarget->GetRelativeTransform();
	}
}

void UBabelProceduralAnimComponent::Flinch(FVector WorldDirection, float Strength)
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const FVector Local = Owner->GetActorTransform().InverseTransformVectorNoScale(WorldDirection.GetSafeNormal2D());
	const float S = FMath::Clamp(Strength, 0.f, 3.f);
	// Velocity kicks: the spring carries it out and back with overshoot.
	TiltX.Impulse(Local.X * FlinchDegrees * 14.f * S);
	TiltY.Impulse(Local.Y * FlinchDegrees * 14.f * S);
	ShoveX.Impulse(Local.X * FlinchDistance * 14.f * S);
	ShoveY.Impulse(Local.Y * FlinchDistance * 14.f * S);
	Squash.Impulse(-1.2f * S);
}

void UBabelProceduralAnimComponent::Strike(FVector WorldDirection, float Strength)
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const FVector Local = Owner->GetActorTransform().InverseTransformVectorNoScale(WorldDirection.GetSafeNormal2D());
	const float S = FMath::Clamp(Strength, 0.f, 3.f);
	TiltX.Impulse(Local.X * 220.f * S);
	TiltY.Impulse(Local.Y * 220.f * S);
	ShoveX.Impulse(Local.X * 500.f * S);
	ShoveY.Impulse(Local.Y * 500.f * S);
	Squash.Impulse(2.5f * S);
	Anticipation = 0.f;
}

void UBabelProceduralAnimComponent::Land(float Strength)
{
	Squash.Impulse(-3.5f * FMath::Clamp(Strength, 0.f, 3.f));
}

void UBabelProceduralAnimComponent::Topple(FVector WorldDirection)
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	const FVector Local = Owner->GetActorTransform().InverseTransformVectorNoScale(WorldDirection.GetSafeNormal2D());
	ToppleDir = FVector2D(Local.X, Local.Y).GetSafeNormal();
	if (ToppleDir.IsNearlyZero())
	{
		ToppleDir = FVector2D(-1.f, 0.f);
	}
	bToppling = true;
}

void UBabelProceduralAnimComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	USceneComponent* Comp = Target.Get();
	const AActor* Owner = GetOwner();
	if (!Comp || !Owner || DeltaTime <= 0.f)
	{
		return;
	}

	const FTransform ActorXf = Owner->GetActorTransform();
	const FVector Velocity = Owner->GetVelocity() * FVector(1.f, 1.f, 0.f);
	const FVector Accel = (Velocity - LastVelocity) / FMath::Max(DeltaTime, 1e-3f);
	LastVelocity = Velocity;

	// ---- Targets for the springs ----
	const FVector LocalAccel = ActorXf.InverseTransformVectorNoScale(Accel);
	float TargetTiltX = FMath::Clamp(LocalAccel.X / 2000.f, -1.f, 1.f) * LeanDegrees;
	float TargetTiltY = FMath::Clamp(LocalAccel.Y / 2000.f, -1.f, 1.f) * LeanDegrees;
	float TargetSquash = 0.f;

	// Bank into turns at speed, like a runner leaning round a corner (on top of the acceleration lean).
	TargetTiltY += Bank;

	// Wind-up: sink and lean back, slowly; the release is the Strike impulse.
	TargetTiltX -= Anticipation * 12.f;
	TargetSquash -= Anticipation * 0.12f;

	// Cast pose: lean over the hips, crouch low or stretch tall, twist the chest.
	TargetTiltX += CastLean * 14.f;
	TargetSquash += CastStretch * 0.14f - CastCrouch * 0.1f;

	// Stagger: dazed wobble.
	if (bStaggered)
	{
		StaggerTime += DeltaTime;
		TargetTiltX += FMath::Sin(StaggerTime * 9.f) * 6.f;
		TargetTiltY += FMath::Cos(StaggerTime * 7.f) * 6.f;
	}
	else
	{
		StaggerTime = 0.f;
	}

	TiltX.Step(TargetTiltX, Stiffness, DampingRatio, DeltaTime);
	TiltY.Step(TargetTiltY, Stiffness, DampingRatio, DeltaTime);
	ShoveX.Step(0.f, Stiffness, DampingRatio, DeltaTime);
	ShoveY.Step(0.f, Stiffness, DampingRatio, DeltaTime);
	Squash.Step(TargetSquash, Stiffness * 1.5f, DampingRatio * 0.8f, DeltaTime);
	Twist.Step(CastTwist * CastTwistDegrees, Stiffness * 1.2f, DampingRatio, DeltaTime);

	// ---- Walk bob ----
	float Bob = 0.f;
	float Sway = 0.f;
	const float Speed = Velocity.Size();
	if (bBob && Speed > 20.f)
	{
		StepPhase += Speed / 100.f * StepsPerMetre * PI * DeltaTime;
		Bob = FMath::Abs(FMath::Sin(StepPhase)) * BobHeight * FMath::Clamp(Speed / 400.f, 0.f, 1.f);
		Sway = FMath::Sin(StepPhase) * 3.f * FMath::Clamp(Speed / 400.f, 0.f, 1.f);
	}

	// ---- Death topple: fall over 0.5 s, then stay ----
	if (bToppling)
	{
		ToppleAlpha = FMath::Min(1.f, ToppleAlpha + DeltaTime / 0.5f);
	}
	const float ToppleDeg = 80.f * (ToppleAlpha * ToppleAlpha);

	// ---- Compose ----
	const FVector2D Tilt(FMath::Clamp(TiltX.Value, -35.f, 35.f) + ToppleDir.X * ToppleDeg, FMath::Clamp(TiltY.Value, -35.f, 35.f) + ToppleDir.Y * ToppleDeg + Sway);
	const float TiltDeg = Tilt.Size();
	FQuat TiltQuat = FQuat::Identity;
	if (TiltDeg > KINDA_SMALL_NUMBER)
	{
		// Rotate the body's up axis toward the tilt direction (top of the body moves that way).
		const FVector LeanDir(Tilt.X / TiltDeg, Tilt.Y / TiltDeg, 0.f);
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, LeanDir).GetSafeNormal();
		TiltQuat = FQuat(Axis, FMath::DegreesToRadians(TiltDeg));
	}

	const float S = FMath::Clamp(Squash.Value, -0.35f, 0.35f) * SquashAmount;
	const FVector SquashScale(1.f - S * 0.5f, 1.f - S * 0.5f, 1.f + S);

	FTransform Pose = BasePose;
	// The target's origin is at the feet (skeletal meshes and the greybox body both), so rotating the
	// component in place pivots the body about its feet: the top leans, the feet stay planted.
	const FQuat TwistQuat(FVector::UpVector, FMath::DegreesToRadians(FMath::Clamp(Twist.Value, -45.f, 45.f)));
	Pose.SetRotation(TiltQuat * TwistQuat * BasePose.GetRotation());
	Pose.SetLocation(BasePose.GetLocation() + FVector(ShoveX.Value, ShoveY.Value, Bob + Lift));
	Pose.SetScale3D(BasePose.GetScale3D() * SquashScale);
	Comp->SetRelativeTransform(Pose);
}
