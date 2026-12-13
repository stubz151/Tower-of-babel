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
	Dodge
};

/**
 * Brawn Sterkfoot, the first playable champion. Fixed isometric camera, WASD/stick movement
 * relative to the camera, and a short input buffer so presses during recovery are not lost.
 * Input actions are built in code so the demo runs with no input assets; swap in IA_/IMC_ assets later.
 */
UCLASS()
class TOWEROFBABEL_API ABabelPlayerCharacter : public ABabelCharacter
{
	GENERATED_BODY()

public:
	ABabelPlayerCharacter();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	void BuildDefaultInput();

	void OnMove(const FInputActionValue& Value);
	void OnLight(const FInputActionValue& Value);
	void OnHeavy(const FInputActionValue& Value);
	void OnDodge(const FInputActionValue& Value);

	bool TryAction(EBabelBufferedAction Action);
	void Buffer(EBabelBufferedAction Action);

	FVector CameraRelative(const FVector2D& Input) const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	/** Optional assets. Left empty, the character builds its own actions and mapping. */
	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> LightAttackAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> HeavyAttackAction;

	UPROPERTY(EditAnywhere, Category = "Input")
	TObjectPtr<UInputAction> DodgeAction;

	/** How long a press is remembered if it could not fire yet. */
	UPROPERTY(EditAnywhere, Category = "Input")
	float InputBufferSeconds = 0.3f;

private:
	FVector2D LastMoveInput = FVector2D::ZeroVector;
	EBabelBufferedAction BufferedAction = EBabelBufferedAction::None;
	float BufferedAt = -100.f;
};
