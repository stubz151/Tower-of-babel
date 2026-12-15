#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BabelProceduralAnimComponent.generated.h"

/** A critically-damped-ish spring for one float. Plain struct so it is unit tested. */
struct TOWEROFBABEL_API FBabelSpring
{
	float Value = 0.f;
	float Velocity = 0.f;

	/** Stiffness in 1/s^2, Damping ratio (1 = no overshoot, < 1 = bouncy). */
	void Step(float Target, float Stiffness, float DampingRatio, float DeltaSeconds);
	void Impulse(float Amount) { Velocity += Amount; }
};

/**
 * Procedural secondary motion on top of whatever animation plays: lean into acceleration, bob while
 * walking (greybox bodies only), anticipation crouch during wind-ups, a stretch on the strike, a
 * spring-driven flinch away from hits, wobble while staggered, and a topple on death. Hades-style
 * punch comes from these springs: fast in, overshoot, settle.
 *
 * It drives one scene component's relative transform (the skeletal mesh on champions, the shape body
 * on enemies) and always returns it to the base pose it captured.
 */
UCLASS(ClassGroup = (Babel), meta = (BlueprintSpawnableComponent))
class TOWEROFBABEL_API UBabelProceduralAnimComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBabelProceduralAnimComponent();

	/** Pick what to move and capture its current relative transform as the rest pose. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void SetTarget(USceneComponent* InTarget);

	/** Hit from WorldDirection (pointing from the attacker to us). Strength ~1 for a normal hit, 2 for heavy. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void Flinch(FVector WorldDirection, float Strength = 1.f);

	/** 0..1 while winding up: crouch, lean back, swell. Set every frame by the owner; 0 to release. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void SetAnticipation(float Alpha) { Anticipation = FMath::Clamp(Alpha, 0.f, 1.f); }

	/** The release: stretch and lurch forward along WorldDirection. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void Strike(FVector WorldDirection, float Strength = 1.f);

	/** Squash on landing (leaps, big slams). */
	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void Land(float Strength = 1.f);

	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void SetStaggered(bool bOn) { bStaggered = bOn; }

	UFUNCTION(BlueprintCallable, Category = "Babel|Procedural Anim")
	void Topple(FVector WorldDirection);

	/**
	 * A cast pose from BabelCast (lean, twist, crouch, stretch), held while a special move runs without a
	 * montage. Springs chase it, so the snap through the release overshoots and settles. Zero to clear.
	 */
	void SetCastPose(float InLean, float InTwist, float InCrouch, float InStretch)
	{
		CastLean = InLean;
		CastTwist = InTwist;
		CastCrouch = InCrouch;
		CastStretch = InStretch;
	}

	/** Degrees the body twists at full cast twist. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float CastTwistDegrees = 28.f;

	/** Lift the body off the ground (leaps). World units. */
	void SetLift(float Height) { Lift = Height; }

	/** Bank into a turn, degrees (+ = lean right). Set every frame by the movement component. */
	void SetBank(float Degrees) { Bank = Degrees; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Walk bob and sway: on for greybox bodies, off when a real locomotion animation plays. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	bool bBob = true;

	/** Degrees of lean at full acceleration. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float LeanDegrees = 8.f;

	/** Degrees the body tips away from a normal hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float FlinchDegrees = 14.f;

	/** cm the body is shoved by a normal hit (springs back). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float FlinchDistance = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float Stiffness = 260.f;

	/** Below 1 overshoots: that wobble is what makes hits feel physical. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float DampingRatio = 0.45f;

	/** Steps per metre of travel for the bob. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float StepsPerMetre = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float BobHeight = 6.f;

	/** Scale of squash and stretch. 1 for greybox bodies, low for skinned characters. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Procedural Anim")
	float SquashAmount = 1.f;

private:
	TWeakObjectPtr<USceneComponent> Target;
	FTransform BasePose = FTransform::Identity;

	// Tilt: where the top of the body leans, in actor-local X/Y (cm-ish units turned into degrees).
	FBabelSpring TiltX, TiltY;
	// Positional shove, actor-local.
	FBabelSpring ShoveX, ShoveY;
	// Uniform squash: + = tall and thin, - = short and wide.
	FBabelSpring Squash;
	// Cast twist around the vertical axis, degrees.
	FBabelSpring Twist;
	float CastLean = 0.f;
	float CastTwist = 0.f;
	float CastCrouch = 0.f;
	float CastStretch = 0.f;

	FVector LastVelocity = FVector::ZeroVector;
	float Anticipation = 0.f;
	float StepPhase = 0.f;
	float Lift = 0.f;
	float Bank = 0.f;
	float StaggerTime = 0.f;
	float ToppleAlpha = 0.f;
	FVector2D ToppleDir = FVector2D::ZeroVector;
	bool bStaggered = false;
	bool bToppling = false;
};
