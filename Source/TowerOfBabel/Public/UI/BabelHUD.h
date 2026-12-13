#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "BabelHUD.generated.h"

class ABabelCharacter;

/**
 * Canvas HUD laid out like the reference shots, with no UMG assets needed:
 * red health orb bottom-left, stamina orb bottom-right, rival bar top-centre,
 * floor title top-right, floating damage numbers with the dice breakdown.
 * Replace with a UMG widget once real art exists; keep the layout.
 */
UCLASS()
class TOWEROFBABEL_API ABabelHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawOrb(float CX, float CY, float Radius, float Fraction, const FLinearColor& Fill, const FString& Label);
	void DrawBossBar(ABabelCharacter* Rival, float SW);
	void DrawPopups();
	void DrawCombatLog(float SW, float SH);
	void DrawCentered(const FString& Text, const FLinearColor& Color, float CX, float Y, UFont* Font, float Scale = 1.f);
};
