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

	/** Character sheet (C): offense per damage type, defense, gear, augments, modifier stack. */
	UFUNCTION(BlueprintCallable, Category = "Babel|HUD")
	void ToggleSheet() { bShowSheet = !bShowSheet; }

	/** The monster manual (M): one page per monster, arrows or d-pad to turn. */
	bool IsManualOpen() const { return bShowManual; }
	void SetManualOpen(bool bOpen) { bShowManual = bOpen; }
	void PageManual(int32 Delta);

	/** Which book is open: 0 the monster manual (M), 1 the grimoire (B): every spell and skill, by school. */
	int32 GetManualBook() const { return ManualBook; }
	void SetManualBook(int32 Book) { ManualBook = FMath::Clamp(Book, 0, 1); }

private:
	void DrawOrb(float CX, float CY, float Radius, float Fraction, const FLinearColor& Fill, const FString& Label);
	void DrawBossBar(ABabelCharacter* Rival, float SW);
	void DrawPopups();
	/** Small health/poise bars over each enemy, its wind-up's name, and "open" during its punish window. */
	void DrawEnemyBars();
	void DrawCombatLog(float SW, float SH);
	void DrawCentered(const FString& Text, const FLinearColor& Color, float CX, float Y, UFont* Font, float Scale = 1.f);
	void DrawSheet(ABabelCharacter* Champion, float SW, float SH);
	void DrawReward(ABabelCharacter* Champion, float SW, float SH);
	/** The Broker: five shelves and your pack, a cursor, and the full text of what it rests on. */
	void DrawShop(ABabelCharacter* Champion, float SW, float SH);
	/** The consumable belt over the health orb, with the draught cooldown. */
	void DrawBelt(ABabelCharacter* Champion, float SW, float SH);
	void DrawChampionSelect(float SW, float SH);
	void DrawPauseMenu(float SW, float SH);
	/** Dash pips, borrowed move, intrinsic readout and first-floor hints. */
	void DrawFlow(ABabelCharacter* Champion, float SW, float SH);
	void DrawRunEnd(float SW, float SH);
	/** Letterbox, title cards and stamps for the game mode's current moment (Game/BabelMoments). */
	void DrawMoment(float SW, float SH);
	/** A full-width bar for a boss: name, phase pips, and the threshold notches you're racing to. */
	void DrawBossBar(float SW, float SH);
	void DrawPanel(float X, float Y, float W, float H);
	float DrawLine(const FString& Text, const FLinearColor& Color, float X, float Y, UFont* Font = nullptr);
	/** The mouth (voiced syllables and the word they make) or the book's pages, with cooldowns and Cadence. */
	void DrawSpellBar(ABabelCharacter* Champion, float SW, float SH);
	void DrawManual(float SW, float SH);
	/** The grimoire: one page per school (circle, requirement, numbers, what it does, what you know) and the old words. */
	void DrawGrimoire(float SW, float SH);
	/** Breath, the Form, the Technique (block + light) and its cost, the Vow, and a Tolled mark's count. */
	void DrawDiscipline(ABabelCharacter* Champion, float SW, float SH);
	/** The heavy's coil: a meter under the champion with the two marks and the Perfect gleam. */
	void DrawChargeMeter(ABabelCharacter* Champion);
	/** The combo chain: hits, the variety tier, which kinds of link it holds, and the time before it drops. */
	void DrawCombo(ABabelCharacter* Champion, float SW, float SH);
	/** Danger you can't see: arrows at the screen edge for off-screen telegraphs, a mark over you when you're inside one. */
	void DrawThreats(ABabelCharacter* Champion, float SW, float SH);
	/** Omens you carry (Overwhelm count, a warm Grudge) and the habit the Tower has read. */
	void DrawOmens(ABabelCharacter* Champion, float SW, float SH);
	/** Wrap Text to lines no wider than Width (small font). */
	TArray<FString> Wrap(const FString& Text, float Width);

	bool bShowSheet = false;
	bool bShowManual = false;
	int32 ManualIndex = 0;
	int32 ManualBook = 0;
	int32 GrimoirePage = 0;
};
