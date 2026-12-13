#include "UI/BabelHUD.h"

#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Game/BabelGameMode.h"
#include "GameFramework/PlayerController.h"

namespace
{
	// Palette taken from the reference shots: soot black, blood red orb, iron grey orb, bone text, ember.
	const FLinearColor Soot(0.02f, 0.018f, 0.015f, 0.9f);
	const FLinearColor Iron(0.22f, 0.21f, 0.2f, 1.f);
	const FLinearColor Blood(0.55f, 0.04f, 0.03f, 1.f);
	const FLinearColor Stone(0.45f, 0.44f, 0.42f, 1.f);
	const FLinearColor Bone(0.93f, 0.88f, 0.78f, 1.f);
	const FLinearColor Gold(0.85f, 0.65f, 0.25f, 1.f);
	const FLinearColor Ember(0.95f, 0.35f, 0.08f, 1.f);
}

void ABabelHUD::DrawCentered(const FString& Text, const FLinearColor& Color, float CX, float Y, UFont* Font, float Scale)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	DrawText(Text, Color, CX - W * 0.5f, Y, Font, Scale);
}

void ABabelHUD::DrawOrb(float CX, float CY, float Radius, float Fraction, const FLinearColor& Fill, const FString& Label)
{
	// Rim, then the empty glass, then the liquid filled from the bottom up, one 2 px slice at a time.
	const float Rim = 6.f;
	const float Level = CY + Radius - 2.f * Radius * FMath::Clamp(Fraction, 0.f, 1.f);
	for (float Y = -Radius - Rim; Y <= Radius + Rim; Y += 2.f)
	{
		const float OuterHalf = FMath::Sqrt(FMath::Max(0.f, FMath::Square(Radius + Rim) - Y * Y));
		DrawRect(Iron, CX - OuterHalf, CY + Y, OuterHalf * 2.f, 2.f);

		if (FMath::Abs(Y) <= Radius)
		{
			const float Half = FMath::Sqrt(FMath::Max(0.f, Radius * Radius - Y * Y));
			const bool bFilled = CY + Y >= Level;
			// Darker towards the edges and bottom for a little depth.
			const float Shade = 0.65f + 0.35f * (1.f - FMath::Abs(Y) / Radius);
			const FLinearColor Color = bFilled ? Fill * Shade : Soot;
			DrawRect(FLinearColor(Color.R, Color.G, Color.B, 1.f), CX - Half, CY + Y, Half * 2.f, 2.f);
		}
	}
	// Glass highlight.
	DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), CX - Radius * 0.45f, CY - Radius * 0.7f, Radius * 0.5f, 4.f);
	DrawCentered(Label, Bone, CX, CY - 10.f, GEngine->GetMediumFont());
}

void ABabelHUD::DrawBossBar(ABabelCharacter* Rival, float SW)
{
	const float W = FMath::Min(560.f, SW * 0.4f);
	const float X = SW * 0.5f - W * 0.5f;
	const float Y = 52.f;
	const FString Title = FString::Printf(TEXT("RIVAL CHAMPION  -  %s"), *Rival->GetChampionName().ToString().ToUpper());
	DrawCentered(Title, Bone, SW * 0.5f, 18.f, GEngine->GetMediumFont());

	DrawRect(Iron, X - 4.f, Y - 4.f, W + 8.f, 22.f);
	DrawRect(Soot, X, Y, W, 14.f);
	const float Frac = Rival->GetHealth() / FMath::Max(1.f, Rival->GetMaxHealth());
	DrawRect(Blood, X, Y, W * Frac, 14.f);

	// Thin stamina and poise lines under the bar: see when the rival is gassed or about to break.
	const float SFrac = FMath::Clamp(Rival->GetStamina() / FMath::Max(1.f, Rival->GetMaxStamina()), 0.f, 1.f);
	DrawRect(Stone, X, Y + 16.f, W * SFrac, 2.f);
	const float PFrac = FMath::Clamp(Rival->GetPoise() / FMath::Max(1.f, Rival->GetMaxPoise()), 0.f, 1.f);
	DrawRect(Gold, X, Y + 20.f, W * PFrac, 2.f);

	if (Rival->HasStateTag(BabelTags::State_Staggered))
	{
		DrawCentered(TEXT("STAGGERED - RIPOSTE!"), Gold, SW * 0.5f, Y + 26.f, GEngine->GetSmallFont());
	}
}

