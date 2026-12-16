#pragma once

#include "CoreMinimal.h"
#include "Characters/BabelCharacter.h"
#include "BabelPlayerCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

UENUM()
enum class EBabelBufferedAction : uint8
{
	None,
	Light,
	Heavy,
	Dodge,
	WeaponArt,
	Skill1,
	Skill2,
	Skill3,
	Skill4,
	Borrowed,
	Spell,
	Technique
};

/**
 * Brawn Sterkfoot, the first playable champion. Fixed isometric camera, WASD/stick movement relative to
 * the camera, lock-on with strafing, hold-to-block, a short input buffer so presses during recovery are
 * not lost, and trauma-based camera shake on hits. Input actions are built in code so the demo runs with
 * no input assets; assign IA_/IMC_ assets on a Blueprint child to override.
 */
UCLASS()
class TOWEROFBABEL_API ABabelPlayerCharacter : public ABabelCharacter
{
	GENERATED_BODY()

public:
	ABabelPlayerCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual FVector GetAimInputDirection() const override;

	/** 0..1. Shake strength is trauma squared, so small hits barely move the camera and big ones jolt it. */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void AddTrauma(float Amount);

protected:
	virtual void BeginPlay() override;

	void BuildDefaultInput();

	void OnMove(const FInputActionValue& Value);
	void OnLight(const FInputActionValue& Value);
	/** Let go of light: stop the hold-to-repeat chain. */
	void OnLightReleased(const FInputActionValue& Value);
	/** Press heavy: start coiling a charge (or buffer a plain heavy if busy). Release fires it. */
	void OnHeavy(const FInputActionValue& Value);
	void OnHeavyReleased(const FInputActionValue& Value);
	/** Fire the coiled heavy with however long it was held. bForced: held past the limit. */
	void ReleaseHeavyCharge(bool bForced);
	void CancelHeavyCharge();
	/** Charge meter, gleam cue, over-hold; and hold-to-repeat light. */
	void TickAttackControls();
	/** Habits the Tower reads: held guard and keeping away build up here (dodges and words note themselves). */
	void TickHabits(float DeltaSeconds);
	EBabelAnswer AnnouncedHabit = EBabelAnswer::None;
	void OnDodge(const FInputActionValue& Value);
	/** Dodge held past SprintHoldDelay turns into a sprint once the roll ends; release to stop. */
	void OnDodgeHeld(const FInputActionValue& Value);
	void OnDodgeReleased(const FInputActionValue& Value);
	void OnWeaponArt(const FInputActionValue& Value);
	void OnBlockStarted(const FInputActionValue& Value);
	void OnBlockReleased(const FInputActionValue& Value);
	void OnToggleLock(const FInputActionValue& Value);
	void OnOption1(const FInputActionValue& Value) { ChooseOption(0); }
	void OnOption2(const FInputActionValue& Value) { ChooseOption(1); }
	void OnOption3(const FInputActionValue& Value) { ChooseOption(2); }
	void OnOption4(const FInputActionValue& Value) { ChooseOption(3); }
	void OnToggleSheet(const FInputActionValue& Value);
	/** Keys 1-4 / d-pad: pick a reward card between fights, use a skill during one. */
	void ChooseOption(int32 Index);
	void OnReroll(const FInputActionValue& Value);
	void OnUltimate(const FInputActionValue& Value);
	void OnBorrowed(const FInputActionValue& Value);
	void OnPause(const FInputActionValue& Value);
	// Magic: Z, X, V voice Ash, Hush, Gale (or cast pages 1-3); G speaks (or casts page 4). Right stick flicks too.
	void OnSyllable1(const FInputActionValue& Value) { UseSpellKey(0); }
	void OnSyllable2(const FInputActionValue& Value) { UseSpellKey(1); }
	void OnSyllable3(const FInputActionValue& Value) { UseSpellKey(2); }
	void OnSpeak(const FInputActionValue& Value) { UseSpellKey(3); }
	void UseSpellKey(int32 Key);
	/** Letting go of a casting key ends a drawn word. */
	void OnSyllable1Released(const FInputActionValue& Value) { ReleaseSpellKey(0); }
	void OnSyllable2Released(const FInputActionValue& Value) { ReleaseSpellKey(1); }
	void OnSyllable3Released(const FInputActionValue& Value) { ReleaseSpellKey(2); }
	void OnSpeakReleased(const FInputActionValue& Value) { ReleaseSpellKey(3); }
	void ReleaseSpellKey(int32 Key);
	void OnToggleManual(const FInputActionValue& Value) { ToggleBook(0); }
	void OnToggleGrimoire(const FInputActionValue& Value) { ToggleBook(1); }
	/** H / gamepad A: drink a draught; with block held, use the selected belt item. At the Broker: sell. */
	void OnPotion(const FInputActionValue& Value);
	/** T: use the selected belt item. */
	void OnBelt(const FInputActionValue& Value);
	/** Open a book (0 manual, 1 grimoire), switch to it if the other is open, or close it. Pauses while open. */
	void ToggleBook(int32 Book);

	bool TryAction(EBabelBufferedAction Action);
	void Buffer(EBabelBufferedAction Action);
	void UpdateCamera(float DeltaSeconds);

	UFUNCTION()
	void HandleHitTaken(ABabelCharacter* Other, const FBabelDamageResult& Result, EBabelHitOutcome Outcome);

	UFUNCTION()
	void HandleHitLanded(ABabelCharacter* Other, const FBabelDamageResult& Result, EBabelHitOutcome Outcome);

	UFUNCTION()
	void HandlePerfectDodge();

	/** Camera kick sized to the move: leaps and slams shake, blinks punch the FOV, cries thump. */
	virtual void OnSpecialMoveReleased(const FBabelWeaponArt& Move) override;
	virtual void OnImpactKick(float Amount) override { AddTrauma(Amount); }

	FVector CameraRelative(const FVector2D& Input) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	/** Max shake offset in cm at full trauma. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float MaxShakeOffset = 18.f;

	UPROPERTY(EditAnywhere, Category = "Camera")
	float MaxShakeRoll = 1.5f;

	/** Trauma lost per second. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float TraumaDecay = 1.6f;

	/** When locked on, the camera drifts this far toward the midpoint of the fight (0..1). */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float LockFraming = 0.35f;

	/** Optional assets. Left empty, the character builds its own actions and mapping. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LightAttackAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> HeavyAttackAction;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> WeaponArtAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> DodgeAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	float SprintHoldDelay = 0.3f;

	float DodgePressTime = -100.f;

	/** Radial stick dead zone. Keyboard input is unaffected (always full). */
	UPROPERTY(EditAnywhere, Category = "Input", meta = (ClampMin = "0", ClampMax = "0.5"))
	float StickDeadZone = 0.18f;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> BlockAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LockOnAction;

	/** Reward and menu choices 1-4 (also D-pad). These fire while the game is paused. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TArray<TObjectPtr<UInputAction>> OptionActions;

	/** Character sheet (C / Select). Fires while paused. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> SheetAction;

	/** Reroll the reward screen (R / gamepad X). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> RerollAction;

	/** F / left trigger: the ultimate. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> UltimateAction;

	/** E / left stick click: the move you borrowed from a rival. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> BorrowedAction;

	/** Z, X, V / right stick left, up, right: the three syllables (or book pages). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> SyllableActions;

	/** G / right stick down: speak the word (or the fourth page). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> SpeakAction;

	/** M: the monster manual. Fires while paused. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> ManualAction;

	/** B: the grimoire. Fires while paused. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> GrimoireAction;

	/** H / gamepad A: drink (sell at the Broker). */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PotionAction;

	/** T: the belt. */
	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BeltAction;

	/** Esc or P / Menu: pause. Fires while paused. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> PauseAction;

	/** How long a press is remembered if it could not fire yet. */
	UPROPERTY(EditAnywhere, Category = "Input")
	float InputBufferSeconds = 0.3f;

private:
	FVector2D LastMoveInput = FVector2D::ZeroVector;
	EBabelBufferedAction BufferedAction = EBabelBufferedAction::None;
	int32 BufferedSpellPage = -1;
	float BufferedAt = -100.f;
	bool bBlockHeld = false;
	/** Hades-style controls: hold light to keep swinging, hold heavy to charge. */
	bool bLightHeld = false;
	/** The spell key that cast the current word (-1: none held). */
	int32 HeldCastKey = -1;
	float LastLightRepeat = -100.f;
	bool bHeavyCharging = false;
	float HeavyChargeStart = 0.f;
	bool bChargeGleamCued = false;
	bool bChargeMarkCued = false;
	float Trauma = 0.f;
	float ShakeTime = 0.f;
	/** Degrees of zoom-in punch, springs back to 0. Perfect dodges and big hits. */
	float FovPunch = 0.f;
	float BaseFov = 35.f;
	FVector FramingOffset = FVector::ZeroVector;
	/** Last non-zero stick and when it was held: a flick-then-dash still goes where you flicked. */
	FVector2D LastHeldMoveInput = FVector2D::ZeroVector;
	float LastHeldMoveTime = -10.f;
	/** Camera feel: look-ahead along the run, arm length at rest, last dodge we punched for. */
	FVector LookAheadOffset = FVector::ZeroVector;
	float BaseArmLength = 1600.f;
	/** The boom's own pitch and lag (constructor or Blueprint), so the feel cvars fall back to what was authored. */
	float BaseBoomPitch = -45.f;
	float BaseLagSpeed = 8.f;
	bool bBaseLagEnabled = true;
	/** The arm length before moments scale it (moments are real-time curves, so they're applied on top). */
	float CameraArmSmoothed = 1600.f;
	/** Is the game holding input for a cinematic beat? */
	bool IsInputHeldByMoment() const;
	/** Moment camera: arm scale, focus pull and colour (applied every frame, real time). */
	void ApplyMomentCamera(float& InOutArm, FVector& InOutOffset);
	float PunchedDodgeTime = -100.f;
	/** The stick, or the last held direction if it was let go within the grace window. */
	FVector2D GetDodgeStick() const;
};