void ABabelHUD::DrawPopups()
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	APlayerController* PC = GetOwningPlayerController();
	if (!GM || !PC)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	for (const FBabelHitPopup& Popup : GM->GetHitPopups())
	{
		const float Age = Now - Popup.Time;
		if (Age > 1.4f)
		{
			continue;
		}
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Popup.WorldLocation, Screen))
		{
			continue;
		}
		// Pop in large, settle, drift up and fade.
		const float Pop = Age < 0.08f ? 1.6f : 1.2f;
		const float Alpha = FMath::Clamp(1.f - (Age - 0.9f) / 0.5f, 0.f, 1.f);
		const float Rise = Age * 40.f;
		FLinearColor Head = Popup.Color;
		Head.A = Alpha;
		FLinearColor Sub = Bone;
		Sub.A = Alpha;
		DrawCentered(Popup.Headline, Head, Screen.X + 60.f, Screen.Y - Rise, GEngine->GetLargeFont(), Pop);
		DrawCentered(Popup.Breakdown, Sub, Screen.X + 60.f, Screen.Y - Rise + 34.f, GEngine->GetMediumFont());
	}
}

void ABabelHUD::DrawCombatLog(float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!GM)
	{
		return;
	}
	DrawText(GM->GetFloorTitle(), Bone, SW - 300.f, 18.f, GEngine->GetMediumFont());

	float Y = 60.f;
	for (const FBabelCombatLogLine& Line : GM->GetCombatLog())
	{
		DrawText(Line.Text, FLinearColor(Bone.R, Bone.G, Bone.B, 0.75f), SW - 520.f, Y, GEngine->GetSmallFont());
		Y += 16.f;
	}
	if (!GM->GetBanner().IsEmpty())
	{
		DrawCentered(GM->GetBanner(), Gold, SW * 0.5f, SH * 0.3f, GEngine->GetLargeFont());
	}
}

void ABabelHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}

	const float SW = Canvas->ClipX;
	const float SH = Canvas->ClipY;
	const float OrbR = FMath::Clamp(SH * 0.075f, 50.f, 90.f);

	ABabelCharacter* PlayerChar = Cast<ABabelCharacter>(GetOwningPawn());
	ABabelCharacter* Rival = nullptr;
	for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
	{
		if (*It != PlayerChar && It->GetTeam() != 0 && !It->IsDead())
		{
			Rival = *It;
			break;
		}
	}

	if (PlayerChar)
	{
		const float OrbY = SH - OrbR - 30.f;
		DrawOrb(SW * 0.5f - 330.f, OrbY, OrbR, PlayerChar->GetHealth() / FMath::Max(1.f, PlayerChar->GetMaxHealth()), Blood,
			FString::Printf(TEXT("%.0f/%.0f"), PlayerChar->GetHealth(), PlayerChar->GetMaxHealth()));
		DrawOrb(SW * 0.5f + 330.f, OrbY, OrbR, PlayerChar->GetStamina() / FMath::Max(1.f, PlayerChar->GetMaxStamina()), Stone,
			FString::Printf(TEXT("%.0f/%.0f"), FMath::Max(0.f, PlayerChar->GetStamina()), PlayerChar->GetMaxStamina()));

		// Action bar between the orbs: attacks with their dice, dodge, block, lock-on.
		const FBabelAttack& L = PlayerChar->GetAttack(false);
		const FBabelAttack& H = PlayerChar->GetAttack(true);
		const FString Slots[] = {
			FString::Printf(TEXT("LMB %d+%dd%d"), L.BaseDamage, L.DiceCount, L.DiceSides),
			FString::Printf(TEXT("RMB %d+%dd%d"), H.BaseDamage, H.DiceCount, H.DiceSides),
			TEXT("SPACE Dodge"),
			TEXT("SHIFT Block"),
			PlayerChar->IsLockedOn() ? TEXT("TAB Unlock") : TEXT("TAB Lock")
		};
		constexpr int32 NumSlots = UE_ARRAY_COUNT(Slots);
		const float SlotW = 96.f;
		const float BarX = SW * 0.5f - SlotW * NumSlots * 0.5f;
		const float BarY = SH - 70.f;
		DrawRect(Soot, BarX - 6.f, BarY - 6.f, SlotW * NumSlots + 12.f, 46.f);
		for (int32 i = 0; i < NumSlots; ++i)
		{
			const bool bActive = (i == 3 && PlayerChar->HasStateTag(BabelTags::State_Blocking)) || (i == 4 && PlayerChar->IsLockedOn());
			DrawRect(bActive ? FLinearColor(0.35f, 0.28f, 0.12f, 1.f) : Iron, BarX + i * SlotW + 2.f, BarY, SlotW - 4.f, 34.f);
			DrawCentered(Slots[i], Bone, BarX + i * SlotW + SlotW * 0.5f, BarY + 8.f, GEngine->GetSmallFont());
		}

		// Combo pips above the bar: which hit of the light chain comes next.
		const int32 ComboLen = PlayerChar->GetLightCombo().Num();
		for (int32 i = 0; i < ComboLen; ++i)
		{
			const bool bNext = i == PlayerChar->GetComboIndex();
			DrawRect(bNext ? Gold : Iron, BarX + i * 14.f, BarY - 12.f, 10.f, 4.f);
		}

		// Poise line under the stats text.
		const float PFrac = FMath::Clamp(PlayerChar->GetPoise() / FMath::Max(1.f, PlayerChar->GetMaxPoise()), 0.f, 1.f);
		DrawRect(Iron, SW * 0.5f - 120.f, BarY - 14.f, 240.f, 3.f);
		DrawRect(Gold, SW * 0.5f - 120.f, BarY - 14.f, 240.f * PFrac, 3.f);

		const FBabelStats& S = PlayerChar->GetStats();
		DrawCentered(FString::Printf(TEXT("%s   STR %d  DEX %d  INT %d  LUCK %d"),
			*PlayerChar->GetChampionName().ToString().ToUpper(), S.Strength, S.Dexterity, S.Intelligence, S.Luck),
			Gold, SW * 0.5f, BarY - 34.f, GEngine->GetSmallFont());

		// Lock-on marker: a small gold chevron above the locked target.
		if (ABabelCharacter* Locked = PlayerChar->GetLockTarget())
		{
			FVector2D Screen;
			if (GetOwningPlayerController() && GetOwningPlayerController()->ProjectWorldLocationToScreen(Locked->GetActorLocation() + FVector(0.f, 0.f, 150.f), Screen))
			{
				DrawCentered(TEXT("v"), Gold, Screen.X, Screen.Y - 10.f, GEngine->GetMediumFont(), 1.4f);
			}
		}
	}

	if (Rival)
	{
		DrawBossBar(Rival, SW);

		if (Rival->IsTelegraphing())
		{
			FVector2D Screen;
			const FVector Head = Rival->GetActorLocation() + FVector(0.f, 0.f, 130.f);
			if (GetOwningPlayerController() && GetOwningPlayerController()->ProjectWorldLocationToScreen(Head, Screen))
			{
				DrawCentered(TEXT("!"), Ember, Screen.X, Screen.Y - 30.f, GEngine->GetLargeFont(), 2.f);
			}
		}
	}

	DrawPopups();
	DrawCombatLog(SW, SH);
}
