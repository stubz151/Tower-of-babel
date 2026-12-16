#include "UI/BabelHUD.h"
#include "Engine/World.h"

#include "Core/BabelPerf.h"
#include "Core/BabelFeel.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/App.h"
#include "Game/BabelSaveGame.h"
#include "Game/BabelPaths.h"
#include "Data/BabelAugmentSlots.h"
#include "Data/BabelMasteries.h"
#include "Progression/BabelBuildProfile.h"
#include "Progression/BabelStatBreakpoints.h"
#include "Data/BabelBestiary.h"
#include "Magic/BabelSpellbookComponent.h"

#include "Characters/BabelCharacter.h"
#include "Characters/BabelEnemyCharacter.h"
#include "Core/BabelTags.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "EngineUtils.h"
#include "Data/BabelCatalog.h"
#include "Data/BabelSkillCatalog.h"
#include "Data/BabelAttunement.h"
#include "Data/BabelSpellcraft.h"
#include "Magic/BabelSpells.h"
#include "Data/BabelEnemyCatalog.h"
#include "Data/BabelEconomyCatalog.h"
#include "Data/BabelLoot.h"
#include "Data/BabelConsumables.h"
#include "Data/BabelVault.h"
#include "Data/BabelAugmentTree.h"
#include "Progression/BabelIntrinsics.h"
#include "Progression/BabelCrossroads.h"
#include "Game/BabelGameMode.h"
#include "UI/BabelPopupStyle.h"
#include "Combat/BabelDisciplineComponent.h"
#include "Combat/BabelAttackControls.h"
#include "Progression/BabelBuildComponent.h"
#include "GameFramework/PlayerController.h"
#include "Combat/BabelTelegraphActor.h"
#include "Combat/BabelTelegraphRead.h"
#include "Combat/BabelTelegraphShapes.h"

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
	const FLinearColor Dim(0.65f, 0.62f, 0.56f, 1.f);
	const FLinearColor Bad(0.95f, 0.3f, 0.25f, 1.f);
	const FLinearColor Good(0.55f, 0.9f, 0.45f, 1.f);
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
	const int32 RivalLevel = Rival->GetBuild() ? Rival->GetBuild()->GetLevel() : 1;
	const FString Title = FString::Printf(TEXT("RIVAL CHAMPION  -  %s  (LV %d)"), *Rival->GetChampionName().ToString().ToUpper(), RivalLevel);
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
		const EBabelPopupStyle Style = static_cast<EBabelPopupStyle>(Popup.Style);
		const float Age = Now - Popup.Time;
		if (Age < 0.f || Age > BabelPopups::Lifetime(Style))
		{
			continue;
		}
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Popup.WorldLocation, Screen))
		{
			continue;
		}
		// Knocked off the target: pop in oversized, snap back, fly up and out on an arc, fade.
		const float Alpha = BabelPopups::Alpha(Style, Age);
		const float Scale = BabelPopups::Scale(Style, Popup.Magnitude, Age);
		const FVector2D At = Screen + BabelPopups::Offset(Style, Popup.Seed, Age) + BabelPopups::Shiver(Style, Popup.Seed, Age);
		FLinearColor Head = Popup.Color;
		Head.A = Alpha;
		// A dark copy under the number so it reads on fire and on stone alike.
		const FLinearColor Under(0.f, 0.f, 0.f, 0.7f * Alpha);
		UFont* Font = Style == EBabelPopupStyle::Text ? GEngine->GetMediumFont() : GEngine->GetLargeFont();
		DrawCentered(Popup.Headline, Under, At.X + 2.f, At.Y + 2.f, Font, Scale);
		DrawCentered(Popup.Headline, Head, At.X, At.Y, Font, Scale);
		if (!Popup.Breakdown.IsEmpty())
		{
			// The dice stack sits under the number and fades in a beat later, once the pop has landed.
			FLinearColor Sub = Bone;
			Sub.A = Alpha * FMath::Clamp((Age - 0.12f) / 0.15f, 0.f, 1.f);
			float W = 0.f, H = 0.f;
			GetTextSize(Popup.Headline, W, H, Font, Scale);
			DrawCentered(Popup.Breakdown, Sub, At.X, At.Y + H + 2.f, GEngine->GetSmallFont(), 1.1f);
		}
	}

	// Multikill callout: a stamp under the top banner that pops with each kill in the chain.
	const float CalloutAge = Now - GM->GetCalloutTime();
	if (!GM->GetCalloutText().IsEmpty() && CalloutAge >= 0.f && CalloutAge < 1.6f)
	{
		const float A = FMath::Clamp(1.f - (CalloutAge - 1.1f) / 0.5f, 0.f, 1.f);
		const float Scale = (1.1f + 0.12f * FMath::Min(GM->GetCalloutCount(), 5)) * BabelMoments::StampScale(CalloutAge);
		const float CX = Canvas ? Canvas->ClipX * 0.5f : 960.f;
		const float CY = Canvas ? Canvas->ClipY * 0.17f : 180.f;
		const FLinearColor Col(1.f, FMath::Lerp(0.85f, 0.45f, FMath::Clamp((GM->GetCalloutCount() - 2) / 3.f, 0.f, 1.f)), 0.2f, A);
		DrawCentered(GM->GetCalloutText(), FLinearColor(0.f, 0.f, 0.f, 0.7f * A), CX + 3.f, CY + 3.f, GEngine->GetLargeFont(), Scale);
		DrawCentered(GM->GetCalloutText(), Col, CX, CY, GEngine->GetLargeFont(), Scale);
	}
}

void ABabelHUD::DrawCombatLog(float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!GM)
	{
		return;
	}
	DrawText(GM->GetFloorTitle(), Bone, SW - 380.f, 18.f, GEngine->GetMediumFont());
	const FString Sub = GM->GetPhase() == EBabelRunPhase::Encounter && GM->GetNumWaves() > 0
		? FString::Printf(TEXT("Wave %d of %d  -  %d left  -  then the rival"), GM->GetWaveIndex() + 1, GM->GetNumWaves(), GM->GetEnemiesRemaining())
		: GM->IsSlice() ? FString(TEXT("The duel"))
		: FString::Printf(TEXT("Rival %d of %d"), GM->GetFloorIndex() + 1, GM->GetNumFloors());
	DrawText(Sub, Dim, SW - 380.f, 40.f, GEngine->GetSmallFont());

	float Y = 64.f;
	for (const FBabelCombatLogLine& Line : GM->GetCombatLog())
	{
		DrawText(Line.Text.Left(90), FLinearColor(Bone.R, Bone.G, Bone.B, 0.75f), SW - 620.f, Y, GEngine->GetSmallFont());
		Y += 16.f;
	}
	const bool bMomentTitle = GM->IsMomentActive() && BabelMoments::TitleAlpha(GM->GetMoment().Kind, GM->GetMomentElapsed()) > 0.f;
	if (!bMomentTitle && !GM->GetBanner().IsEmpty() && (GM->GetPhase() == EBabelRunPhase::Duel || GM->GetPhase() == EBabelRunPhase::Encounter))
	{
		DrawCentered(GM->GetBanner(), Gold, SW * 0.5f, SH * 0.24f, GEngine->GetMediumFont());
	}
}

void ABabelHUD::DrawHUD()
{
	SCOPE_CYCLE_COUNTER(STAT_BabelHUD);
	TRACE_CPUPROFILER_EVENT_SCOPE(STAT_BabelHUD);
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
		if (*It != PlayerChar && It->GetTeam() != 0 && !It->IsDead() && !It->IsA<ABabelEnemyCharacter>())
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
		const FBabelWeaponArt& Art = PlayerChar->GetWeaponArt();
		const float ArtCooldown = PlayerChar->GetWeaponArtCooldownRemaining();
		const FString ArtSlot = !Art.IsValid() ? FString(TEXT("Q -"))
			: ArtCooldown > 0.f ? FString::Printf(TEXT("Q %.1fs"), ArtCooldown)
			: FString::Printf(TEXT("Q %s"), *Art.Name.ToString().Left(10));
		const FString Slots[] = {
			FString::Printf(TEXT("LMB %d+%dd%d"), L.BaseDamage, L.DiceCount, L.DiceSides),
			FString::Printf(TEXT("RMB %d+%dd%d"), H.BaseDamage, H.DiceCount, H.DiceSides),
			ArtSlot,
			TEXT("SPACE Dodge"),
			TEXT("SHIFT Block"),
			PlayerChar->IsLockedOn() ? TEXT("TAB Unlock") : TEXT("TAB Lock"),
			TEXT("C Sheet")
		};
		constexpr int32 NumSlots = UE_ARRAY_COUNT(Slots);
		const float SlotW = 92.f;
		const float BarX = SW * 0.5f - SlotW * NumSlots * 0.5f;
		const float BarY = SH - 70.f;
		DrawRect(Soot, BarX - 6.f, BarY - 6.f, SlotW * NumSlots + 12.f, 46.f);
		for (int32 i = 0; i < NumSlots; ++i)
		{
			// Slot 2 is the weapon art: gold when ready.
			const bool bActive = (i == 2 && Art.IsValid() && ArtCooldown <= 0.f)
				|| (i == 4 && PlayerChar->HasStateTag(BabelTags::State_Blocking)) || (i == 5 && PlayerChar->IsLockedOn());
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

		// Wrath ring under the health orb: fills from dealing and taking damage; F unleashes the ultimate.
		if (PlayerChar->HasUltimate())
		{
			const float WFrac = FMath::Clamp(PlayerChar->GetWrath() / BabelEconomy::MaxWrath, 0.f, 1.f);
			const bool bFull = PlayerChar->IsUltimateReady();
			const float WX = SW * 0.5f - 330.f - OrbR;
			const float WY = SH - 22.f;
			const float Pulse = bFull ? 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 6.f) : 1.f;
			const FLinearColor WrathEmber(0.95f * Pulse, 0.45f * Pulse, 0.1f, 1.f);
			DrawRect(Iron, WX, WY, OrbR * 2.f, 6.f);
			DrawRect(bFull ? WrathEmber : FLinearColor(0.6f, 0.25f, 0.08f, 1.f), WX, WY, OrbR * 2.f * WFrac, 6.f);
			DrawCentered(bFull ? FString::Printf(TEXT("F  %s"), *PlayerChar->GetUltimateMove().Name.ToString().ToUpper())
				: FString::Printf(TEXT("F  wrath %.0f%%"), WFrac * 100.f), bFull ? WrathEmber : Dim, WX + OrbR, WY - 16.f, GEngine->GetSmallFont());
		}

		// Purse under the stamina orb, with the streak that sweetens bounties.
		if (const UBabelBuildComponent* PurseBuild = PlayerChar->GetBuild())
		{
			const FString Purse = PurseBuild->GetKillStreak() >= 3
				? FString::Printf(TEXT("%d gold   streak x%d"), PurseBuild->GetGold(), PurseBuild->GetKillStreak())
				: FString::Printf(TEXT("%d gold"), PurseBuild->GetGold());
			DrawCentered(Purse, Gold, SW * 0.5f + 330.f, SH - 22.f, GEngine->GetSmallFont());
		}

		// Skill bar above it: the moves learned on this climb. Empty slots say the Tower has more to teach.
		{
			const UBabelBuildComponent* PlayerBuild = PlayerChar->GetBuild();
			const float SkillW = 150.f;
			const float SkillX = SW * 0.5f - SkillW * BabelSkills::MaxSlots * 0.5f;
			const float SkillY = BarY - 100.f;
			const EBabelComboField Underfoot = PlayerChar->GetComboFieldUnderfoot();
			for (int32 i = 0; i < BabelSkills::MaxSlots; ++i)
			{
				const float X = SkillX + i * SkillW + 2.f;
				const FBabelWeaponArt* Move = PlayerChar->GetSkill(i);
				if (!Move)
				{
					DrawRect(FLinearColor(0.08f, 0.075f, 0.07f, 0.7f), X, SkillY, SkillW - 4.f, 30.f);
					DrawCentered(FString::Printf(TEXT("%d  -"), i + 1), Dim, X + SkillW * 0.5f - 2.f, SkillY + 7.f, GEngine->GetSmallFont());
					continue;
				}
				const float Cooldown = PlayerChar->GetSkillCooldownRemaining(i);
				const bool bReady = Cooldown <= 0.f && PlayerChar->GetStamina() >= 10.f;
				DrawRect(bReady ? FLinearColor(0.12f, 0.16f, 0.3f, 1.f) : Iron, X, SkillY, SkillW - 4.f, 30.f);
				if (Cooldown > 0.f && Move->Cooldown > 0.f)
				{
					// The cooldown drains left to right like a sundial shadow.
					DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X, SkillY, (SkillW - 4.f) * FMath::Clamp(Cooldown / Move->Cooldown, 0.f, 1.f), 30.f);
				}
				const FBabelLearnedSkill* Learned = PlayerBuild && PlayerBuild->GetSkills().IsValidIndex(i) ? &PlayerBuild->GetSkills()[i] : nullptr;
				const FString Rank = Learned ? FString::Printf(TEXT(" r%d"), Learned->Rank) : FString();
				const FString Label = Cooldown > 0.f
					? FString::Printf(TEXT("%d  %.1fs"), i + 1, Cooldown)
					: FString::Printf(TEXT("%d  %s%s"), i + 1, *Move->Name.ToString().Left(14), *Rank);
				DrawCentered(Label, bReady ? Bone : Dim, X + SkillW * 0.5f - 2.f, SkillY + 7.f, GEngine->GetSmallFont());
				if (Learned && Learned->Rune != INDEX_NONE)
				{
					DrawRect(Gold, X, SkillY + 27.f, SkillW - 4.f, 3.f); // runed skills get a gold underline
				}
				// Combo fields: a tab in the field's colour on skills that lay one; standing in a field, every ready
				// finisher lights up with the combo it would make right now.
				const EBabelComboField Lays = BabelCombo::FieldForMove(*Move);
				if (Lays != EBabelComboField::None)
				{
					DrawRect(BabelCombo::FieldColor(Lays), X, SkillY, 5.f, 30.f);
				}
				const FBabelComboResult ComboNow = BabelCombo::Resolve(Underfoot, BabelCombo::FinisherForMove(*Move));
				if (ComboNow.IsValid() && bReady)
				{
					const FLinearColor FieldC = BabelCombo::FieldColor(Underfoot);
					DrawRect(FieldC, X, SkillY - 3.f, SkillW - 4.f, 3.f);
					DrawCentered(ComboNow.Name.ToUpper(), FieldC, X + SkillW * 0.5f - 2.f, SkillY - 34.f, GEngine->GetSmallFont(), 0.8f);
				}
				// MOBA verbs: banked charges as pips, an open recast as a draining bar and the next part's number.
				const int32 Charges = PlayerChar->GetSkillCharges(i);
				if (Charges >= 0)
				{
					for (int32 c = 0; c < Move->Charges; ++c)
					{
						DrawRect(c < Charges ? Gold : Soot, X + 3.f + c * 9.f, SkillY - 6.f, 7.f, 4.f);
					}
				}
				if (PlayerChar->IsSkillRecastOpen(i))
				{
					const float Left = PlayerChar->GetSkillRecastTimeLeft(i) / FMath::Max(0.1f, Move->RecastWindow);
					DrawRect(FLinearColor(1.f, 0.85f, 0.4f), X, SkillY - 6.f, (SkillW - 4.f) * Left, 4.f);
					DrawCentered(TEXT("AGAIN"), FLinearColor(1.f, 0.9f, 0.5f), X + SkillW * 0.5f - 2.f, SkillY - 20.f, GEngine->GetSmallFont(), 0.75f);
				}
			}
		}

		// Statuses and buffs on the player, above the stats line.
		FString PlayerStatus = PlayerChar->GetStatusEffects().Describe();
		for (const FBabelActiveBuff& Buff : PlayerChar->GetActiveBuffs())
		{
			PlayerStatus += FString::Printf(TEXT("%s%s %.0fs"), PlayerStatus.IsEmpty() ? TEXT("") : TEXT("   "), *Buff.Buff.Label.ToString(),
				FMath::Max(0.f, Buff.EndTime - GetWorld()->GetTimeSeconds()));
		}
		if (!PlayerStatus.IsEmpty())
		{
			DrawCentered(PlayerStatus, Ember, SW * 0.5f, BarY - 52.f, GEngine->GetSmallFont());
		}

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

	DrawEnemyBars();
	DrawBossBar(SW, SH);
	// Your champion's voice, as a subtitle above the action bar.
	const ABabelGameMode* VoiceGM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (VoiceGM && VoiceGM->GetBarkAlpha() > 0.f)
	{
		const float A = VoiceGM->GetBarkAlpha();
		DrawCentered(VoiceGM->GetBarkText(), FLinearColor(Bone.R, Bone.G, Bone.B, A), SW * 0.5f, SH * 0.74f, GEngine->GetMediumFont());
	}
	DrawPopups();
	DrawCombatLog(SW, SH);
	if (PlayerChar)
	{
		DrawFlow(PlayerChar, SW, SH);
	}

	// Perfect dodge: a cold flash at the screen edges while the world slows.
	if (PlayerChar)
	{
		const float Since = GetWorld()->GetTimeSeconds() - PlayerChar->GetLastPerfectDodgeTime();
		if (Since >= 0.f && Since < 0.35f)
		{
			const float A = 0.35f * (1.f - Since / 0.35f);
			const FLinearColor Frost(0.6f, 0.85f, 1.f, A);
			const float T = 26.f;
			DrawRect(Frost, 0.f, 0.f, SW, T);
			DrawRect(Frost, 0.f, SH - T, SW, T);
			DrawRect(Frost, 0.f, T, T, SH - 2.f * T);
			DrawRect(Frost, SW - T, T, T, SH - 2.f * T);
		}

		// Low health: a red vignette pulse so the player feels danger without reading the orb.
		const float HpFrac = PlayerChar->GetHealth() / FMath::Max(1.f, PlayerChar->GetMaxHealth());
		if (HpFrac < 0.3f && !PlayerChar->IsDead())
		{
			const float Pulse = (0.5f + 0.5f * FMath::Sin(GetWorld()->GetRealTimeSeconds() * 5.f)) * (0.3f - HpFrac) / 0.3f * 0.3f;
			const FLinearColor Red(0.6f, 0.f, 0.f, Pulse);
			DrawRect(Red, 0.f, 0.f, SW, 18.f);
			DrawRect(Red, 0.f, SH - 18.f, SW, 18.f);
			DrawRect(Red, 0.f, 18.f, 18.f, SH - 36.f);
			DrawRect(Red, SW - 18.f, 18.f, 18.f, SH - 36.f);
		}
	}

	if (const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		switch (GM->GetPhase())
		{
		case EBabelRunPhase::Reward:
			DrawReward(PlayerChar, SW, SH);
			break;
		case EBabelRunPhase::RunOver:
		case EBabelRunPhase::Victory:
			// Let the fall (or the win) land before the numbers come up.
			if (!GM->IsMomentActive() || GM->GetMomentElapsed() > 1.4f)
			{
				DrawRunEnd(SW, SH);
			}
			break;
		case EBabelRunPhase::ChampionSelect:
			DrawChampionSelect(SW, SH);
			break;
		default:
			break;
		}
		if (GM->IsPauseMenuOpen())
		{
			DrawPauseMenu(SW, SH);
		}
		else
		{
			// The coach: one tip at a time, on a dark band above the skill bar, fading in and out.
			const FString Tip = GM->GetCoachText();
			const float TipAlpha = GM->GetCoachAlpha();
			if (!Tip.IsEmpty() && TipAlpha > 0.f)
			{
				const float TipY = SH * 0.66f;
				DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f * TipAlpha), SW * 0.5f - 460.f, TipY - 8.f, 920.f, 34.f);
				DrawRect(FLinearColor(Gold.R, Gold.G, Gold.B, TipAlpha), SW * 0.5f - 460.f, TipY - 8.f, 3.f, 34.f);
				DrawCentered(Tip, FLinearColor(Bone.R, Bone.G, Bone.B, TipAlpha), SW * 0.5f, TipY, GEngine->GetSmallFont());
			}
		}
	}

	DrawMoment(SW, SH);

	// babel.ShowFeel: the live tuning values and what the frame is doing, top left.
	if (BabelFeel::ShowOverlay())
	{
		const float RealNow = GetWorld()->GetRealTimeSeconds();
		float FY = 120.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 16.f, FY - 6.f, 330.f, 230.f);
		DrawText(FString::Printf(TEXT("FEEL  %.1f ms  dilation %.2f  hit-stops/s %d"), FApp::GetDeltaTime() * 1000.0,
			GetWorldSettings() ? GetWorldSettings()->TimeDilation : 1.f, BabelFeel::HitStopsThisSecond(RealNow)), Gold, 24.f, FY, GEngine->GetSmallFont());
		FY += 18.f;
		for (const FString& Line : BabelFeel::Describe())
		{
			DrawText(Line, Bone, 24.f, FY, GEngine->GetSmallFont());
			FY += 16.f;
		}
		DrawText(TEXT("babel.Feel.Preset Snappy | Weighty | Default"), Dim, 24.f, FY + 4.f, GEngine->GetSmallFont());
	}

	if (bShowSheet)
	{
		DrawSheet(PlayerChar, SW, SH);
	}
	if (PlayerChar && !bShowManual)
	{
		DrawSpellBar(PlayerChar, SW, SH);
		DrawBelt(PlayerChar, SW, SH);
		DrawDiscipline(PlayerChar, SW, SH);
		DrawChargeMeter(PlayerChar);
		DrawCombo(PlayerChar, SW, SH);
		DrawOmens(PlayerChar, SW, SH);
		DrawThreats(PlayerChar, SW, SH);
	}
	if (bShowManual)
	{
		DrawManual(SW, SH);
	}
}

// =====================================================================================================================
// Magic and the monster manual
// =====================================================================================================================

TArray<FString> ABabelHUD::Wrap(const FString& Text, float Width)
{
	TArray<FString> Lines;
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Try = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		float W = 0.f, H = 0.f;
		GetTextSize(Try, W, H, GEngine->GetSmallFont());
		if (W > Width && !Line.IsEmpty())
		{
			Lines.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Try;
		}
	}
	if (!Line.IsEmpty())
	{
		Lines.Add(Line);
	}
	return Lines;
}

void ABabelHUD::DrawDiscipline(ABabelCharacter* Champion, float SW, float SH)
{
	const UBabelDisciplineComponent* Way = Champion->GetDiscipline();
	if (!Way || !Way->HasDiscipline())
	{
		return;
	}
	const FBabelDisciplineLoadout& L = Way->GetLoadout();
	const float X = 24.f;
	float Y = SH - 475.f;
	DrawRect(Soot, X - 8.f, Y - 8.f, 360.f, 108.f);

	// Breath: a bar with the half mark (where vows wake) and the technique's cost notched in.
	const float BarW = 300.f;
	const FLinearColor BreathColor = Way->GetBreath() >= BabelDiscipline::MaxBreath ? FLinearColor(1.f, 0.95f, 0.7f) : FLinearColor(0.85f, 0.75f, 0.5f);
	DrawText(TEXT("BREATH"), Dim, X, Y, GEngine->GetSmallFont());
	DrawRect(Iron, X + 58.f, Y + 3.f, BarW, 10.f);
	DrawRect(BreathColor, X + 58.f, Y + 3.f, BarW * Way->GetBreathFraction(), 10.f);
	DrawRect(Bone, X + 58.f + BarW * (BabelDiscipline::VowThreshold / BabelDiscipline::MaxBreath) - 1.f, Y + 1.f, 2.f, 14.f);
	if (Way->HasTechnique())
	{
		const float CostX = X + 58.f + BarW * FMath::Clamp(Way->GetTechniqueCost() / BabelDiscipline::MaxBreath, 0.f, 1.f);
		DrawRect(Way->CanAffordTechnique() ? Gold : Ember, CostX - 1.f, Y - 1.f, 2.f, 18.f);
	}
	Y += 22.f;

	if (const FBabelFormDef* F = BabelDiscipline::Find(L.Form))
	{
		DrawText(FString::Printf(TEXT("FORM  %s %d  -  every chain's last blow"), *F->Name.ToString(), L.FormRank), F->Color, X, Y, GEngine->GetSmallFont());
		Y += 16.f;
	}
	if (const FBabelTechniqueDef* T = BabelDiscipline::Find(L.Technique))
	{
		const bool bReady = Way->CanAffordTechnique();
		DrawText(FString::Printf(TEXT("BLOCK + LIGHT  %s %d  -  %d breath%s"), *T->Name.ToString(), L.TechniqueRank, FMath::RoundToInt(Way->GetTechniqueCost()),
			bReady ? TEXT("  READY") : TEXT("")), bReady ? T->Color : Dim, X, Y, GEngine->GetSmallFont());
		Y += 16.f;
	}
	if (const FBabelVowDef* V = BabelDiscipline::Find(L.Vow))
	{
		const bool bAwake = Way->GetBreath() >= BabelDiscipline::VowThreshold || L.Vow == EBabelVow::OpenEye;
		DrawText(V->Name.ToString(), bAwake ? V->Color : Dim, X, Y, GEngine->GetSmallFont());
		Y += 16.f;
	}
	if (const ABabelCharacter* Tolled = Way->GetTolled())
	{
		DrawText(FString::Printf(TEXT("TOLL  %d stored  -  rings in %.1fs"), Way->GetTollStored(), Way->GetTollTimeLeft()), Gold, X, Y, GEngine->GetSmallFont());
		// And over the marked body itself, so you know who to keep hitting.
		const FVector S = Project(Tolled->GetActorLocation() + FVector(0.f, 0.f, 170.f));
		if (S.Z > 0.f)
		{
			DrawCentered(FString::Printf(TEXT("TOLL %d"), Way->GetTollStored()), Gold, S.X, S.Y, GEngine->GetSmallFont());
		}
	}
}

void ABabelHUD::DrawCombo(ABabelCharacter* Champion, float SW, float SH)
{
	const FBabelComboChain& Chain = Champion->GetCombo();
	const float Now = GetWorld()->GetTimeSeconds();
	if (!Chain.IsAlive(Now) || Chain.Hits < 2)
	{
		return;
	}
	const int32 Tier = Chain.Tier();
	const float X = SW - 260.f;
	float Y = SH * 0.34f;
	const FLinearColor TierColor = Tier >= 4 ? FLinearColor(1.f, 0.95f, 0.7f) : (Tier >= 2 ? Gold : (Tier == 1 ? Bone : Dim));
	DrawText(FString::Printf(TEXT("%d HITS"), Chain.Hits), TierColor, X, Y, GEngine->GetLargeFont());
	Y += 34.f;
	if (Tier > 0)
	{
		DrawText(FString::Printf(TEXT("%s  +%d%%"), *BabelCombo::TierName(Tier).ToUpper(),
			FMath::RoundToInt((BabelCombo::DamageScaleFor(Tier) - 1.f) * 100.f)), TierColor, X, Y, GEngine->GetSmallFont());
	}
	else
	{
		DrawText(TEXT("mix it up: 3 kinds to flow"), Dim, X, Y, GEngine->GetSmallFont());
	}
	Y += 18.f;
	// One pip per kind of link: lit if this chain holds it. The empty ones are the hint.
	for (int32 i = 1; i < static_cast<int32>(EBabelComboLink::Count); ++i)
	{
		const EBabelComboLink Link = static_cast<EBabelComboLink>(i);
		const bool bLit = Chain.Uses(Link);
		const float PX = X + (i - 1) * 30.f;
		DrawRect(bLit ? TierColor : Iron, PX, Y, 26.f, 6.f);
		DrawText(BabelCombo::LinkName(Link).Left(3), bLit ? Bone : Dim, PX, Y + 8.f, GEngine->GetSmallFont(), 0.8f);
	}
	Y += 28.f;
	// The fuse: how long before the chain drops.
	const float Fuse = Chain.TimeLeft(Now) / BabelCombo::ChainWindow;
	DrawRect(Iron, X, Y, 236.f, 3.f);
	DrawRect(TierColor, X, Y, 236.f * Fuse, 3.f);
}

void ABabelHUD::DrawThreats(ABabelCharacter* Champion, float SW, float SH)
{
	if (Champion->IsDead())
	{
		return;
	}
	const FVector Me = Champion->GetActorLocation();
	float InsideFill = -1.f;
	FLinearColor InsideColor = FLinearColor::Red;
	for (const TWeakObjectPtr<ABabelTelegraphActor>& Weak : ABabelTelegraphActor::GetActive())
	{
		const ABabelTelegraphActor* T = Weak.Get();
		if (!T || T->HasDetonated() || T->GetOwnerTeam() == Champion->GetTeam() || !BabelTelegraphRead::IsHarmful(T->GetStyle()))
		{
			continue;
		}
		const FVector Origin = T->GetActorLocation();
		const float Fill = T->GetFill();
		const FLinearColor Color = T->GetShownColor();
		// Standing in it: remember the most urgent one for the mark over the champion's head.
		if (BabelShapes::IsInside(T->GetShape(), Origin, T->GetActorForwardVector(), Me, 0.f) && Fill > InsideFill)
		{
			InsideFill = Fill;
			InsideColor = Color;
		}
		// Forming off screen near you: an arrow on the edge, growing with the fill.
		if (FVector::Dist2D(Origin, Me) > BabelTelegraphRead::WarnRange)
		{
			continue;
		}
		const FVector S = Project(Origin);
		FVector2D Edge;
		float Angle = 0.f;
		const FVector2D Screen = S.Z > 0.f ? FVector2D(S.X, S.Y) : FVector2D(SW - S.X, SH - S.Y); // behind the camera: mirror
		if (!BabelTelegraphRead::EdgeArrow(Screen, FVector2D(SW, SH), BabelTelegraphRead::EdgeMargin, Edge, Angle))
		{
			continue;
		}
		const float Size = 14.f + 16.f * Fill;
		const FVector2D Dir(FMath::Cos(FMath::DegreesToRadians(Angle)), FMath::Sin(FMath::DegreesToRadians(Angle)));
		const FVector2D Side(-Dir.Y, Dir.X);
		const FVector2D Tip = Edge + Dir * Size * 0.5f;
		const FVector2D BackL = Edge - Dir * Size * 0.5f + Side * Size * 0.6f;
		const FVector2D BackR = Edge - Dir * Size * 0.5f - Side * Size * 0.6f;
		const FLinearColor ArrowColor = BabelTelegraphRead::FillColor(Color, Fill);
		AHUD::DrawLine(BackL.X, BackL.Y, Tip.X, Tip.Y, ArrowColor, 4.f);
		AHUD::DrawLine(BackR.X, BackR.Y, Tip.X, Tip.Y, ArrowColor, 4.f);
		AHUD::DrawLine(BackL.X, BackL.Y, BackR.X, BackR.Y, ArrowColor * 0.6f, 2.f);
	}

	// A mark over your head while you stand in a live shape: it brightens as the fill closes. No text: the
	// ground says what it is, this just makes sure you've noticed.
	if (InsideFill >= 0.f)
	{
		const FVector Head = Project(Me + FVector(0.f, 0.f, 150.f));
		if (Head.Z > 0.f)
		{
			const float Pulse = InsideFill > 0.6f ? 0.6f + 0.4f * FMath::Sin(GetWorld()->GetTimeSeconds() * 30.f) : 0.8f;
			DrawCentered(TEXT("!"), BabelTelegraphRead::FillColor(InsideColor, InsideFill) * Pulse, Head.X, Head.Y - 10.f,
				GEngine->GetLargeFont(), 1.f + 0.4f * InsideFill);
		}
	}
}

void ABabelHUD::DrawOmens(ABabelCharacter* Champion, float SW, float SH)
{
	// Read: the Tower has noticed what you lean on. Tell the player, and tell them how to change it.
	const EBabelAnswer Read = Champion->GetReadHabit();
	if (Read != EBabelAnswer::None)
	{
		const float Pulse = 0.75f + 0.25f * FMath::Sin(GetWorld()->GetTimeSeconds() * 3.f);
		DrawCentered(BabelEnemyIntent::ReadLine(Read), FLinearColor(0.78f, 0.6f, 1.f, Pulse), SW * 0.5f, 74.f, GEngine->GetSmallFont(), 0.9f);
	}

	// Omens that count: Overwhelm's next big blow, a Grudge waiting to be paid back.
	const float X = SW - 260.f;
	float Y = SH * 0.34f - 40.f;
	const int32 Left = Champion->GetOverwhelmLeft();
	if (Left > 0)
	{
		const bool bNext = Left == 1;
		DrawText(bNext ? TEXT("OVERWHELM NEXT") : FString::Printf(TEXT("overwhelm in %d"), Left), bNext ? FLinearColor(1.f, 0.55f, 0.25f) : Dim, X, Y, GEngine->GetSmallFont(), 0.9f);
		Y -= 16.f;
	}
	if (Champion->GetShield() > 0.f)
	{
		DrawText(FString::Printf(TEXT("SHIELD %.0f"), Champion->GetShield()), FLinearColor(0.75f, 0.85f, 1.f), X, Y, GEngine->GetSmallFont(), 0.9f);
		Y -= 16.f;
	}
	if (Champion->IsExposed())
	{
		DrawText(TEXT("BRANDED: you take +25% from everything"), FLinearColor(1.f, 0.45f, 0.15f), X, Y, GEngine->GetSmallFont(), 0.9f);
		Y -= 16.f;
	}
	const int32 Grudge = Champion->GetGrudgeBanked();
	if (Grudge > 0)
	{
		DrawText(FString::Printf(TEXT("GRUDGE +%d: hit back"), Grudge), FLinearColor(0.9f, 0.3f, 0.25f), X, Y, GEngine->GetSmallFont(), 0.9f);
	}
}

void ABabelHUD::DrawChargeMeter(ABabelCharacter* Champion)
{
	const bool bDrawing = Champion->IsDrawing();
	if (!Champion->IsChargingHeavy() && !bDrawing)
	{
		return;
	}
	const FVector S = Project(Champion->GetActorLocation() - FVector(0.f, 0.f, 110.f));
	if (S.Z <= 0.f)
	{
		return;
	}
	const float W = 90.f;
	const float X = S.X - W * 0.5f;
	const float Y = S.Y + 12.f;
	// One meter for both holds: the coiled heavy, and a word being drawn out.
	const float Meter = bDrawing ? Champion->GetDrawMeter() : Champion->GetHeavyChargeMeter();
	const bool bGleam = bDrawing ? Champion->IsDrawGleaming() : Champion->IsHeavyChargeGleaming();
	DrawRect(Soot, X - 2.f, Y - 2.f, W + 4.f, 10.f);
	const FLinearColor Fill = bGleam ? FLinearColor(1.f, 0.97f, 0.75f) : (Meter >= 1.f ? FLinearColor(1.f, 0.6f, 0.25f) : (Meter >= 0.5f ? Gold : Bone));
	DrawRect(Fill, X, Y, W * Meter, 6.f);
	// The two marks: Charged at half, Full at the end.
	if (!bDrawing)
	{
		DrawRect(Iron, X + W * 0.5f - 1.f, Y - 3.f, 2.f, 12.f);
	}
	DrawRect(Iron, X + W - 1.f, Y - 3.f, 2.f, 12.f);
	if (bGleam)
	{
		DrawCentered(TEXT("NOW"), FLinearColor(1.f, 0.97f, 0.75f), S.X, Y + 10.f, GEngine->GetSmallFont());
	}
}

void ABabelHUD::DrawSpellBar(ABabelCharacter* Champion, float SW, float SH)
{
	const UBabelSpellbookComponent* Book = Champion->GetSpellbook();
	if (!Book || !Book->HasMagic())
	{
		return;
	}
	const FBabelSchoolDef& School = BabelSpells::School(Book->GetSchool());
	const float X = 24.f;
	float Y = SH - 355.f;
	DrawRect(Soot, X - 8.f, Y - 8.f, 360.f, 250.f);
	DrawText(School.Name.ToString().ToUpper(), School.Color, X, Y, GEngine->GetSmallFont());
	Y += 18.f;

	if (Book->Crafts())
	{
		// The mouth: three slots, coloured by what's held. Then the word they make.
		const FBabelVoice& Voice = Book->GetVoice();
		for (int32 i = 0; i < FBabelVoice::Size; ++i)
		{
			const bool bHeld = Voice.Held.IsValidIndex(i);
			const FLinearColor C = bHeld ? BabelSpells::ElementColor(Voice.Held[i]) : Iron;
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), X + i * 40.f, Y, 34.f, 34.f);
			DrawRect(C, X + i * 40.f + 3.f, Y + 3.f, 28.f, 28.f);
			if (bHeld)
			{
				DrawCentered(BabelSpells::ElementName(Voice.Held[i]).Left(1), FLinearColor::Black, X + i * 40.f + 17.f, Y + 9.f, GEngine->GetSmallFont());
			}
		}
		const FName Word = Book->GetVoicedWord();
		const FBabelSpellWord* W = BabelSpells::FindWord(Word);
		const float Cd = W ? Book->GetWordCooldownRemaining(Word) : 0.f;
		const FString WordText = W ? (Cd > 0.f ? FString::Printf(TEXT("%s  %.1fs"), *W->Name.ToString(), Cd) : FString::Printf(TEXT("G  %s"), *W->Name.ToString()))
			: FString(TEXT("voice three"));
		const FLinearColor WordColor = !W ? Dim : (Cd > 0.f ? Dim : (Book->IsReadyFlashing(-1) ? Bone : BabelSpells::ElementColor(W->Element)));
		DrawText(WordText, WordColor, X + 130.f, Y + 9.f, GEngine->GetSmallFont());
		Y += 42.f;
		DrawText(FString::Printf(TEXT("Z Ash %d   X Hush %d   V Gale %d"), Book->GetRank(EBabelSpellElement::Ash), Book->GetRank(EBabelSpellElement::Hush),
			Book->GetRank(EBabelSpellElement::Gale)), Dim, X, Y, GEngine->GetSmallFont());
		Y += 16.f;
		if (Book->GetSchool() == EBabelSpellSchool::Weaver)
		{
			const int32 Max = Book->GetCadenceMax();
			for (int32 i = 0; i < Max; ++i)
			{
				DrawRect(i < Book->GetCadence() ? School.Color : Iron, X + i * 16.f, Y + 2.f, 12.f, 6.f);
			}
			DrawText(TEXT("cadence"), Dim, X + Max * 16.f + 6.f, Y - 3.f, GEngine->GetSmallFont());
		}
		else if (Book->GetSchool() == EBabelSpellSchool::Glyphwright)
		{
			DrawText(FString::Printf(TEXT("%d glyph%s armed  -  dash through to set off"), Book->GetLiveGlyphs(), Book->GetLiveGlyphs() == 1 ? TEXT("") : TEXT("s")),
				Dim, X, Y - 3.f, GEngine->GetSmallFont());
		}
		Y += 14.f;
	}
	else
	{
		static const TCHAR* Keys[4] = { TEXT("Z"), TEXT("X"), TEXT("V"), TEXT("G") };
		const TArray<FName>& Pages = Book->GetPages();
		for (int32 i = 0; i < Pages.Num() && i < 4; ++i)
		{
			const FBabelSpellWord* W = BabelSpells::FindWord(Pages[i]);
			if (!W)
			{
				continue;
			}
			const float Cd = Book->GetCooldownRemaining(i);
			const float Bonus = Book->GetPageBonus(i);
			FString Line = FString::Printf(TEXT("%s  %-12s %s"), Keys[i], *W->Name.ToString(), *BabelSpells::Spelling(*W));
			if (Bonus > 0.f) { Line += FString::Printf(TEXT("  +%d%%"), FMath::RoundToInt(Bonus * 100.f)); }
			if (Cd > 0.f) { Line += FString::Printf(TEXT("  %.1fs"), Cd); }
			DrawText(Line, Cd > 0.f ? Dim : (Book->IsReadyFlashing(i) ? Bone : BabelSpells::ElementColor(W->Element)), X, Y, GEngine->GetSmallFont());
			Y += 16.f;
		}
	}

	// The weapon's imbues, one line each.
	for (int32 s = 0; s < static_cast<int32>(EBabelImbueSlot::Count); ++s)
	{
		const EBabelImbueSlot Slot = static_cast<EBabelImbueSlot>(s);
		if (const FBabelImbueDef* D = BabelImbues::Find(Book->GetLoadout().In(Slot)))
		{
			FString Line = FString::Printf(TEXT("%s: %s %d"), *BabelImbues::SlotName(Slot), *D->Name.ToString(), Book->GetLoadout().RankIn(Slot));
			if (D->Imbue == EBabelImbue::Wordsworn && Book->GetImbueState().WordswornCharges > 0)
			{
				Line += FString::Printf(TEXT("  (%d charged)"), Book->GetImbueState().WordswornCharges);
			}
			DrawText(Line, D->Element != EBabelSpellElement::None ? BabelSpells::ElementColor(D->Element) : Dim, X, Y, GEngine->GetSmallFont());
			Y += 14.f;
		}
	}

	// An open weave: speak now and the word comes out better.
	if (const FBabelWeaveDef* Weave = BabelSpellFeel::Find(Book->GetOpenWeave()))
	{
		DrawText(FString::Printf(TEXT("SPEAK NOW: %s  %.1fs"), *Weave->Name.ToString().ToUpper(), Book->GetOpenWeaveTimeLeft()), Weave->Color, X, Y, GEngine->GetSmallFont());
		Y += 15.f;
	}

	// What the enemy you're aiming at is carrying, and what each syllable would set off.
	if (const ABabelCharacter* Aim = Champion->FindAimTarget(1200.f))
	{
		const EBabelSpellElement Residue = Aim->GetSpellResidue();
		const TArray<FBabelFollowUp> Follow = BabelSpellFeel::FollowUps(Residue);
		if (Follow.Num() > 0)
		{
			FString Line = FString::Printf(TEXT("%s:"), *BabelSpells::ResidueName(Residue));
			for (const FBabelFollowUp& F : Follow)
			{
				Line += FString::Printf(TEXT("  %s > %s"), *BabelSpells::ElementName(F.Element), *BabelSpells::Reaction(F.Reaction).Name.ToString().ToUpper());
			}
			DrawText(Line, BabelSpells::ElementColor(Residue), X, Y, GEngine->GetSmallFont());
			Y += 15.f;
		}
	}

	// The last reaction, big for a moment.
	const float Since = GetWorld()->GetTimeSeconds() - Book->GetLastReactionTime();
	if (Book->GetLastReaction() != EBabelReaction::None && Since < 1.5f)
	{
		const FBabelReactionDef& R = BabelSpells::Reaction(Book->GetLastReaction());
		FLinearColor C = R.Color;
		C.A = FMath::Clamp(1.5f - Since, 0.f, 1.f);
		DrawText(R.Name.ToString().ToUpper(), C, X, Y, GEngine->GetMediumFont());
	}
}

void ABabelHUD::PageManual(int32 Delta)
{
	if (ManualBook == 1)
	{
		const int32 Pages = static_cast<int32>(EBabelSkillSchool::Count) + 1; // every school, then the old words
		GrimoirePage = (GrimoirePage + Delta + Pages) % Pages;
		return;
	}
	const int32 Num = BabelBestiary::AllIds().Num();
	if (Num > 0)
	{
		ManualIndex = (ManualIndex + Delta + Num) % Num;
	}
}

void ABabelHUD::DrawManual(float SW, float SH)
{
	if (ManualBook == 1)
	{
		DrawGrimoire(SW, SH);
		return;
	}
	const TArray<FName> Ids = BabelBestiary::AllIds();
	if (Ids.Num() == 0)
	{
		return;
	}
	ManualIndex = FMath::Clamp(ManualIndex, 0, Ids.Num() - 1);
	FBabelBestiaryEntry E;
	if (!BabelBestiary::Make(Ids[ManualIndex], E))
	{
		return;
	}
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), 0.f, 0.f, SW, SH);

	// Left: the index, the current one lit.
	const float LX = 40.f;
	float LY = 70.f;
	DrawPanel(LX - 10.f, LY - 40.f, 250.f, SH - 100.f);
	DrawText(TEXT("MONSTER MANUAL"), Gold, LX, LY - 30.f, GEngine->GetMediumFont());
	for (int32 i = 0; i < Ids.Num(); ++i)
	{
		const FBabelEnemyDef* D = BabelEnemyCatalog::FindEnemy(Ids[i]);
		if (!D)
		{
			continue;
		}
		const bool bHere = i == ManualIndex;
		DrawText(FString::Printf(TEXT("%s%s"), bHere ? TEXT("> ") : TEXT("  "), *D->Name.ToString()), bHere ? Gold : Dim, LX, LY, GEngine->GetSmallFont());
		LY += 15.f;
		if (LY > SH - 60.f)
		{
			break;
		}
	}

	// Right: the page.
	const float X = 320.f;
	const float W = FMath::Min(760.f, SW - X - 40.f);
	float Y = 40.f;
	DrawPanel(X - 14.f, Y - 10.f, W + 28.f, SH - 70.f);
	Y = DrawLine(E.Name.ToUpper(), Gold, X, Y, GEngine->GetLargeFont());
	Y = DrawLine(FString::Printf(TEXT("%s  -  %s"), *E.Tier, *BabelText::ForceName(E.Force)), Dim, X, Y);
	for (const FString& L : Wrap(E.Lore, W)) { Y = DrawLine(L, Bone, X, Y); }
	Y += 8.f;

	Y = DrawLine(TEXT("STATS"), Gold, X, Y);
	Y = DrawLine(FString::Printf(TEXT("Health %.0f    Poise %.0f    Speed %.0f    Keeps %.0f away"), E.Health, E.Poise, E.Speed, E.PreferredRange), Bone, X, Y);
	Y = DrawLine(FString::Printf(TEXT("Resists   physical %d%%   crushing %d%%   mystical %d%%"),
		FMath::RoundToInt(E.PhysicalResist * 100.f), FMath::RoundToInt(E.CrushingResist * 100.f), FMath::RoundToInt(E.MysticalResist * 100.f)), Bone, X, Y);
	Y += 6.f;

	if (!E.TraitName.IsEmpty())
	{
		Y = DrawLine(FString::Printf(TEXT("TRAIT  %s"), *E.TraitName.ToUpper()), Gold, X, Y);
		for (const FString& L : Wrap(E.TraitDescription, W)) { Y = DrawLine(L, Bone, X, Y); }
		Y += 6.f;
	}

	Y = DrawLine(TEXT("WEAK TO"), Good, X, Y);
	for (const FString& L : E.Weaknesses) { Y = DrawLine(TEXT("  ") + L, Bone, X, Y); }
	if (E.Resistances.Num() > 0)
	{
		Y = DrawLine(TEXT("SHRUGS OFF"), Bad, X, Y);
		for (const FString& L : E.Resistances) { Y = DrawLine(TEXT("  ") + L, Bone, X, Y); }
	}
	Y = DrawLine(FString::Printf(TEXT("SPELL TIP  %s"), *E.SpellTip), FLinearColor(0.75f, 0.6f, 1.f), X, Y);
	Y += 6.f;

	Y = DrawLine(TEXT("ATTACKS"), Gold, X, Y);
	for (const FBabelBestiaryAttack& A : E.Attacks)
	{
		const FString Head = FString::Printf(TEXT("%s  (%s, %.1fs telegraph)  %s%s%s"), *A.Name, *A.Kind, A.Telegraph, *A.Damage,
			A.Status.IsEmpty() ? TEXT("") : TEXT(", "), *A.Status);
		Y = DrawLine(Head, A.bUnblockable ? Ember : Bone, X, Y);
		for (const FString& L : Wrap(TEXT("  ") + A.Answer, W)) { Y = DrawLine(L, Dim, X, Y); }
		if (!A.FlowsInto.IsEmpty() || !A.Punishes.IsEmpty())
		{
			const FString Extra = A.FlowsInto.IsEmpty() ? A.Punishes : (A.Punishes.IsEmpty() ? A.FlowsInto : A.FlowsInto + TEXT("; ") + A.Punishes);
			for (const FString& L : Wrap(TEXT("  ") + Extra, W)) { Y = DrawLine(L, FLinearColor(0.78f, 0.6f, 1.f), X, Y); }
		}
		if (Y > SH - 60.f)
		{
			break;
		}
	}
	DrawCentered(FString::Printf(TEXT("%d / %d     < LEFT  RIGHT >     2 or 4 to close"), ManualIndex + 1, Ids.Num()), Dim, X + W * 0.5f, SH - 46.f, GEngine->GetSmallFont());
}

// =====================================================================================================================
// Character sheet, rewards, run end
// =====================================================================================================================


namespace
{

	FLinearColor ForceColor(EBabelForce Force)
	{
		switch (Force)
		{
		case EBabelForce::Angelic: return FLinearColor(0.95f, 0.85f, 0.45f);
		case EBabelForce::Demonic: return FLinearColor(0.95f, 0.4f, 0.2f);
		case EBabelForce::Spirit:  return FLinearColor(0.35f, 0.85f, 0.75f);
		case EBabelForce::Culture: return FLinearColor(0.8f, 0.6f, 0.4f);
		default:                   return FLinearColor(0.85f, 0.82f, 0.75f);
		}
	}

	FString RangeText(const FBabelAttack& A, int32 Flat)
	{
		const int32 Min = FMath::Max(0, A.BaseDamage + A.DiceCount + Flat);
		const int32 Max = FMath::Max(0, A.BaseDamage + A.DiceCount * A.DiceSides + Flat);
		return FString::Printf(TEXT("%d + %dd%d %+d = %d-%d"), A.BaseDamage, A.DiceCount, A.DiceSides, Flat, Min, Max);
	}
}

void ABabelHUD::DrawEnemyBars()
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	for (TActorIterator<ABabelEnemyCharacter> It(GetWorld()); It; ++It)
	{
		ABabelEnemyCharacter* Enemy = *It;
		if (Enemy->IsDead() || Enemy->GetEnemyState() == EBabelEnemyState::Spawning)
		{
			continue;
		}
		const float HalfHeight = 110.f * Enemy->GetActorScale3D().Z;
		FVector2D Screen;
		if (!PC->ProjectWorldLocationToScreen(Enemy->GetActorLocation() + FVector(0.f, 0.f, HalfHeight + 40.f), Screen))
		{
			continue;
		}

		// Affixed regulars ("champions") get the elite treatment: a wide bar and a name plate.
		const bool bAffixed = Enemy->GetAffixes().Num() > 0;
		const bool bElite = Enemy->IsElite() || bAffixed;
		const float W = bElite ? 120.f : 64.f;
		const float X = Screen.X - W * 0.5f;
		const float Y = Screen.Y;
		const float Hp = FMath::Clamp(Enemy->GetHealth() / FMath::Max(1.f, Enemy->GetMaxHealth()), 0.f, 1.f);
		const float Po = FMath::Clamp(Enemy->GetPoise() / FMath::Max(1.f, Enemy->GetMaxPoise()), 0.f, 1.f);

		DrawRect(Soot, X - 1.f, Y - 1.f, W + 2.f, 8.f);
		DrawRect(Blood, X, Y, W * Hp, 5.f);
		DrawRect(Gold, X, Y + 5.f, W * Po, 1.5f);

		if (bElite)
		{
			DrawCentered(Enemy->GetChampionName().ToString().ToUpper(), Gold, Screen.X, Y - 16.f, GEngine->GetSmallFont());
		}
		if (bAffixed)
		{
			// One coloured word per affix, under the bar: read the threat before it acts.
			const TArray<EBabelEliteAffix>& Affixes = Enemy->GetAffixes();
			const float Step = 62.f;
			float AX = Screen.X - Step * (Affixes.Num() - 1) * 0.5f;
			for (EBabelEliteAffix Affix : Affixes)
			{
				DrawCentered(BabelEnemyCatalog::AffixName(Affix), BabelEnemyCatalog::AffixColor(Affix), AX, Y + 30.f, GEngine->GetSmallFont(), 0.75f);
				AX += Step;
			}
		}

		// Name the attack being wound up, like a boss callout. Orange if it can't be blocked.
		const FText AttackName = Enemy->GetCurrentAttackName();
		if (!AttackName.IsEmpty())
		{
			// A string names its second part too: "Kiln Leap > Shockwave". Know the sentence, find the real opening.
			const FText Next = Enemy->GetFollowUpName();
			const FString Callout = Next.IsEmpty() ? AttackName.ToString() : FString::Printf(TEXT("%s  >  %s"), *AttackName.ToString(), *Next.ToString());
			DrawCentered(Callout, Enemy->HasStateTag(BabelTags::State_HyperArmor) ? Gold : Ember, Screen.X, Y - (bElite ? 30.f : 16.f), GEngine->GetSmallFont());
		}
		else if (Enemy->IsLinking())
		{
			DrawCentered(TEXT("..."), Ember, Screen.X, Y - (bElite ? 30.f : 16.f), GEngine->GetSmallFont());
		}
		// Omens on the body: exposed, sealed, unnerved.
		const FString Omens = Enemy->GetOmenText();
		if (!Omens.IsEmpty())
		{
			DrawCentered(Omens, FLinearColor(1.f, 0.6f, 0.75f), Screen.X, Y + 40.f, GEngine->GetSmallFont(), 0.75f);
		}
		// The signature trait and its counter, or its live state: every enemy tells you how to beat it.
		const FString TraitLabel = Enemy->GetTraitLabel();
		if (!TraitLabel.IsEmpty() && !Enemy->IsBoss())
		{
			DrawCentered(TraitLabel, FLinearColor(0.9f, 0.8f, 0.55f, 0.85f), Screen.X, Y + 10.f, GEngine->GetSmallFont(), 0.65f);
		}
		const EBabelSpellElement Residue = Enemy->GetSpellResidue();
		if (Residue != EBabelSpellElement::None)
		{
			DrawCentered(FString::Printf(TEXT("%s %.0fs"), *BabelSpells::ResidueName(Residue).ToUpper(), Enemy->GetSpellResidueTimeLeft()),
				BabelSpells::ElementColor(Residue), Screen.X, Y - 30.f, GEngine->GetSmallFont(), 0.75f);
		}
		const FString EnemyStatus = Enemy->GetStatusEffects().Describe();
		if (!EnemyStatus.IsEmpty())
		{
			DrawCentered(EnemyStatus, FLinearColor(0.75f, 0.85f, 1.f), Screen.X, Y + 20.f, GEngine->GetSmallFont(), 0.75f);
		}
		if (Enemy->IsPunishable() && !Enemy->HasStateTag(BabelTags::State_Staggered))
		{
			DrawCentered(TEXT("open"), Good, Screen.X, Y + 9.f, GEngine->GetSmallFont(), 0.8f);
		}
		else if (Enemy->HasStateTag(BabelTags::State_Staggered))
		{
			DrawCentered(TEXT("STAGGERED"), Gold, Screen.X, Y + 9.f, GEngine->GetSmallFont(), 0.8f);
		}
	}
}

void ABabelHUD::DrawPanel(float X, float Y, float W, float H)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.82f), X, Y, W, H);
	DrawRect(Iron, X, Y, W, 2.f);
	DrawRect(Iron, X, Y + H - 2.f, W, 2.f);
}

float ABabelHUD::DrawLine(const FString& Text, const FLinearColor& Color, float X, float Y, UFont* Font)
{
	UFont* Use = Font ? Font : GEngine->GetSmallFont();
	DrawText(Text, Color, X, Y, Use);
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Use);
	return Y + FMath::Max(14.f, H + 2.f);
}

void ABabelHUD::DrawSheet(ABabelCharacter* Champion, float SW, float SH)
{
	UBabelBuildComponent* Build = Champion ? Champion->GetBuild() : nullptr;
	if (!Build)
	{
		return;
	}

	const float X = 30.f;
	const float W = FMath::Min(620.f, SW * 0.45f);
	const float Top = 80.f;
	DrawPanel(X - 10.f, Top - 10.f, W + 20.f, SH - Top - 150.f);
	float Y = Top;

	const FBabelStats Final = Build->GetFinalStats();
	const FBabelStats Base = Build->GetBaseStats();
	const FBabelChampionDef* Def = Build->GetChampion();
	Y = DrawLine(FString::Printf(TEXT("%s  -  Level %d %s"), *Champion->GetChampionName().ToString().ToUpper(), Build->GetLevel(),
		Def ? *Def->Role.ToString() : TEXT("")), Gold, X, Y, GEngine->GetMediumFont());

	// ---- Stats ----
	for (int32 i = 0; i < 4; ++i)
	{
		const EBabelStat Stat = static_cast<EBabelStat>(i);
		const int32 F = Final.Get(Stat);
		const int32 B = Base.Get(Stat);
		FString Text = FString::Printf(TEXT("%-5s %2d  (mod %+d)"), *BabelText::StatShort(Stat), F, FBabelStats::Modifier(F));
		if (F != B)
		{
			Text += FString::Printf(TEXT("   base %d %+d"), B, F - B);
		}
		DrawLine(Text, Bone, X + (i % 2) * (W * 0.5f), Y + (i / 2) * 16.f);
	}
	Y += 36.f;

	// ---- Offense ----
	Y = DrawLine(TEXT("OFFENSE"), Gold, X, Y);
	if (const FBabelItemDef* Weapon = Build->GetWeaponItem())
	{
		const EBabelProficiency Rank = Build->GetWeaponProficiency(Weapon->Weapon.Family);
		Y = DrawLine(FString::Printf(TEXT("%s   %s: %s (%+d)"), *Weapon->Name.ToString(), *BabelText::FamilyName(Weapon->Weapon.Family),
			*BabelText::ProficiencyName(Rank), UBabelBuildComponent::ProficiencyBonus(Rank)), Bone, X, Y);
	}

	const TArray<FBabelAttack>& Combo = Champion->GetLightCombo();
	const FBabelAttack& Heavy = Champion->GetAttack(true);
	auto AttackLine = [&](const TCHAR* Label, const FBabelAttack& A, bool bAvailable)
	{
		const FBabelRollContext Ctx = Build->MakeRollContext(A);
		const int32 Flat = FBabelStats::Modifier(Final.Get(A.ScalingStat)) + Ctx.ProficiencyBonus + Ctx.FlatBonus;
		const float Avg = Build->AverageHit(A) * FMath::Max(1, A.HitsPerSwing);
		const float Cycle = FMath::Max(0.1f, (A.Windup + A.Recovery) * Champion->GetWindupMultiplier());
		const FString Text = bAvailable
			? FString::Printf(TEXT("%-6s %-9s %s   avg %.1f   %.1f DPS"), Label, *BabelDamage::TypeName(A.DamageType), *RangeText(A, Flat), Avg, Avg / Cycle)
			: FString::Printf(TEXT("%-6s needs weapon training"), Label);
		Y = DrawLine(Text, bAvailable ? Bone : Dim, X, Y);
	};
	if (Combo.Num())
	{
		AttackLine(TEXT("Light"), Combo[0], true);
	}
	AttackLine(TEXT("Heavy"), Heavy, Champion->CanHeavyAttack());
	{
		const FBabelWeaponArt& Art = Champion->GetWeaponArt();
		if (Art.IsValid())
		{
			const FString Status = Art.Hit.OnHitStatus.IsSet() ? FString::Printf(TEXT(", %s"), *FBabelStatusSet::Name(Art.Hit.OnHitStatus.Status).ToLower()) : FString();
			Y = DrawLine(FString::Printf(TEXT("Art (Q) %s: %d+%dd%d %s%s, %.0fs cooldown, %.0f stamina"), *Art.Name.ToString(),
				Art.Hit.BaseDamage, Art.Hit.DiceCount, Art.Hit.DiceSides, *BabelDamage::TypeName(Art.Hit.DamageType), *Status,
				Art.Cooldown, Art.StaminaCost), Bone, X, Y);
			Y = DrawLine(FString::Printf(TEXT("   %s"), *Art.Description.ToString()), Dim, X, Y);
		}
		else
		{
			Y = DrawLine(TEXT("Art (Q): none - untrained with this weapon"), Dim, X, Y);
		}
	}
	// Learned skills with rank and rune.
	for (int32 i = 0; i < Build->GetSkills().Num(); ++i)
	{
		const FBabelLearnedSkill& Learned = Build->GetSkills()[i];
		const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Learned.Id);
		const FBabelWeaponArt* Move = Champion->GetSkill(i);
		if (!Def || !Move)
		{
			continue;
		}
		const FString Rune = Def->Runes.IsValidIndex(Learned.Rune) ? FString::Printf(TEXT(" [%s]"), *Def->Runes[Learned.Rune].Name.ToString()) : FString();
		Y = DrawLine(FString::Printf(TEXT("Skill %d  %s rank %d%s: %s"), i + 1, *Def->GetName().ToString(), Learned.Rank, *Rune,
			*BabelSkills::Summarize(*Move)), Learned.Rune != INDEX_NONE ? Gold : Bone, X, Y);
	}
	if (Build->HasFreeSkillSlot())
	{
		Y = DrawLine(FString::Printf(TEXT("%d skill slot(s) still empty: the Tower teaches after each floor's waves."),
			BabelSkills::MaxSlots - Build->GetSkills().Num()), Dim, X, Y);
	}
	if (Champion->HasUltimate())
	{
		const FBabelWeaponArt& Ult = Champion->GetUltimateMove();
		Y = DrawLine(FString::Printf(TEXT("Ultimate (F) %s: %s  -  wrath %.0f/%.0f"), *Ult.Name.ToString(), *BabelSkills::Summarize(Ult),
			Champion->GetWrath(), BabelEconomy::MaxWrath), Gold, X, Y);
	}
	else
	{
		Y = DrawLine(FString::Printf(TEXT("Ultimate (F): none yet - chosen at level %d"), BabelEconomy::UltimateLevel), Dim, X, Y);
	}

	const int32 Threshold = Build->GetCritThreshold();
	Y = DrawLine(FString::Printf(TEXT("Crit on %d-20 (%.0f%%) for 1.5x.   Riposte x%.1f"), Threshold, BabelDice::CritChance(Threshold) * 100.f,
		Build->GetRiposteMultiplier()), Dim, X, Y);
	Y += 6.f;

	// ---- Defense ----
	Y = DrawLine(TEXT("DEFENSE"), Gold, X, Y);
	const float MaxHp = Champion->GetMaxHealth();
	const struct { const TCHAR* Name; const TCHAR* Vs; EBabelDamageType Type; } Defs[] = {
		{ TEXT("Armor"), TEXT("physical"), EBabelDamageType::Physical },
		{ TEXT("Poise"), TEXT("crushing"), EBabelDamageType::Crushing },
		{ TEXT("Ward"),  TEXT("mystical"), EBabelDamageType::Mystical } };
	for (const auto& D : Defs)
	{
		const float Rating = Champion->GetDefenseRating(D.Type);
		Y = DrawLine(FString::Printf(TEXT("%-6s %4.0f   -%2.0f%% %s   effective HP %.0f"), D.Name, Rating,
			BabelDice::DefenseReduction(Rating) * 100.f, D.Vs, BabelDice::EffectiveHealth(MaxHp, Rating)), Bone, X, Y);
	}
	Y = DrawLine(FString::Printf(TEXT("HP %.0f   Stamina %.0f   Poise %.0f"), MaxHp, Champion->GetMaxStamina(), Champion->GetMaxPoise()), Dim, X, Y);
	if (Build->HasArmorPenalty())
	{
		Y = DrawLine(TEXT("Wearing armor heavier than trained: -25% stamina regen"), Bad, X, Y);
	}
	Y += 6.f;

	// ---- Gear and sets ----
	Y = DrawLine(TEXT("GEAR"), Gold, X, Y);
	TSet<EBabelSetId> Sets;
	for (const TPair<EBabelGearSlot, FName>& Pair : Build->GetEquipped())
	{
		const FBabelItemDef* Item = Build->ResolveItem(Pair.Value);
		if (!Item)
		{
			continue;
		}
		const FString SetText = Item->Set != EBabelSetId::None ? FString::Printf(TEXT("  [%s]"), *BabelText::SetName(Item->Set)) : FString();
		const EBabelRarity Rarity = Build->GetItemRarity(Pair.Value);
		Y = DrawLine(FString::Printf(TEXT("%-9s %s%s"), *BabelText::SlotName(Pair.Key), *Build->GetItemName(Pair.Value), *SetText),
			Rarity == EBabelRarity::Common ? ForceColor(Item->Force) : BabelLoot::RarityColor(Rarity), X, Y);
		const FString Rolls = Build->DescribeItemRolls(Pair.Value);
		if (!Rolls.IsEmpty())
		{
			Y = DrawLine(FString::Printf(TEXT("          %s"), *Rolls), Dim, X, Y);
		}
		if (Item->Set != EBabelSetId::None)
		{
			Sets.Add(Item->Set);
		}
	}
	for (const EBabelSetId Set : Sets)
	{
		const int32 Pieces = Build->CountSetPieces(Set);
		for (const int32 Need : { 2, 4 })
		{
			Y = DrawLine(FString::Printf(TEXT("  %s (%d/%d) %s"), *BabelText::SetName(Set), Pieces, Need, *BabelCatalog::SetBonusText(Set, Need)),
				Pieces >= Need ? Good : Dim, X, Y);
		}
	}
	Y = DrawLine(FString::Printf(TEXT("BACKPACK %d/%d  (STR carries more)"), Build->GetBag().Num(), Build->GetBackpackCapacity()), Gold, X, Y);
	Y = DrawLine(FString::Printf(TEXT("FORTUNE  gold find +%d%%  (LUCK +%d%%)  -  LUCK also finds rarer loot and richer shops"),
		FMath::RoundToInt(Build->GetGoldFindPct()), FMath::RoundToInt(BabelEconomy::LuckGoldFindPct(Build->GetFinalStats().Luck))), Dim, X, Y);
	for (const FName& Id : Build->GetBag())
	{
		if (!Build->ResolveItem(Id))
		{
			continue;
		}
		FString Reason;
		const bool bCan = Build->CanEquip(Id, Reason);
		Y = DrawLine(FString::Printf(TEXT("  %s  %s"), *Build->GetItemName(Id), bCan ? TEXT("") : *Reason),
			bCan ? BabelLoot::RarityColor(Build->GetItemRarity(Id)) : Bad, X, Y);
	}
	{
		TArray<FString> BeltText;
		for (const FBabelBeltSlot& Slot : Build->GetBelt())
		{
			const FBabelConsumableDef* Def = BabelConsumables::Find(Slot.Id);
			BeltText.Add(FString::Printf(TEXT("%s x%d"), Def ? *Def->Name.ToString() : *Slot.Id.ToString(), Slot.Count));
		}
		Y = DrawLine(FString::Printf(TEXT("BELT %d/%d  %s"), Build->GetBelt().Num(), Build->GetBeltCapacity(), *FString::Join(BeltText, TEXT(", "))), Gold, X, Y);
	}
	for (const FName& Id : Build->GetRelics())
	{
		if (const FBabelRelicDef* Relic = BabelVault::Find(Id))
		{
			Y = DrawLine(FString::Printf(TEXT("RELIC  %s: %s"), *Relic->Name.ToString(), *Relic->Description.ToString()), ForceColor(Relic->Force), X, Y);
		}
	}
	Y += 6.f;

	// ---- Augments ----
	Y = DrawLine(FString::Printf(TEXT("AUGMENTS (%d)"), Build->GetAugments().Num()), Gold, X, Y);
	for (const FName& Id : Build->GetAugments())
	{
		if (const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Id))
		{
			Y = DrawLine(FString::Printf(TEXT("%s: %s"), *Aug->Name.ToString(), *Aug->Description.ToString()), ForceColor(Aug->Force), X, Y);
		}
	}

	// ---- Intrinsic ----
	if (const UBabelIntrinsicComponent* Trait = Champion->GetIntrinsics())
	{
		const FBabelIntrinsicDef& TDef = Trait->GetDef();
		if (TDef.Id != EBabelIntrinsic::None)
		{
			Y += 6.f;
			Y = DrawLine(FString::Printf(TEXT("INTRINSIC: %s"), *TDef.Name.ToString().ToUpper()), Gold, X, Y);
			const FString Desc = TDef.Description.ToString();
			const int32 Wrap = FMath::Max(40, int32(W * 0.6f / 7.f));
			for (int32 Start = 0; Start < Desc.Len(); Start += Wrap)
			{
				Y = DrawLine(Desc.Mid(Start, Wrap), Bone, X, Y);
			}
			Y = DrawLine(TDef.Synergy.ToString(), Dim, X, Y);
			// Crossroads: the roads taken, and the next fork.
			const TArray<FName>& Roads = Build->GetCrossroads();
			for (const FName& RoadId : Roads)
			{
				if (const FBabelCrossroadDef* Road = BabelCrossroads::Find(RoadId))
				{
					Y = DrawLine(FString::Printf(TEXT("  L%d  %s: %s"), BabelCrossroads::TierLevel(Road->Tier), *Road->Name.ToString(), *Road->Description.ToString()), Bone, X, Y);
				}
			}
			if (Roads.Num() < BabelCrossroads::NumTiers)
			{
				Y = DrawLine(FString::Printf(TEXT("  next fork at level %d"), BabelCrossroads::TierLevel(Roads.Num())), Dim, X, Y);
			}
		}
	}
	// ---- Stat breakpoints ----
	{
		Y += 6.f;
		Y = DrawLine(TEXT("STAT BREAKPOINTS"), Gold, X, Y);
		const FBabelStats Have = Build->GetFinalStats();
		for (const int32 Index : Build->GetActiveBreakpoints())
		{
			const FBabelStatBreakpoint& B = BabelStatBreakpoints::All()[Index];
			Y = DrawLine(FString::Printf(TEXT("%s%s: %s"), B.IsHybrid() ? TEXT("HYBRID ") : TEXT(""), *B.Name.ToString(), *B.Description.ToString()), Good, X, Y);
		}
		for (int32 s = 0; s < 4; ++s)
		{
			const EBabelStat Stat = static_cast<EBabelStat>(s);
			if (const FBabelStatBreakpoint* Next = BabelStatBreakpoints::NextTier(Have, Stat))
			{
				Y = DrawLine(FString::Printf(TEXT("%s %d: %s"), *BabelText::StatShort(Stat), BabelStatBreakpoints::Needs(*Next, Stat), *Next->Name.ToString()), Dim, X, Y);
			}
		}
	}
	Y = DrawLine(FString::Printf(TEXT("Dashes %d (refill %.1fs each)"), Champion->GetDashCharges().Max, Champion->GetDashCharges().RechargeSeconds), Dim, X, Y);
	if (Champion->HasBorrowed())
	{
		Y = DrawLine(FString::Printf(TEXT("Borrowed (E): %s from %s, %d use(s)"), *Champion->GetBorrowedMove().Name.ToString(),
			*Champion->GetBorrowedFrom().ToString(), Champion->GetBorrowedUses()), FLinearColor(0.7f, 0.4f, 0.9f), X, Y);
	}

	// ---- Talismans and purse ----
	Y += 6.f;
	Y = DrawLine(FString::Printf(TEXT("TALISMANS (%d/%d)   GOLD %d   kill streak %d"), Build->GetTalismans().Num(), BabelEconomy::MaxTalismans,
		Build->GetGold(), Build->GetKillStreak()), Gold, X, Y);
	for (const FName& Id : Build->GetTalismans())
	{
		if (const FBabelTalismanDef* T = BabelEconomyCatalog::FindTalisman(Id))
		{
			const bool bFinished = T->Tier == EBabelTalismanTier::Finished;
			Y = DrawLine(FString::Printf(TEXT("%s%s: %s"), bFinished ? TEXT("") : TEXT("(c) "), *T->Name.ToString(),
				*BabelEconomyCatalog::DescribePassives(T->Passives)), bFinished ? ForceColor(T->Force) : Dim, X, Y);
		}
	}

	// ---- Build summary, right column: what this run has become ----
	const float RX = X + W * 0.62f;
	float RY = Top + 60.f;
	{
		const FBabelBuildProfile Profile = BabelBuildProfile::Make(Build->GetAugments(), Build->GetSkills());
		RY = DrawLine(FString::Printf(TEXT("BUILD: %s"), *BabelBuildProfile::Title(Profile).ToUpper()), Gold, RX, RY);
		RY = DrawLine(FString::Printf(TEXT("Angelic %d   Demonic %d   Spirit %d   Neutral %d"), Profile.ForceCount(EBabelForce::Angelic),
			Profile.ForceCount(EBabelForce::Demonic), Profile.ForceCount(EBabelForce::Spirit), Profile.ForceCount(EBabelForce::Neutral)), Bone, RX, RY);
		for (const EBabelAugmentSlot Slot : { EBabelAugmentSlot::Attack, EBabelAugmentSlot::Heavy, EBabelAugmentSlot::Skill, EBabelAugmentSlot::Dash, EBabelAugmentSlot::Parry })
		{
			const TPair<EBabelAugmentSlot, FName>* Held = Profile.Slots.FindByPredicate([Slot](const TPair<EBabelAugmentSlot, FName>& P) { return P.Key == Slot; });
			const FBabelAugmentDef* Aug = Held ? BabelCatalog::FindAugment(Held->Value) : nullptr;
			RY = DrawLine(FString::Printf(TEXT("[%-6s] %s"), *BabelAugments::SlotName(Slot), Aug ? *Aug->Name.ToString() : TEXT("-")),
				Aug ? ForceColor(Aug->Force) : Dim, RX, RY);
		}
		for (const FName& Id : Profile.Concords)
		{
			if (const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Id))
			{
				RY = DrawLine(FString::Printf(TEXT("CONCORD  %s"), *Aug->Name.ToString()), FMath::Lerp(ForceColor(Aug->Force), ForceColor(Aug->SecondForce), 0.5f), RX, RY);
			}
		}
		if (Profile.ConcordsReady.Num() > 0)
		{
			RY = DrawLine(FString::Printf(TEXT("%d Concord(s) can now be offered"), Profile.ConcordsReady.Num()), Good, RX, RY);
		}
		else if (const FBabelAugmentDef* Near = BabelCatalog::FindAugment(Profile.NearestConcord))
		{
			RY = DrawLine(FString::Printf(TEXT("Nearest Concord: %s (%d more %s/%s)"), *Near->Name.ToString(), Profile.NearestConcordNeed,
				*BabelText::ForceName(Near->Force), *BabelText::ForceName(Near->SecondForce)), Dim, RX, RY);
		}
		for (const FString& Line : Profile.Masteries)
		{
			RY = DrawLine(FString::Printf(TEXT("MASTERY  %s"), *Line), FLinearColor(1.f, 0.62f, 0.25f), RX, RY);
		}
		const FString Missing = BabelBuildProfile::MissingRoles(Profile);
		if (!Missing.IsEmpty())
		{
			RY = DrawLine(FString::Printf(TEXT("Bar has %s"), *Missing), Dim, RX, RY);
		}
		RY += 8.f;
	}

	// ---- Modifier stack, under the build ----
	RY = DrawLine(TEXT("MODIFIER STACK"), Gold, RX, RY);
	const TArray<FBabelModifierLine>& Stack = Build->GetModifierStack();
	const int32 First = FMath::Max(0, Stack.Num() - 10);
	for (int32 i = First; i < Stack.Num(); ++i)
	{
		const FBabelModifierLine& L = Stack[i];
		RY = DrawLine(FString::Printf(TEXT("%+.0f %s  %s"), L.Value, *L.What, *L.Source.Left(22)), Dim, RX, RY);
	}
}

void ABabelHUD::DrawReward(ABabelCharacter* Champion, float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	const FBabelRewardStep* Step = GM ? GM->GetCurrentReward() : nullptr;
	UBabelBuildComponent* Build = Champion ? Champion->GetBuild() : nullptr;
	if (!Step || !Build)
	{
		return;
	}

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), 0.f, 0.f, SW, SH);
	if (Step->Kind == EBabelRewardKind::Shop)
	{
		DrawShop(Champion, SW, SH);
		return;
	}
	const FBabelStats Stats = Build->GetFinalStats();

	FString Title;
	TArray<FString> Names, Lines1, Lines2;
	TArray<FLinearColor> Colors;
	switch (Step->Kind)
	{
	case EBabelRewardKind::StatPoint:
		Title = FString::Printf(TEXT("LEVEL %d  -  ASSIGN A STAT POINT (%d left)"), Build->GetLevel(), Build->GetUnspentStatPoints());
		for (int32 i = 0; i < 4; ++i)
		{
			const EBabelStat Stat = static_cast<EBabelStat>(i);
			const int32 Value = Stats.Get(Stat);
			Names.Add(BabelText::StatShort(Stat));
			Lines1.Add(FString::Printf(TEXT("%d -> %d"), Value, Value + 1));
			// Stat builds: say what this point unlocks, or how far the next breakpoint is.
			const TArray<const FBabelStatBreakpoint*> Unlocks = BabelStatBreakpoints::UnlockedByPoint(Stats, Stat);
			FString Note = FBabelStats::Modifier(Value + 1) > FBabelStats::Modifier(Value) ? TEXT("modifier goes up!  ") : TEXT("");
			if (Unlocks.Num() > 0)
			{
				TArray<FString> Names2;
				for (const FBabelStatBreakpoint* B : Unlocks)
				{
					Names2.Add(B->Name.ToString().ToUpper());
				}
				Note += FString::Printf(TEXT("UNLOCKS %s: %s"), *FString::Join(Names2, TEXT(" + ")), *Unlocks[0]->Description.ToString());
			}
			else if (const FBabelStatBreakpoint* Next = BabelStatBreakpoints::NextTier(Stats, Stat))
			{
				Note += FString::Printf(TEXT("next: %s at %d (%d to go)"), *Next->Name.ToString(), BabelStatBreakpoints::Needs(*Next, Stat),
					BabelStatBreakpoints::Needs(*Next, Stat) - Value);
			}
			Lines2.Add(Note);
			Colors.Add(Unlocks.Num() > 0 ? Gold : Bone);
		}
		break;

	case EBabelRewardKind::Augment:
		Title = FString::Printf(TEXT("%s  -  CHOOSE AN AUGMENT"), *GM->GetFloor().Name.ToString().ToUpper());
		for (const FName& Id : Step->Options)
		{
			const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Id);
			// The slot it takes, DUO for two-stat picks, and what it would replace.
			FString Tag;
			if (Aug)
			{
				const FString Slot = BabelAugments::SlotName(BabelAugments::SlotOf(*Aug));
				Tag = BabelAugments::IsConcord(*Aug) ? TEXT("CONCORD  ") : (BabelAugments::IsDuo(*Aug) ? TEXT("DUO  ") : FString());
				Tag += Slot.IsEmpty() ? FString() : FString::Printf(TEXT("[%s]  "), *Slot);
			}
			Names.Add(Tag + (Aug ? Aug->Name.ToString() : Id.ToString()));
			Lines1.Add(Aug ? Aug->Description.ToString() : FString());
			const FString Req = Aug ? Aug->Requirement.Describe() : FString();
			const FBabelAugmentDef* Replaces = BabelCatalog::FindAugment(BabelAugments::FindSlotConflict(Build->GetAugments(), Id));
			const FString ForceText = !Aug ? FString() : (BabelAugments::IsConcord(*Aug)
				? FString::Printf(TEXT("%s + %s"), *BabelText::ForceName(Aug->Force), *BabelText::ForceName(Aug->SecondForce))
				: BabelText::ForceName(Aug->Force));
			// The tree: what this grew from and what it opens, so a pick reads as a step on a path.
			const FString TierText = Aug ? BabelLoot::RarityName(BabelAugmentTree::Tier(*Aug)).ToUpper() + TEXT("  ") : FString();
			const FString After = BabelAugmentTree::DescribePrerequisites(Id);
			const FString Opens = BabelAugmentTree::DescribeOpens(Id);
			Lines2.Add(FString::Printf(TEXT("%s%s%s%s%s%s"), *TierText, *ForceText,
				Req.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("  -  needs %s"), *Req),
				After.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("  -  %s"), *After),
				Opens.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("  -  %s"), *Opens),
				Replaces ? *FString::Printf(TEXT("  -  REPLACES %s"), *Replaces->Name.ToString()) : TEXT("")));
			// Concords blend their two forces' colours, so the card reads as both before you read a word.
			const FLinearColor Base = !Aug ? Bone : (BabelAugments::IsConcord(*Aug)
				? FMath::Lerp(ForceColor(Aug->Force), ForceColor(Aug->SecondForce), 0.5f) * 1.15f
				: (BabelAugments::IsDuo(*Aug) ? Gold : ForceColor(Aug->Force)));
			Colors.Add(Replaces ? FLinearColor(1.f, 0.7f, 0.35f) : Base);
		}
		break;

	case EBabelRewardKind::Gear:
		Title = TEXT("THE RIVAL'S SPOILS  -  TAKE ONE");
		for (const FName& Id : Step->Options)
		{
			const FBabelItemDef* Item = Build->ResolveItem(Id);
			if (!Item)
			{
				continue;
			}
			FString Reason;
			const bool bCan = Build->CanEquip(Id, Reason);
			const EBabelRarity Rarity = Build->GetItemRarity(Id);
			Names.Add(Build->GetItemName(Id));
			FString Summary = FString::Printf(TEXT("%s %s"), *BabelLoot::RarityName(Rarity).ToUpper(), *BabelText::SlotName(Item->Slot));
			if (Item->bIsWeapon)
			{
				Summary += FString::Printf(TEXT("  %d + %dd%d %s"), Item->Weapon.BaseDamage, Item->Weapon.DiceCount, Item->Weapon.DiceSides,
					*BabelDamage::TypeName(Item->Weapon.DamageType));
			}
			if (Item->Armor) Summary += FString::Printf(TEXT("  Armor %d"), Item->Armor);
			if (Item->PoiseRating) Summary += FString::Printf(TEXT("  Poise %d"), Item->PoiseRating);
			if (Item->Ward) Summary += FString::Printf(TEXT("  Ward %d"), Item->Ward);
			for (const FBabelStatBonus& B : Item->StatBonuses) Summary += FString::Printf(TEXT("  %+d %s"), B.Amount, *BabelText::StatShort(B.Stat));
			if (Item->Set != EBabelSetId::None) Summary += FString::Printf(TEXT("  [%s %d/4]"), *BabelText::SetName(Item->Set), Build->CountSetPieces(Item->Set));
			const FString Rolls = Build->DescribeItemRolls(Id);
			if (!Rolls.IsEmpty()) Summary += FString::Printf(TEXT(".  %s"), *Rolls);
			Lines1.Add(Summary);
			const FName Worn = Build->GetEquippedFor(Id);
			const FString Req = Build->GetItemRequirement(Id).Describe();
			FString Footer = Req.IsEmpty() ? FString() : FString::Printf(TEXT("needs %s  -  "), *Req);
			Footer += bCan
				? (Worn.IsNone() ? FString(TEXT("equips now")) : FString::Printf(TEXT("replaces %s"), *Build->GetItemName(Worn)))
				: FString::Printf(TEXT("%s: to your pack (%d/%d)"), *Reason, Build->GetBag().Num(), Build->GetBackpackCapacity());
			Lines2.Add(Footer);
			Colors.Add(bCan ? BabelLoot::RarityColor(Rarity) : Bad);
		}
		Names.Add(TEXT("Leave it"));
		Lines1.Add(TEXT("Travel light."));
		Lines2.Add(FString());
		Colors.Add(Dim);
		break;

	case EBabelRewardKind::Skill:
		Title = TEXT("THE TOWER TEACHES YOU  -  LEARN OR DEEPEN A SKILL");
		for (const FName& Id : Step->Options)
		{
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Id);
			if (!Def)
			{
				continue;
			}
			const FBabelLearnedSkill* Known = Build->FindLearnedSkill(Id);
			FBabelLearnedSkill Next;
			Next.Id = Id;
			Next.Rank = Known ? Known->Rank + 1 : 1;
			Next.Rune = Known ? Known->Rune : INDEX_NONE;
			FBabelWeaponArt Preview;
			BabelSkills::BuildMove(Next, Preview);

			const FString Role = FString::Printf(TEXT("[%s]  "), *BabelSkills::RoleName(BabelSkills::RoleOf(Preview)));
			Names.Add(Role + (Known ? FString::Printf(TEXT("%s  %d > %d"), *Def->GetName().ToString(), Known->Rank, Next.Rank) : Def->GetName().ToString()));
			Lines1.Add(Def->Move.Description.ToString());
			FString Footer = FString::Printf(TEXT("%s %s  -  %s"), *BabelSkills::SchoolName(Def->School), *BabelAttunement::Circle(*Def), *BabelSkills::Summarize(Preview));
			if (!Known)
			{
				// Say when learning this one attunes the school (2 or 4 of it on the bar).
				const int32 After = BabelAttunement::CountOnBar(Build->GetSkills(), Def->School) + 1;
				if (After == BabelAttunement::MinorAt || After == BabelAttunement::MajorAt)
				{
					Footer += FString::Printf(TEXT("  -  ATTUNES: %s"), *BabelAttunement::Describe(Def->School, BabelAttunement::TierFor(After)).ToString());
				}
			}
			if (Known && Next.Rank == BabelSkills::RuneRank && Next.Rune == INDEX_NONE)
			{
				Footer += TEXT("  -  unlocks a rune");
			}
			else if (Known && Next.Rank == BabelMasteries::MasteryRank)
			{
				Next.Mastery = NAME_None;
				const int32 Offers = BabelMasteries::OptionsFor(Next).Num();
				if (Offers > 0)
				{
					Footer += FString::Printf(TEXT("  -  MASTERY: choose 1 of %d"), Offers);
				}
			}
			// Combo fields: what part this skill plays, and the combo it makes with what's already on your bar.
			const FString ComboRole = BabelCombo::DescribeMoveRole(Preview);
			if (!ComboRole.IsEmpty())
			{
				Footer += FString::Printf(TEXT("  -  %s"), *ComboRole);
			}
			TArray<FString> Pairs;
			for (const FBabelLearnedSkill& Other : Build->GetSkills())
			{
				if (Other.Id == Id)
				{
					continue;
				}
				FBabelWeaponArt OtherMove;
				BabelSkills::BuildMove(Other, OtherMove);
				const FString Pair = BabelCombo::PairName(Preview, OtherMove);
				if (!Pair.IsEmpty())
				{
					Pairs.Add(FString::Printf(TEXT("%s with %s"), *Pair.ToUpper(), *OtherMove.Name.ToString()));
				}
			}
			if (Pairs.Num())
			{
				Footer += FString::Printf(TEXT("  -  COMBOS: %s"), *FString::Join(Pairs, TEXT(", ")));
			}
			Lines2.Add(Known ? Footer : FString::Printf(TEXT("NEW  %s"), *Footer));
			Colors.Add(Known ? Bone : BabelAttunement::Color(Def->School));
		}
		break;

	case EBabelRewardKind::Rune:
	{
		const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Step->Subject);
		Title = FString::Printf(TEXT("%s REACHED RANK %d  -  CHOOSE A RUNE"), Def ? *Def->GetName().ToString().ToUpper() : TEXT("A SKILL"), BabelSkills::RuneRank);
		if (Def)
		{
			const FBabelLearnedSkill* Known = Build->FindLearnedSkill(Def->Id);
			for (int32 r = 0; r < Def->Runes.Num(); ++r)
			{
				FBabelLearnedSkill WithRune = Known ? *Known : FBabelLearnedSkill();
				WithRune.Id = Def->Id;
				WithRune.Rune = r;
				FBabelWeaponArt Preview;
				BabelSkills::BuildMove(WithRune, Preview);
				Names.Add(Def->Runes[r].Name.ToString());
				Lines1.Add(Def->Runes[r].Description.ToString());
				Lines2.Add(BabelSkills::Summarize(Preview));
				Colors.Add(Gold);
			}
		}
		break;
	}

	case EBabelRewardKind::Trophy:
	{
		const FBabelEnemyDef* Guardian = BabelEnemyCatalog::FindEnemy(Step->Subject);
		Title = FString::Printf(TEXT("%s FALLS  -  CLAIM A TROPHY"), Guardian ? *Guardian->Name.ToString().ToUpper() : TEXT("THE GUARDIAN"));
		for (const FName& Id : Step->Options)
		{
			if (const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Id))
			{
				Names.Add(FString::Printf(TEXT("TROPHY  %s"), *Aug->Name.ToString()));
				Lines1.Add(Aug->Description.ToString());
				Lines2.Add(FString::Printf(TEXT("legendary  -  %s  -  takes no slot"), *BabelText::ForceName(Aug->Force)));
				Colors.Add(FLinearColor(1.f, 0.78f, 0.3f));
			}
		}
		break;
	}

	case EBabelRewardKind::SpellSchool:
	case EBabelRewardKind::Spell:
	{
		const UBabelSpellbookComponent* Book = Champion->GetSpellbook();
		Title = Step->Kind == EBabelRewardKind::SpellSchool
			? FString(TEXT("THE OLD WORDS STILL WORK  -  CHOOSE HOW YOU SPEAK THEM"))
			: FString::Printf(TEXT("%s  -  CHOOSE A SPELLCRAFT"), Book ? *BabelSpells::School(Book->GetSchool()).Name.ToString().ToUpper() : TEXT("MAGIC"));
		for (const FName& Option : Step->Options)
		{
			const FName Inflect = BabelSpells::ParseInflectOption(Option);
			if (!Inflect.IsNone())
			{
				const FBabelSpellWord* W = BabelSpells::FindWord(Inflect);
				Names.Add(FString::Printf(TEXT("INFLECTION  %s"), *BabelSpells::InflectionName(Inflect).ToString()));
				Lines1.Add(BabelSpells::InflectionDescription(Inflect).ToString());
				Lines2.Add(W ? FString::Printf(TEXT("changes %s for good"), *W->Name.ToString()) : FString());
				Colors.Add(W ? BabelSpells::ElementColor(W->Element) : Gold);
				continue;
			}
			if (const FBabelImbueDef* Imbue = BabelImbues::FindById(BabelSpells::ParseImbueOption(Option)))
			{
				const int32 Have = Book ? Book->GetLoadout().RankOf(Imbue->Imbue) : 0;
				const EBabelImbue Current = Book ? Book->GetLoadout().In(Imbue->Slot) : EBabelImbue::None;
				const FBabelImbueDef* Replaced = Current != Imbue->Imbue ? BabelImbues::Find(Current) : nullptr;
				Names.Add(Have > 0 ? FString::Printf(TEXT("IMBUE  %s  %d > %d"), *Imbue->Name.ToString(), Have, Have + 1)
					: FString::Printf(TEXT("IMBUE  %s"), *Imbue->Name.ToString()));
				Lines1.Add(BabelImbues::Describe(Imbue->Imbue, Have + 1));
				Lines2.Add(FString::Printf(TEXT("%s attacks%s"), *BabelImbues::SlotName(Imbue->Slot),
					Replaced ? *FString::Printf(TEXT("  -  replaces %s"), *Replaced->Name.ToString()) : TEXT("")));
				Colors.Add(Imbue->Element != EBabelSpellElement::None ? BabelSpells::ElementColor(Imbue->Element) : FLinearColor(0.8f, 0.75f, 1.f));
				continue;
			}
			EBabelSpellSchool School;
			EBabelSpellPerk Perk;
			FName WordId;
			if (!BabelSpells::ParseOption(Option, School, Perk, WordId))
			{
				continue;
			}
			if (School != EBabelSpellSchool::None)
			{
				const FBabelSchoolDef& S = BabelSpells::School(School);
				Names.Add(FString::Printf(TEXT("SCHOOL  %s"), *S.Name.ToString()));
				Lines1.Add(S.Description.ToString());
				Lines2.Add(S.Rule.ToString());
				Colors.Add(S.Color);
			}
			else if (const FBabelPerkDef* P = BabelSpells::FindPerk(Perk))
			{
				const int32 Have = Book ? Book->GetPerkStacks(Perk) : 0;
				Names.Add(P->MaxStacks > 1 ? FString::Printf(TEXT("%s  %d > %d"), *P->Name.ToString(), Have + 1, Have + 2) : P->Name.ToString());
				Lines1.Add(P->Description.ToString());
				Lines2.Add(P->School == EBabelSpellSchool::None ? FString(TEXT("any school")) : BabelSpells::School(P->School).Name.ToString());
				Colors.Add(P->School == EBabelSpellSchool::None ? Bone : BabelSpells::School(P->School).Color);
			}
			else if (const FBabelSpellWord* W = BabelSpells::FindWord(WordId))
			{
				FBabelWeaponArt Move;
				FString Footer = BabelSpells::Spelling(*W);
				if (Book && BabelSpells::BuildSpell(WordId, Book->GetMaxPages() > 0 ? Book->MakeCaster() : FBabelSpellCaster(), Move))
				{
					Footer += FString::Printf(TEXT("  -  %d + %dd%d %s  -  %.0fs"), Move.Hit.BaseDamage, Move.Hit.DiceCount, Move.Hit.DiceSides,
						*BabelDamage::TypeName(Move.Hit.DamageType), Move.Cooldown);
				}
				if (Book && Book->GetPages().Num() >= Book->GetMaxPages() && Book->GetPages().Num() > 0)
				{
					if (const FBabelSpellWord* Old = BabelSpells::FindWord(Book->GetPages()[0]))
					{
						Footer += FString::Printf(TEXT("  -  replaces %s"), *Old->Name.ToString());
					}
				}
				Names.Add(FString::Printf(TEXT("NEW WORD  %s"), *W->Name.ToString()));
				Lines1.Add(W->Description.ToString());
				Lines2.Add(Footer);
				Colors.Add(BabelSpells::ElementColor(W->Element));
			}
		}
		break;
	}

	case EBabelRewardKind::Discipline:
	{
		const UBabelDisciplineComponent* Way = Champion->GetDiscipline();
		const FBabelDisciplineLoadout Have = Way ? Way->GetLoadout() : FBabelDisciplineLoadout();
		Title = Have.HasAny() ? FString(TEXT("THE OPEN HAND  -  DEEPEN YOUR DISCIPLINE")) : FString(TEXT("THE OPEN HAND  -  CHOOSE HOW YOU FIGHT"));
		for (const FName& Option : Step->Options)
		{
			EBabelForm Form;
			EBabelTechnique Technique;
			EBabelVow Vow;
			if (!BabelDiscipline::ParseOption(Option, Form, Technique, Vow))
			{
				continue;
			}
			if (const FBabelFormDef* F = BabelDiscipline::Find(Form))
			{
				const bool bRankUp = Have.Form == Form;
				const int32 Next = bRankUp ? FMath::Min(BabelDiscipline::MaxRank, Have.FormRank + 1) : 1;
				const FBabelFormDef* Old = BabelDiscipline::Find(Have.Form);
				Names.Add(bRankUp ? FString::Printf(TEXT("FORM  %s  %d > %d"), *F->Name.ToString(), Have.FormRank, Next) : FString::Printf(TEXT("FORM  %s"), *F->Name.ToString()));
				Lines1.Add(BabelDiscipline::DescribeForm(Form, Next));
				Lines2.Add(!bRankUp && Old ? FString::Printf(TEXT("chain finisher  -  replaces %s"), *Old->Name.ToString()) : FString(TEXT("chain finisher")));
				Colors.Add(F->Color);
			}
			else if (const FBabelTechniqueDef* T = BabelDiscipline::Find(Technique))
			{
				const bool bRankUp = Have.Technique == Technique;
				const int32 Next = bRankUp ? FMath::Min(BabelDiscipline::MaxRank, Have.TechniqueRank + 1) : 1;
				const FBabelTechniqueDef* Old = BabelDiscipline::Find(Have.Technique);
				Names.Add(bRankUp ? FString::Printf(TEXT("TECHNIQUE  %s  %d > %d"), *T->Name.ToString(), Have.TechniqueRank, Next)
					: FString::Printf(TEXT("TECHNIQUE  %s"), *T->Name.ToString()));
				Lines1.Add(BabelDiscipline::DescribeTechnique(Technique, Next));
				Lines2.Add(FString::Printf(TEXT("block + light  -  %d breath%s"), FMath::RoundToInt(BabelDiscipline::TechniqueCost(Technique, Have.Vow)),
					!bRankUp && Old ? *FString::Printf(TEXT("  -  replaces %s"), *Old->Name.ToString()) : TEXT("")));
				Colors.Add(T->Color);
			}
			else if (const FBabelVowDef* V = BabelDiscipline::Find(Vow))
			{
				const FBabelVowDef* Old = BabelDiscipline::Find(Have.Vow);
				Names.Add(FString::Printf(TEXT("VOW  %s"), *V->Name.ToString()));
				Lines1.Add(V->Description.ToString());
				Lines2.Add(Old ? FString::Printf(TEXT("breaks %s"), *Old->Name.ToString()) : FString(TEXT("one vow at a time")));
				Colors.Add(V->Color);
			}
		}
		break;
	}

	case EBabelRewardKind::Mastery:
	{
		const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Step->Subject);
		const FBabelLearnedSkill* Known = Build->FindLearnedSkill(Step->Subject);
		Title = FString::Printf(TEXT("%s IS MASTERED  -  CHOOSE WHAT IT BECOMES"), Def ? *Def->GetName().ToString().ToUpper() : TEXT("A SKILL"));
		if (Def && Known)
		{
			FBabelLearnedSkill Bare = *Known;
			Bare.Mastery = NAME_None;
			FBabelWeaponArt Before;
			BabelSkills::BuildMove(Bare, Before);
			const EBabelSkillRole RoleBefore = BabelSkills::RoleOf(Before);
			for (const FName& MasteryId : Step->Options)
			{
				const FBabelSkillRune* Mastery = BabelMasteries::Find(MasteryId);
				if (!Mastery)
				{
					continue;
				}
				FBabelLearnedSkill With = Bare;
				With.Mastery = MasteryId;
				FBabelWeaponArt After;
				BabelSkills::BuildMove(With, After);
				// Show the role change: a Mastery that turns a nuke into a pull is the point of the screen.
				const EBabelSkillRole RoleAfter = BabelSkills::RoleOf(After);
				const FString RoleText = RoleAfter == RoleBefore ? FString::Printf(TEXT("[%s]  "), *BabelSkills::RoleName(RoleAfter))
					: FString::Printf(TEXT("[%s > %s]  "), *BabelSkills::RoleName(RoleBefore), *BabelSkills::RoleName(RoleAfter));
				Names.Add(RoleText + Mastery->Name.ToString());
				Lines1.Add(Mastery->Description.ToString());
				Lines2.Add(BabelSkills::Summarize(After));
				Colors.Add(FLinearColor(1.f, 0.62f, 0.25f));
			}
		}
		break;
	}

	case EBabelRewardKind::Spellcraft:
	{
		Title = TEXT("SPELLCRAFT  -  LINK A SKILL OR SET A KEYSTONE");
		for (const FName& Option : Step->Options)
		{
			FName LinkId, SkillId, KeyId;
			if (!BabelSpellcraft::ParseOption(Option, LinkId, SkillId, KeyId))
			{
				continue;
			}
			if (const FBabelKeystoneDef* K = BabelSpellcraft::FindKeystone(KeyId))
			{
				Names.Add(FString::Printf(TEXT("KEYSTONE  %s"), *K->Name.ToString()));
				Lines1.Add(K->Description.ToString());
				Lines2.Add(FString::Printf(TEXT("every %s skill, for the rest of the run"), *BabelSkills::SchoolName(K->School)));
				Colors.Add(BabelAttunement::Color(K->School));
				continue;
			}
			const FBabelLinkDef* Link = BabelSpellcraft::FindLink(LinkId);
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(SkillId);
			const FBabelLearnedSkill* Known = Build->FindLearnedSkill(SkillId);
			if (!Link || !Def || !Known)
			{
				continue;
			}
			// Show the skill before and after, so the link reads as a change, not a promise.
			FBabelWeaponArt Before;
			BabelSkills::BuildMove(*Known, Before);
			FBabelWeaponArt After = Before;
			if (Link->Apply)
			{
				Link->Apply(After);
			}
			const FName Old = Build->GetLinkOn(SkillId);
			const FBabelLinkDef* OldLink = BabelSpellcraft::FindLink(Old);
			Names.Add(FString::Printf(TEXT("LINK  %s  >  %s"), *Link->Name.ToString(), *Def->GetName().ToString()));
			Lines1.Add(Link->Description.ToString());
			Lines2.Add(FString::Printf(TEXT("%s%s"), *BabelSkills::Summarize(After), OldLink ? *FString::Printf(TEXT("  -  replaces %s"), *OldLink->Name.ToString()) : TEXT("")));
			Colors.Add(BabelAttunement::Color(Def->School));
		}
		break;
	}

	case EBabelRewardKind::Crossroad:
	{
		const int32 Tier = Build->GetPendingCrossroad();
		const FBabelIntrinsicDef& Trait = BabelIntrinsics::Get(BabelIntrinsics::ForChampion(Build->GetChampionId()));
		Title = FString::Printf(TEXT("LEVEL %d  -  A FORK IN THE ROAD  -  %s"), Build->GetLevel(), *Trait.Name.ToString().ToUpper());
		for (const FName& Id : Step->Options)
		{
			const FBabelCrossroadDef* Road = BabelCrossroads::Find(Id);
			if (!Road)
			{
				continue;
			}
			Names.Add(Road->Name.ToString());
			Lines1.Add(Road->Description.ToString());
			const FString Before = BabelCrossroads::Describe(Build->GetCrossroads());
			Lines2.Add(FString::Printf(TEXT("fork %d of %d  -  for the rest of the run%s"), Tier + 1, BabelCrossroads::NumTiers,
				Before.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("  -  so far: %s"), *Before)));
			Colors.Add(Names.Num() % 2 ? FLinearColor(0.95f, 0.7f, 0.3f) : FLinearColor(0.45f, 0.75f, 0.95f));
		}
		break;
	}

	case EBabelRewardKind::Ultimate:
		Title = TEXT("YOUR WRATH HAS A SHAPE  -  CHOOSE AN ULTIMATE");
		for (const FName& Id : Step->Options)
		{
			const FBabelUltimateDef* Def = BabelEconomyCatalog::FindUltimate(Id);
			if (!Def)
			{
				continue;
			}
			Names.Add(Def->GetName().ToString());
			Lines1.Add(Def->Move.Description.ToString());
			const FString Req = Def->Requirement.Describe();
			Lines2.Add(FString::Printf(TEXT("%s  -  %s%s"), *BabelSkills::SchoolName(Def->School), *BabelSkills::Summarize(Def->Move),
				Req.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("  -  needs %s"), *Req)));
			Colors.Add(ForceColor(Def->Force));
		}
		break;

	case EBabelRewardKind::Path:
	{
		const int32 Next = GM->GetFloorIndex() + 1;
		const TArray<FBabelFloorDef>& Floors = GM->GetFloors();
		const FBabelFloorDef* NextDef = Floors.IsValidIndex(Next) ? &Floors[Next] : nullptr;
		Title = NextDef
			? FString::Printf(TEXT("CHOOSE YOUR STAIR  -  TO %s"), *NextDef->Name.ToString().ToUpper())
			: FString(TEXT("CHOOSE YOUR STAIR"));
		for (const FName& Id : Step->Options)
		{
			const FBabelPathDef* Def = BabelPaths::Find(Id);
			if (!Def)
			{
				continue;
			}
			Names.Add(Def->Name.ToString());
			Lines1.Add(Def->Description.ToString());
			FString Footer;
			switch (Def->Path)
			{
			case EBabelPath::CountingHouse: Footer = FString::Printf(TEXT("+%d gold"), BabelPaths::CountingHouseGold(Next)); break;
			case EBabelPath::TrainingYard:
				if (const FBabelWeaponProfile* W = Build->GetWeapon())
				{
					Footer = FString::Printf(TEXT("%s: %s now"), *BabelText::FamilyName(W->Family), *BabelText::ProficiencyName(Build->GetWeaponProficiency(W->Family)));
				}
				break;
			case EBabelPath::DiceAltar:
				Footer = FString::Printf(TEXT("luck adds +%d to the roll"), FMath::Max(0, FBabelStats::Modifier(Stats.Luck)) / 2);
				break;
			default:
				Footer = Def->bNeedsWaves ? TEXT("changes the next floor") : TEXT("now");
				break;
			}
			if (NextDef)
			{
				Footer += FString::Printf(TEXT("  -  next rule: %s"), *NextDef->Rule.ToString().Left(48));
			}
			Lines2.Add(Footer);
			Colors.Add(Def->Path == EBabelPath::DiceAltar ? Gold : (Def->Path == EBabelPath::Pact ? Bad : Bone));
		}
		break;
	}

	}

	DrawCentered(Title, Gold, SW * 0.5f, SH * 0.2f, GEngine->GetLargeFont());

	const int32 N = Names.Num();
	const float CardW = FMath::Min(300.f, (SW - 120.f) / FMath::Max(1, N));
	const float CardH = 150.f;
	const float StartX = SW * 0.5f - (CardW * N + 20.f * (N - 1)) * 0.5f;
	const float CardY = SH * 0.32f;
	for (int32 i = 0; i < N; ++i)
	{
		const float CX = StartX + i * (CardW + 20.f);
		DrawPanel(CX, CardY, CardW, CardH);
		DrawRect(Colors[i], CX, CardY, CardW, 3.f);
		DrawText(FString::Printf(TEXT("[%d]"), i + 1), Gold, CX + 10.f, CardY + 10.f, GEngine->GetMediumFont());
		DrawText(Names[i], Colors[i], CX + 50.f, CardY + 10.f, GEngine->GetMediumFont());
		// Wrap the description crudely by character count; Canvas has no word wrap.
		const FString& Desc = Lines1[i];
		const int32 Wrap = FMath::Max(20, int32(CardW / 7.5f));
		float LY = CardY + 50.f;
		for (int32 Start = 0; Start < Desc.Len() && LY < CardY + CardH - 30.f; Start += Wrap)
		{
			DrawText(Desc.Mid(Start, Wrap), Bone, CX + 10.f, LY, GEngine->GetSmallFont());
			LY += 15.f;
		}
		DrawText(Lines2[i], Dim, CX + 10.f, CardY + CardH - 22.f, GEngine->GetSmallFont());
	}

	DrawCentered(TEXT("Press 1-4 (or D-pad)   -   C for your character sheet"), Dim, SW * 0.5f, CardY + CardH + 20.f, GEngine->GetSmallFont());
	if (Step->Kind == EBabelRewardKind::Shop)
	{
		DrawCentered(FString::Printf(TEXT("R (or X) to restock  -  %d gold"), GM->GetShopRerollPrice()),
			Build->GetGold() >= GM->GetShopRerollPrice() ? Gold : Dim, SW * 0.5f, CardY + CardH + 40.f, GEngine->GetSmallFont());
	}
	else if (GM->CanRerollCurrent())
	{
		DrawCentered(FString::Printf(TEXT("R (or X) to reroll  -  %d left"), GM->GetRerollsLeft()), Gold, SW * 0.5f, CardY + CardH + 40.f, GEngine->GetSmallFont());
	}
	else if (GM->GetRerollsLeft() == 0 && (Step->Kind == EBabelRewardKind::Augment || Step->Kind == EBabelRewardKind::Skill))
	{
		DrawCentered(TEXT("No rerolls left"), Dim, SW * 0.5f, CardY + CardH + 40.f, GEngine->GetSmallFont());
	}
}

void ABabelHUD::DrawRunEnd(float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!GM)
	{
		return;
	}
	const bool bWon = GM->GetPhase() == EBabelRunPhase::Victory;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), 0.f, 0.f, SW, SH);
	DrawCentered(GM->GetBanner(), bWon ? Gold : Ember, SW * 0.5f, SH * 0.16f, GEngine->GetLargeFont());

	// The climb in numbers.
	const FBabelRunStats& R = GM->GetRunStats();
	const ABabelCharacter* Player = Cast<ABabelCharacter>(GetOwningPawn());
	const UBabelBuildComponent* Build = Player ? Player->GetBuild() : nullptr;
	const float PW = FMath::Min(720.f, SW - 80.f);
	const float PX = SW * 0.5f - PW * 0.5f;
	const float PY = SH * 0.24f;
	DrawPanel(PX, PY, PW, 300.f);

	const FString Left[] = {
		FString::Printf(TEXT("Reached      %s"), *GM->GetFloorTitle()),
		FString::Printf(TEXT("Time         %.1f min"), R.GetMinutes()),
		FString::Printf(TEXT("Level        %d"), Build ? Build->GetLevel() : 1),
		FString::Printf(TEXT("Kills        %d  (%d elite)"), R.Kills, R.EliteKills),
		FString::Printf(TEXT("Rivals       %d"), R.RivalsBeaten),
		FString::Printf(TEXT("Gold earned  %d"), R.GoldEarned),
		FString::Printf(TEXT("Talismans    %d"), Build ? Build->GetTalismans().Num() : 0),
		FString::Printf(TEXT("Skills       %d"), Build ? Build->GetSkills().Num() : 0),
	};
	const FString Right[] = {
		FString::Printf(TEXT("Damage dealt   %d"), R.DamageDealt),
		FString::Printf(TEXT("Damage taken   %d"), R.DamageTaken),
		FString::Printf(TEXT("Biggest hit    %d"), R.BiggestHit),
		FString::Printf(TEXT("Crits          %d"), R.Crits),
		FString::Printf(TEXT("Parries        %d   Ripostes %d"), R.Parries, R.Ripostes),
		FString::Printf(TEXT("Perfect dodges %d"), R.PerfectDodges),
		FString::Printf(TEXT("Dash strikes   %d"), R.DashStrikes),
		FString::Printf(TEXT("Borrowed       %d   Ultimates %d"), R.MovesBorrowed, R.Ultimates),
	};
	float LY = PY + 18.f;
	constexpr int32 NumLines = UE_ARRAY_COUNT(Left);
	for (int32 i = 0; i < NumLines; ++i)
	{
		DrawText(Left[i], Bone, PX + 24.f, LY, GEngine->GetSmallFont());
		DrawText(Right[i], Bone, PX + PW * 0.5f + 10.f, LY, GEngine->GetSmallFont());
		LY += 22.f;
	}
	if (Player)
	{
		DrawCentered(FString::Printf(TEXT("%s, %s"), *Player->GetChampionName().ToString(),
			Build && !Build->GetUltimate().IsNone() ? *FString::Printf(TEXT("ultimate %s"), *Player->GetUltimateMove().Name.ToString()) : TEXT("no ultimate yet")),
			Dim, SW * 0.5f, LY + 14.f, GEngine->GetSmallFont());
	}

	DrawCentered(FString::Printf(TEXT("[1] %s as %s     [2] %s"), GM->IsSlice() ? TEXT("Fight again") : TEXT("Climb again"),
		Player ? *Player->GetChampionName().ToString() : TEXT("this champion"),
		GM->IsSlice() ? TEXT("Climb the whole tower") : TEXT("Choose another champion")), Gold, SW * 0.5f, PY + 330.f, GEngine->GetMediumFont());
}

void ABabelHUD::DrawChampionSelect(float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	const TArray<FBabelChampionDef>& All = BabelCatalog::Champions();
	if (!GM || All.Num() == 0)
	{
		return;
	}
	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.82f), 0.f, 0.f, SW, SH);
	DrawCentered(TEXT("THE TOWER OF BABEL"), Gold, SW * 0.5f, SH * 0.07f, GEngine->GetLargeFont());
	DrawCentered(TEXT("Who climbs for their tongue?"), Dim, SW * 0.5f, SH * 0.07f + 34.f, GEngine->GetSmallFont());

	const int32 Index = FMath::Clamp(GM->GetChampionSelectIndex(), 0, All.Num() - 1);
	const FBabelChampionDef& C = All[Index];

	// Neighbours either side, so you know there's more.
	const FBabelChampionDef& Prev = All[(Index + All.Num() - 1) % All.Num()];
	const FBabelChampionDef& Next = All[(Index + 1) % All.Num()];
	DrawCentered(FString::Printf(TEXT("< %s"), *Prev.Name.ToString()), Dim, SW * 0.14f, SH * 0.45f, GEngine->GetMediumFont());
	DrawCentered(FString::Printf(TEXT("%s >"), *Next.Name.ToString()), Dim, SW * 0.86f, SH * 0.45f, GEngine->GetMediumFont());

	const float PW = FMath::Min(640.f, SW * 0.55f);
	const float PX = SW * 0.5f - PW * 0.5f;
	const float PY = SH * 0.17f;
	const float PH = SH * 0.62f;
	DrawPanel(PX, PY, PW, PH);
	DrawRect(C.Tint, PX, PY, PW, 4.f);

	float Y = PY + 16.f;
	DrawCentered(C.Name.ToString().ToUpper(), C.Tint * 1.4f, SW * 0.5f, Y, GEngine->GetLargeFont());
	Y += 40.f;
	DrawCentered(FString::Printf(TEXT("%s  -  %s"), *C.Role.ToString(), *C.Culture.ToString()), Bone, SW * 0.5f, Y, GEngine->GetSmallFont());
	Y += 26.f;
	DrawCentered(FString::Printf(TEXT("STR %d   DEX %d   INT %d   LUCK %d      HP %.0f"), C.Stats.Strength, C.Stats.Dexterity, C.Stats.Intelligence,
		C.Stats.Luck, C.BaseHealth), Gold, SW * 0.5f, Y, GEngine->GetSmallFont());
	Y += 30.f;

	const FBabelItemDef* Weapon = C.StartingGear.Num() ? BabelCatalog::FindItem(C.StartingGear[0]) : nullptr;
	const FBabelSkillDef* Skill = BabelSkillCatalog::FindSkill(C.StartingSkill);
	DrawText(FString::Printf(TEXT("Weapon   %s"), Weapon ? *Weapon->Name.ToString() : TEXT("-")), Bone, PX + 24.f, Y, GEngine->GetSmallFont());
	Y += 20.f;
	DrawText(FString::Printf(TEXT("Skill    %s"), Skill ? *Skill->GetName().ToString() : TEXT("-")), Bone, PX + 24.f, Y, GEngine->GetSmallFont());
	Y += 20.f;
	if (Skill)
	{
		DrawText(FString::Printf(TEXT("         %s"), *Skill->Move.Description.ToString().Left(80)), Dim, PX + 24.f, Y, GEngine->GetSmallFont());
		Y += 20.f;
	}
	DrawText(FString::Printf(TEXT("Dashes   %d"), BabelFlow::DashChargesFor(C.Stats.Dexterity)
		+ (BabelIntrinsics::ForChampion(C.Id) == EBabelIntrinsic::ThroughTheGap ? 1 : 0)), Bone, PX + 24.f, Y, GEngine->GetSmallFont());
	Y += 30.f;

	const FBabelIntrinsicDef& Trait = BabelIntrinsics::Get(BabelIntrinsics::ForChampion(C.Id));
	if (Trait.Id != EBabelIntrinsic::None)
	{
		DrawText(FString::Printf(TEXT("INTRINSIC: %s"), *Trait.Name.ToString().ToUpper()), Gold, PX + 24.f, Y, GEngine->GetMediumFont());
		Y += 28.f;
		const FString Desc = Trait.Description.ToString();
		const int32 Wrap = FMath::Max(40, int32((PW - 48.f) / 7.f));
		int32 Start = 0;
		while (Start < Desc.Len())
		{
			// Break on a space so words stay whole.
			int32 End = FMath::Min(Desc.Len(), Start + Wrap);
			if (End < Desc.Len())
			{
				const int32 Space = Desc.Mid(Start, End - Start).Find(TEXT(" "), ESearchCase::IgnoreCase, ESearchDir::FromEnd);
				if (Space > 0)
				{
					End = Start + Space;
				}
			}
			DrawText(Desc.Mid(Start, End - Start).TrimStartAndEnd(), Bone, PX + 24.f, Y, GEngine->GetSmallFont());
			Y += 18.f;
			Start = End;
		}
		DrawText(Trait.Synergy.ToString(), Dim, PX + 24.f, Y + 4.f, GEngine->GetSmallFont());
	}

	// What the Tower remembers: this champion's record, and whose colours fly over the hall.
	if (const UBabelSaveGame* Save = GM->GetSave())
	{
		const FBabelChampionRecord* Rec = Save->FindRecord(C.Id);
		const FString RecText = Rec && Rec->Runs > 0
			? FString::Printf(TEXT("Climbs %d    Summits %d    Best floor %d"), Rec->Runs, Rec->Wins, Rec->BestFloor)
			: FString(TEXT("Has never climbed"));
		DrawCentered(RecText, Dim, SW * 0.5f, PY + PH - 48.f, GEngine->GetSmallFont());

		const FName Conqueror = Save->GetConqueror();
		if (const FBabelChampionDef* Conq = Conqueror.IsNone() ? nullptr : BabelCatalog::FindChampion(Conqueror))
		{
			const float BW = FMath::Min(520.f, SW * 0.5f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), SW * 0.5f - BW * 0.5f, SH * 0.115f + 30.f, BW, 26.f);
			DrawRect(Conq->Tint, SW * 0.5f - BW * 0.5f, SH * 0.115f + 30.f, 6.f, 26.f);
			DrawCentered(FString::Printf(TEXT("%s's colours fly over your hall. They wait at the Summit."), *Conq->Name.ToString()),
				Conq->Tint * 1.4f, SW * 0.5f, SH * 0.115f + 34.f, GEngine->GetSmallFont());
		}
	}

	DrawCentered(FString::Printf(TEXT("%d / %d"), Index + 1, All.Num()), Dim, SW * 0.5f, PY + PH - 26.f, GEngine->GetSmallFont());
	DrawCentered(TEXT("[1] Previous     [2] Next     [3] Climb     [4] Random"), Gold, SW * 0.5f, PY + PH + 18.f, GEngine->GetMediumFont());
}

void ABabelHUD::DrawPauseMenu(float SW, float SH)
{
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.f, 0.f, SW, SH);
	DrawCentered(TEXT("PAUSED"), Gold, SW * 0.5f, SH * 0.18f, GEngine->GetLargeFont());
	const FString Options[] = { TEXT("[1] Resume"), TEXT("[2] Restart the climb"), TEXT("[3] Choose another champion"), TEXT("[4] Quit") };
	float Y = SH * 0.28f;
	for (const FString& Line : Options)
	{
		DrawCentered(Line, Bone, SW * 0.5f, Y, GEngine->GetMediumFont());
		Y += 30.f;
	}
	if (const ABabelGameMode* PauseGM = GetWorld()->GetAuthGameMode<ABabelGameMode>())
	{
		DrawCentered(FString::Printf(TEXT("[H] Tips: %s"), PauseGM->IsCoachEnabled() ? TEXT("on") : TEXT("off")), Dim, SW * 0.5f, Y, GEngine->GetSmallFont());
		Y += 24.f;
	}
	// The whole control scheme in one place.
	Y += 20.f;
	const FString Controls[] = {
		TEXT("Move WASD / left stick      Light LMB / RB      Heavy RMB / RT      Block (tap to parry) Shift / LB"),
		TEXT("Dash Space / B (charges refill; chain them)      Hold to sprint      Lock on Tab / right stick"),
		TEXT("Weapon art Q / Y      Skills 1-4 / D-pad      Ultimate F / LT      Borrowed move E / left stick"),
		TEXT("Attack out of a dash: dash strike.   After a hit lands: cancel into a dash or a skill."),
		TEXT("Riposte a champion to borrow their best move (Prong: parries too).   C / View: character sheet."),
	};
	for (const FString& Line : Controls)
	{
		DrawCentered(Line, Dim, SW * 0.5f, Y, GEngine->GetSmallFont());
		Y += 20.f;
	}
}

void ABabelHUD::DrawFlow(ABabelCharacter* Champion, float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!GM || GM->GetPhase() == EBabelRunPhase::ChampionSelect || Champion->IsDead())
	{
		return;
	}
	const float OrbR = FMath::Clamp(SH * 0.075f, 50.f, 90.f);
	const float OrbX = SW * 0.5f + 330.f;
	const float OrbTop = SH - 2.f * OrbR - 30.f;

	// Dash pips over the stamina orb: full, filling, empty.
	const FBabelDashCharges& Dashes = Champion->GetDashCharges();
	const float PipW = 18.f;
	const float PipX = OrbX - (Dashes.Max * (PipW + 4.f)) * 0.5f;
	for (int32 i = 0; i < Dashes.Max; ++i)
	{
		const float X = PipX + i * (PipW + 4.f);
		DrawRect(Iron, X, OrbTop - 14.f, PipW, 6.f);
		if (i < Dashes.Charges)
		{
			DrawRect(FLinearColor(0.75f, 0.85f, 0.95f, 1.f), X, OrbTop - 14.f, PipW, 6.f);
		}
		else if (i == Dashes.Charges)
		{
			DrawRect(FLinearColor(0.4f, 0.45f, 0.5f, 1.f), X, OrbTop - 14.f, PipW * Dashes.Progress, 6.f);
		}
	}

	// Borrowed move, left of the skill bar.
	if (Champion->HasBorrowed())
	{
		const FLinearColor Violet(0.7f, 0.4f, 0.9f, 1.f);
		const FString Label = FString::Printf(TEXT("E  %s  x%d"), *Champion->GetBorrowedMove().Name.ToString().Left(16), Champion->GetBorrowedUses());
		DrawRect(FLinearColor(0.18f, 0.1f, 0.24f, 0.9f), SW * 0.5f - 470.f, SH - 170.f, 170.f, 30.f);
		DrawRect(Violet, SW * 0.5f - 470.f, SH - 170.f, 170.f, 2.f);
		DrawCentered(Label, Violet, SW * 0.5f - 385.f, SH - 163.f, GEngine->GetSmallFont());
		DrawCentered(FString::Printf(TEXT("from %s"), *Champion->GetBorrowedFrom().ToString()), Dim, SW * 0.5f - 385.f, SH - 186.f, GEngine->GetSmallFont());
	}

	// Intrinsic readout above the skill bar.
	if (const UBabelIntrinsicComponent* Trait = Champion->GetIntrinsics())
	{
		const FString Status = Trait->GetStatusText();
		if (!Status.IsEmpty())
		{
			DrawCentered(FString::Printf(TEXT("%s: %s"), *Trait->GetDef().Name.ToString(), *Status), Gold, SW * 0.5f, SH - 200.f, GEngine->GetSmallFont());
		}
	}

	// The Architect's decree, while it binds.
	if (GM->GetActiveDecree() != EBabelDecree::None)
	{
		const FString Text = FString::Printf(TEXT("DECREE  %s  (%.0fs)"), *ABabelGameMode::DecreeName(GM->GetActiveDecree()), GM->GetDecreeTimeLeft());
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), SW * 0.5f - 260.f, SH * 0.2f - 6.f, 520.f, 30.f);
		DrawCentered(Text, Gold, SW * 0.5f, SH * 0.2f, GEngine->GetMediumFont());
	}
	// The floor's rule, always visible in small print under the top banner.
	if (GM->GetFloorRule() != EBabelFloorRule::None && (GM->GetPhase() == EBabelRunPhase::Encounter || GM->GetPhase() == EBabelRunPhase::Duel))
	{
		DrawCentered(FString::Printf(TEXT("Floor rule: %s"), *GM->GetFloor().Rule.ToString()), Dim, SW * 0.5f, 14.f, GEngine->GetSmallFont());
	}
	if (const FBabelPathDef* Stair = BabelPaths::Find(GM->GetCurrentPath()))
	{
		if (GM->GetPhase() == EBabelRunPhase::Encounter || GM->GetPhase() == EBabelRunPhase::Duel)
		{
			DrawCentered(FString::Printf(TEXT("Climbed by %s"), *Stair->Name.ToString()), Dim, SW * 0.5f, 30.f, GEngine->GetSmallFont());
		}
	}

	// First floor: the moves that aren't obvious, for the first half minute.
	if (GM->GetFloorIndex() == 0 && GM->GetRunSeconds() < 30.f && GM->GetPhase() == EBabelRunPhase::Encounter)
	{
		const float A = FMath::Clamp((30.f - GM->GetRunSeconds()) / 5.f, 0.f, 1.f);
		const FLinearColor Hint(Bone.R, Bone.G, Bone.B, A);
		DrawCentered(TEXT("Dash (Space / B) comes in charges: chain them, they refill"), Hint, SW * 0.5f, SH * 0.12f, GEngine->GetSmallFont());
		DrawCentered(TEXT("Attack out of a dash for a dash strike. Once a hit lands, cancel into a dash or a skill"), Hint, SW * 0.5f, SH * 0.12f + 18.f, GEngine->GetSmallFont());
		DrawCentered(TEXT("Riposte a staggered champion to borrow their best move, then E to cast it.  Esc / P pauses"), Hint, SW * 0.5f, SH * 0.12f + 36.f, GEngine->GetSmallFont());
	}
}

void ABabelHUD::DrawBossBar(float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	const ABabelEnemyCharacter* BossChar = GM ? GM->GetBoss() : nullptr;
	if (!BossChar || BossChar->IsDead() || !GM->IsBossFight())
	{
		return;
	}
	const FBabelEnemyDef* Def = BossChar->GetDef();
	const float Max = FMath::Max(1.f, BossChar->GetMaxHealth());
	const float Frac = FMath::Clamp(BossChar->GetHealth() / Max, 0.f, 1.f);

	const float W = FMath::Min(900.f, SW * 0.6f);
	const float X = SW * 0.5f - W * 0.5f;
	const float Y = 58.f;
	const float H = 14.f;

	DrawCentered(BossChar->GetChampionName().ToString().ToUpper(), Gold, SW * 0.5f, Y - 24.f, GEngine->GetMediumFont());
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.7f), X - 3.f, Y - 3.f, W + 6.f, H + 6.f);
	DrawRect(FLinearColor(0.18f, 0.05f, 0.04f, 1.f), X, Y, W, H);
	const bool bShifting = BossChar->GetEnemyState() == EBabelEnemyState::PhaseShift;
	const FLinearColor Fill = bShifting ? FLinearColor(1.f, 0.95f, 0.8f) : FLinearColor(0.85f, 0.62f, 0.2f);
	DrawRect(Fill, X, Y, W * Frac, H);

	// Notches where the next phases begin.
	if (Def)
	{
		for (const float T : Def->PhaseThresholds)
		{
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.9f), X + W * T - 1.5f, Y - 4.f, 3.f, H + 8.f);
		}
	}

	// Phase pips under the bar.
	const int32 Phases = BossChar->GetBossPhaseCount();
	const float PipW = 26.f;
	const float PipX = SW * 0.5f - (Phases * (PipW + 6.f) - 6.f) * 0.5f;
	for (int32 i = 0; i < Phases; ++i)
	{
		const bool bReached = i <= BossChar->GetBossPhase();
		DrawRect(bReached ? Gold : Dim * 0.6f, PipX + i * (PipW + 6.f), Y + H + 6.f, PipW, 4.f);
	}
	const FText Attack = BossChar->GetCurrentAttackName();
	if (!Attack.IsEmpty())
	{
		DrawCentered(Attack.ToString(), Bone, SW * 0.5f, Y + H + 14.f, GEngine->GetSmallFont());
	}
}

// =====================================================================================================================
// The grimoire (B): every school's spells and skills, clearly, and the old words

void ABabelHUD::DrawGrimoire(float SW, float SH)
{
	const int32 NumSchools = static_cast<int32>(EBabelSkillSchool::Count);
	const int32 Pages = NumSchools + 1;
	GrimoirePage = FMath::Clamp(GrimoirePage, 0, Pages - 1);
	const ABabelCharacter* Champion = Cast<ABabelCharacter>(GetOwningPawn());
	const UBabelBuildComponent* Build = Champion ? Champion->GetBuild() : nullptr;
	const FBabelStats Stats = Build ? Build->GetFinalStats() : FBabelStats();

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), 0.f, 0.f, SW, SH);

	// Left: the contents, with how many of each school you carry.
	const float LX = 40.f;
	float LY = 70.f;
	DrawPanel(LX - 10.f, LY - 40.f, 250.f, SH - 100.f);
	DrawText(TEXT("GRIMOIRE"), Gold, LX, LY - 30.f, GEngine->GetMediumFont());
	for (int32 i = 0; i < Pages; ++i)
	{
		const bool bHere = i == GrimoirePage;
		FString Label;
		FLinearColor Color = bHere ? Gold : Dim;
		if (i < NumSchools)
		{
			const EBabelSkillSchool School = static_cast<EBabelSkillSchool>(i);
			const int32 OnBar = Build ? BabelAttunement::CountOnBar(Build->GetSkills(), School) : 0;
			Label = FString::Printf(TEXT("%s%s%s"), bHere ? TEXT("> ") : TEXT("  "), *BabelSkills::SchoolName(School),
				OnBar > 0 ? *FString::Printf(TEXT("  (%d on bar)"), OnBar) : TEXT(""));
			if (!bHere)
			{
				Color = BabelAttunement::Color(School) * 0.8f;
				Color.A = 1.f;
			}
		}
		else
		{
			Label = FString::Printf(TEXT("%sThe Old Words"), bHere ? TEXT("> ") : TEXT("  "));
		}
		DrawText(Label, Color, LX, LY, GEngine->GetSmallFont());
		LY += 18.f;
	}
	LY += 12.f;
	DrawText(TEXT("1 / 3  turn the page"), Dim, LX, LY, GEngine->GetSmallFont());
	DrawText(TEXT("2 / 4 or B  close"), Dim, LX, LY + 15.f, GEngine->GetSmallFont());

	// Right: the page.
	const float X = 320.f;
	const float W = FMath::Min(820.f, SW - X - 40.f);
	float Y = 40.f;
	DrawPanel(X - 14.f, Y - 10.f, W + 28.f, SH - 70.f);

	if (GrimoirePage < NumSchools)
	{
		const EBabelSkillSchool School = static_cast<EBabelSkillSchool>(GrimoirePage);
		const FLinearColor SchoolColor = BabelAttunement::Color(School);
		const EBabelStat Stat = BabelSkills::SchoolStat(School);
		Y = DrawLine(BabelSkills::SchoolName(School).ToUpper(), SchoolColor, X, Y, GEngine->GetLargeFont());
		for (const FString& L : Wrap(BabelAttunement::Creed(School).ToString(), W)) { Y = DrawLine(L, Bone, X, Y); }
		Y = DrawLine(FString::Printf(TEXT("Scales with %s (yours: %d)."), *BabelText::StatShort(Stat), Stats.Get(Stat)), Dim, X, Y);

		// Attunement: what committing to this school earns, lit when you have it.
		const int32 OnBar = Build ? BabelAttunement::CountOnBar(Build->GetSkills(), School) : 0;
		const int32 Tier = BabelAttunement::TierFor(OnBar);
		Y += 4.f;
		Y = DrawLine(FString::Printf(TEXT("ATTUNEMENT  (%d on your bar)"), OnBar), Gold, X, Y);
		Y = DrawLine(FString::Printf(TEXT("  %d on bar: %s"), BabelAttunement::MinorAt, *BabelAttunement::Describe(School, 1).ToString()), Tier >= 1 ? Good : Dim, X, Y);
		Y = DrawLine(FString::Printf(TEXT("  %d on bar: %s"), BabelAttunement::MajorAt, *BabelAttunement::Describe(School, 2).ToString()), Tier >= 2 ? Good : Dim, X, Y);
		// Keystones: offered by the spellcraft shrine once you carry two of the school.
		for (const FBabelKeystoneDef& K : BabelSpellcraft::Keystones())
		{
			if (K.School != School)
			{
				continue;
			}
			const bool bHave = Build && Build->GetKeystones().Contains(K.Id);
			Y = DrawLine(FString::Printf(TEXT("KEYSTONE  %s%s"), *K.Name.ToString(), bHave ? TEXT("  (yours)") : TEXT("")), bHave ? Good : Gold, X, Y);
			for (const FString& L : Wrap(K.Description.ToString(), W - 30.f)) { Y = DrawLine(TEXT("     ") + L, Dim, X, Y); }
		}
		// Arcane: the Formulas. Memorise these.
		if (School == EBabelSkillSchool::Arcane)
		{
			const EBabelArcanePath Walked = Build ? BabelSpellcraft::WalkedPath(Build->GetKeystones()) : EBabelArcanePath::None;
			Y = DrawLine(TEXT("FORMULAS  (cast in order, each within 3s of the last)"), Gold, X, Y);
			for (const FBabelFormulaDef& F : BabelSpellcraft::Formulas())
			{
				const bool bPath = F.Path != EBabelArcanePath::None && F.Path == Walked;
				Y = DrawLine(FString::Printf(TEXT("  %s  [%s]  %s"), *F.Name.ToString(), *BabelSpellcraft::PathName(F.Path).ToString(), *BabelSpellcraft::Spell(F)),
					bPath ? Good : Bone, X, Y);
				for (const FString& L : Wrap(F.Description.ToString(), W - 30.f)) { Y = DrawLine(TEXT("     ") + L, Dim, X, Y); }
			}
		}
		Y += 6.f;

		// Every skill of the school, circle by circle.
		for (const TCHAR* Circle : { TEXT("I"), TEXT("II"), TEXT("III") })
		{
			bool bHeader = false;
			for (const FBabelSkillDef& Def : BabelSkillCatalog::Skills())
			{
				if (Def.School != School || BabelAttunement::Circle(Def) != Circle)
				{
					continue;
				}
				if (!bHeader)
				{
					Y = DrawLine(FString::Printf(TEXT("CIRCLE %s"), Circle), SchoolColor, X, Y);
					bHeader = true;
				}
				const FBabelLearnedSkill* Known = Build ? Build->FindLearnedSkill(Def.Id) : nullptr;
				FBabelWeaponArt Move;
				FBabelLearnedSkill AsKnown;
				AsKnown.Id = Def.Id;
				if (Known)
				{
					AsKnown = *Known;
				}
				BabelSkills::BuildMove(AsKnown, Move);
				const bool bCanLearn = Def.Requirement.IsMetBy(Stats);
				const FString Req = Def.Requirement.Describe();
				FString Status;
				FLinearColor NameColor = Bone;
				if (Known)
				{
					const FString Rune = Def.Runes.IsValidIndex(Known->Rune) ? FString::Printf(TEXT(", %s"), *Def.Runes[Known->Rune].Name.ToString()) : FString();
					const FBabelLinkDef* Link = BabelSpellcraft::FindLink(Build->GetLinkOn(Def.Id));
					Status = FString::Printf(TEXT("  KNOWN rank %d%s%s"), Known->Rank, *Rune, Link ? *FString::Printf(TEXT(", linked: %s"), *Link->Name.ToString()) : TEXT(""));
					NameColor = Good;
				}
				else if (!bCanLearn)
				{
					Status = TEXT("  (stats too low)");
					NameColor = Dim;
				}
				Y = DrawLine(FString::Printf(TEXT("  %s  [%s]  needs %s%s"), *Def.GetName().ToString(), *BabelSkills::RoleName(BabelSkills::RoleOf(Move)), *Req, *Status), NameColor, X, Y);
				Y = DrawLine(FString::Printf(TEXT("     %s"), *BabelSkills::Summarize(Move)), Gold * 0.9f, X, Y);
				for (const FString& L : Wrap(Def.Move.Description.ToString(), W - 30.f)) { Y = DrawLine(TEXT("     ") + L, Dim, X, Y); }
				if (Y > SH - 50.f)
				{
					break;
				}
			}
		}
		return;
	}

	// The old words: syllables, what each word does, and the reactions between them.
	Y = DrawLine(TEXT("THE OLD WORDS"), Gold, X, Y, GEngine->GetLargeFont());
	for (const FString& L : Wrap(TEXT("Three syllables: Ash (Z), Hush (X), Gale (V). Voice three and speak (G): every mix is a word. Words leave residue; the next word of a different element reacts with it. The order you speak in matters more than any one word."), W))
	{
		Y = DrawLine(L, Bone, X, Y);
	}
	Y += 6.f;
	for (const FBabelSpellWord& Word : BabelSpells::Words())
	{
		Y = DrawLine(FString::Printf(TEXT("  %s  (%s)  %s"), *Word.Name.ToString(), *BabelSpells::Spelling(Word), *BabelSpells::ElementName(Word.Element)),
			BabelSpells::ElementColor(Word.Element), X, Y);
		for (const FString& L : Wrap(Word.Description.ToString(), W - 30.f)) { Y = DrawLine(TEXT("     ") + L, Dim, X, Y); }
	}
	Y += 6.f;
	Y = DrawLine(TEXT("REACTIONS  (residue on the target + the word that hits it)"), Gold, X, Y);
	for (int32 r = 1; r < static_cast<int32>(EBabelReaction::Count); ++r)
	{
		const FBabelReactionDef& R = BabelSpells::Reaction(static_cast<EBabelReaction>(r));
		Y = DrawLine(FString::Printf(TEXT("  %s: %s"), *R.Name.ToString(), *R.Description.ToString()), R.Color, X, Y);
		if (Y > SH - 40.f)
		{
			break;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// The Broker's screen and the belt

namespace
{
	/** Name, one line of what it does, a footer and a colour for one shelf offer. */
	void ShopDescribeOffer(const FBabelShopOffer& Offer, const UBabelBuildComponent* Build, FString& Name, FString& Desc, FString& Footer, FLinearColor& Color)
	{
		Name.Reset();
		Desc.Reset();
		Footer.Reset();
		Color = Bone;
		switch (Offer.Kind)
		{
		case EBabelShopKind::Gear:
		case EBabelShopKind::BlindLot:
		{
			const FBabelItemDef* Base = Build->ResolveItem(Offer.Id);
			const FBabelForgedItem* Item = Build->FindForged(Offer.Id);
			if (!Base || !Item)
			{
				Name = TEXT("Empty hook");
				break;
			}
			Name = Build->GetItemName(Offer.Id);
			if (Offer.Kind == EBabelShopKind::BlindLot)
			{
				Desc = TEXT("Wrapped in sackcloth. Rolled rarer than the rack. You see it once it's paid for.");
				Footer = TEXT("the blind lot");
				Color = Gold;
				break;
			}
			Desc = FString::Printf(TEXT("%s %s"), *BabelLoot::RarityName(Item->Rarity), *BabelText::SlotName(Base->Slot).ToLower());
			if (Base->bIsWeapon)
			{
				Desc += FString::Printf(TEXT("  %d + %dd%d %s"), Base->Weapon.BaseDamage, Base->Weapon.DiceCount, Base->Weapon.DiceSides,
					*BabelDamage::TypeName(Base->Weapon.DamageType));
			}
			if (Base->Armor) Desc += FString::Printf(TEXT("  Armor %d"), Base->Armor);
			if (Base->Ward) Desc += FString::Printf(TEXT("  Ward %d"), Base->Ward);
			if (Base->Set != EBabelSetId::None) Desc += FString::Printf(TEXT("  [%s %d/4]"), *BabelText::SetName(Base->Set), Build->CountSetPieces(Base->Set));
			const FString Rolls = BabelLoot::DescribeRolls(*Item);
			if (!Rolls.IsEmpty()) Desc += FString::Printf(TEXT(".  %s"), *Rolls);
			const FString Req = Item->Requirement.Describe();
			FString Reason;
			const bool bCan = Build->CanEquip(Offer.Id, Reason);
			Footer = Req.IsEmpty() ? FString(TEXT("no requirement")) : FString::Printf(TEXT("needs %s"), *Req);
			if (!bCan)
			{
				Footer += FString::Printf(TEXT(" (%s)"), *Reason);
			}
			Color = bCan ? BabelLoot::RarityColor(Item->Rarity) : Bad;
			break;
		}
		case EBabelShopKind::Talisman:
		{
			const FBabelTalismanDef* Def = BabelEconomyCatalog::FindTalisman(Offer.Id);
			Name = Def ? Def->Name.ToString() : Offer.Id.ToString();
			Desc = Def ? FString::Printf(TEXT("%s.  %s"), *BabelEconomyCatalog::DescribePassives(Def->Passives), *Def->Description.ToString()) : FString();
			if (Def && Def->Tier == EBabelTalismanTier::Finished)
			{
				TArray<FString> Parts;
				for (const FName& C : Def->Components)
				{
					const FBabelTalismanDef* CDef = BabelEconomyCatalog::FindTalisman(C);
					Parts.Add(FString::Printf(TEXT("%s%s"), CDef ? *CDef->Name.ToString() : *C.ToString(), Build->GetTalismans().Contains(C) ? TEXT(" (have)") : TEXT("")));
				}
				Footer = FString::Join(Parts, TEXT(" + "));
			}
			else
			{
				Footer = FString::Printf(TEXT("component, builds into %d"), BabelEconomyCatalog::BuildsInto(Offer.Id).Num());
				if (!Build->HasTalismanRoom())
				{
					Footer = FString::Printf(TEXT("pouch full (%d/%d)"), Build->GetTalismans().Num(), BabelEconomy::MaxTalismans);
				}
			}
			Color = Def ? ForceColor(Def->Force) : Bone;
			break;
		}
		case EBabelShopKind::Supply:
		{
			const FBabelConsumableDef* Def = BabelConsumables::Find(Offer.Id);
			Name = Def ? Def->Name.ToString() : Offer.Id.ToString();
			Desc = Def ? Def->Description.ToString() : FString();
			Footer = FString::Printf(TEXT("on your belt: %d  -  belt %d/%d"), Build->CountConsumable(Offer.Id), Build->GetBelt().Num(), Build->GetBeltCapacity());
			Color = Def ? (Def->IsHealing() ? FLinearColor(0.95f, 0.35f, 0.3f) : BabelLoot::RarityColor(Def->Rarity)) : Bone;
			break;
		}
		case EBabelShopKind::Relic:
		{
			const FBabelRelicDef* Def = BabelVault::Find(Offer.Id);
			Name = Def ? Def->Name.ToString() : Offer.Id.ToString();
			Desc = Def ? Def->Description.ToString() : FString();
			const FString Req = Def ? Def->Requirement.Describe() : FString();
			const bool bCan = Build->QualifiesForRelic(Offer.Id);
			Footer = Req.IsEmpty() ? FString(TEXT("anyone may own it")) : FString::Printf(TEXT("needs %s%s"), *Req, bCan ? TEXT("") : TEXT(" (not yet)"));
			Color = bCan ? FLinearColor(1.f, 0.72f, 0.3f) : Bad;
			break;
		}
		case EBabelShopKind::Draught:
			Name = TEXT("The Physician");
			Desc = TEXT("Right now: half your health back.");
			Color = Blood;
			break;
		case EBabelShopKind::Tome:
			Name = TEXT("Tome of the Tongue");
			Desc = TEXT("Study: gain a stat point. Each tome costs more than the last.");
			Footer = FString::Printf(TEXT("%d bought this climb"), Build->GetTomesBought());
			break;
		case EBabelShopKind::Lesson:
		{
			const FBabelSkillDef* Def = BabelSkillCatalog::FindSkill(Offer.Id);
			const FBabelLearnedSkill* Known = Build->FindLearnedSkill(Offer.Id);
			Name = FString::Printf(TEXT("Lesson: %s"), Def ? *Def->GetName().ToString() : *Offer.Id.ToString());
			Desc = TEXT("A drill-master's hour: the skill gains a rank.");
			Footer = Known ? FString::Printf(TEXT("rank %d > %d"), Known->Rank, Known->Rank + 1) : FString();
			Color = Def ? ForceColor(Def->Force) : Bone;
			break;
		}
		case EBabelShopKind::Blessing:
		{
			const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Offer.Id);
			Name = FString::Printf(TEXT("Blessing: %s"), Aug ? *Aug->Name.ToString() : *Offer.Id.ToString());
			Desc = Aug ? Aug->Description.ToString() : FString();
			if (Aug)
			{
				const EBabelRarity Tier = BabelAugmentTree::Tier(*Aug);
				const FString After = BabelAugmentTree::DescribePrerequisites(Offer.Id);
				const FString Opens = BabelAugmentTree::DescribeOpens(Offer.Id);
				Footer = BabelLoot::RarityName(Tier).ToUpper();
				Footer += After.IsEmpty() ? FString() : TEXT("  ") + After;
				Footer += Opens.IsEmpty() ? FString() : TEXT("  ") + Opens;
				Color = BabelLoot::RarityColor(Tier);
			}
			break;
		}
		case EBabelShopKind::FateToken:
		{
			const ABabelGameMode* FateGM = Build->GetWorld() ? Build->GetWorld()->GetAuthGameMode<ABabelGameMode>() : nullptr;
			Name = TEXT("Fate Token");
			Desc = TEXT("A coin with the same face on both sides: one more reroll for the rest of the climb.");
			Footer = FString::Printf(TEXT("%d bought, %d rerolls now"), FateGM ? FateGM->GetFateTokensBought() : 0, FateGM ? FateGM->GetRerollsLeft() : 0);
			Color = FLinearColor(0.75f, 0.6f, 1.f);
			break;
		}
		case EBabelShopKind::Ultimate:
		{
			const FBabelUltimateDef* Def = BabelEconomyCatalog::FindUltimate(Offer.Id);
			Name = FString::Printf(TEXT("Swap ultimate: %s"), Def ? *Def->GetName().ToString() : *Offer.Id.ToString());
			Desc = Def ? Def->Move.Description.ToString() : FString();
			Color = Gold;
			break;
		}
		}
	}

	const TCHAR* ShopShelfName(EBabelShelf Shelf)
	{
		switch (Shelf)
		{
		case EBabelShelf::Arms:      return TEXT("ARMS");
		case EBabelShelf::Talismans: return TEXT("TALISMANS");
		case EBabelShelf::Supplies:  return TEXT("SUPPLIES");
		case EBabelShelf::Services:  return TEXT("SERVICES");
		case EBabelShelf::Vault:     return TEXT("THE VAULT");
		}
		return TEXT("");
	}
}

void ABabelHUD::DrawShop(ABabelCharacter* Champion, float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	UBabelBuildComponent* Build = Champion ? Champion->GetBuild() : nullptr;
	if (!GM || !Build)
	{
		return;
	}
	const int32 Cursor = GM->GetShopCursor();
	const TArray<FBabelShopOffer>& Offers = GM->GetShopOffers();
	const int32 Gold0 = Build->GetGold();

	DrawCentered(FString::Printf(TEXT("%s  -  %d GOLD"), *BabelEconomy::BrokerThemeName(GM->GetShopTheme()), Gold0), Gold, SW * 0.5f, SH * 0.05f - 18.f, GEngine->GetLargeFont());
	DrawCentered(BabelEconomy::BrokerThemeLine(GM->GetShopTheme()), Bone, SW * 0.5f, SH * 0.05f + 16.f, GEngine->GetSmallFont());
	DrawCentered(FString::Printf(TEXT("+%d this floor  -  +%d interest (1 per 10 held, up to %d)%s"), GM->GetFloorEarnings(), GM->GetLastInterest(),
		Build->GetInterestCap(), Build->GetShopPriceScale() < 1.f ? *FString::Printf(TEXT("  -  your discount: %d%%"), FMath::RoundToInt((1.f - Build->GetShopPriceScale()) * 100.f)) : TEXT("")),
		Dim, SW * 0.5f, SH * 0.05f + 34.f, GEngine->GetSmallFont());

	// Deep shelves (the Arms Dealer's rack, the Apothecary's bottles) get narrower cards so a row always fits.
	int32 Widest = 4;
	{
		int32 PerShelf[uint8(EBabelShelf::Vault) + 1] = {};
		for (const FBabelShopOffer& O : Offers)
		{
			Widest = FMath::Max(Widest, ++PerShelf[uint8(O.Shelf)]);
		}
	}
	const float LabelW = 120.f;
	const float CardW = FMath::Min(250.f, (SW - LabelW - 80.f) / Widest - 12.f);
	const float CardH = 74.f;
	const float RowGap = 12.f;
	float Y = SH * 0.05f + 64.f;
	const float X0 = 40.f + LabelW;

	// What the cursor rests on, for the detail panel.
	FString DetailName, DetailDesc, DetailFooter, DetailPrice;
	FLinearColor DetailColor = Bone;

	auto DrawCard = [&](float CX, float CY, bool bSelected, const FString& Name, const FString& Sub, const FString& Price, const FLinearColor& Color, bool bDim)
	{
		DrawPanel(CX, CY, CardW, CardH);
		DrawRect(bDim ? Dim * 0.6f : Color, CX, CY, CardW, 3.f);
		if (bSelected)
		{
			const FLinearColor Edge = Gold;
			DrawRect(Edge, CX - 3.f, CY - 3.f, CardW + 6.f, 2.f);
			DrawRect(Edge, CX - 3.f, CY + CardH + 1.f, CardW + 6.f, 2.f);
			DrawRect(Edge, CX - 3.f, CY - 3.f, 2.f, CardH + 6.f);
			DrawRect(Edge, CX + CardW + 1.f, CY - 3.f, 2.f, CardH + 6.f);
		}
		const int32 Wrap = FMath::Max(16, int32(CardW / 7.2f));
		DrawText(Name.Left(Wrap + 6), bDim ? Dim : Color, CX + 8.f, CY + 8.f, GEngine->GetSmallFont());
		DrawText(Sub.Left(Wrap + 6), Dim, CX + 8.f, CY + 28.f, GEngine->GetSmallFont());
		DrawText(Price, bDim ? Dim : Gold, CX + 8.f, CY + CardH - 22.f, GEngine->GetSmallFont());
	};

	// ---- The shelves, one row each ----
	for (uint8 S = 0; S <= uint8(EBabelShelf::Vault); ++S)
	{
		const EBabelShelf Shelf = static_cast<EBabelShelf>(S);
		bool bAny = false;
		float CX = X0;
		for (int32 i = 0; i < Offers.Num(); ++i)
		{
			if (Offers[i].Shelf != Shelf)
			{
				continue;
			}
			bAny = true;
			FString Name, Desc, Footer;
			FLinearColor Color;
			ShopDescribeOffer(Offers[i], Build, Name, Desc, Footer, Color);
			const bool bAfford = Gold0 >= Offers[i].Price;
			const FString Price = Offers[i].bSold ? FString(TEXT("SOLD")) : FString::Printf(TEXT("%d gold%s"), Offers[i].Price, bAfford ? TEXT("") : TEXT("  (short)"));
			DrawCard(CX, Y, Cursor == i, Name, Footer.IsEmpty() ? Desc : Footer, Price, bAfford ? Color : Bad, Offers[i].bSold);
			if (Cursor == i)
			{
				DetailName = Name;
				DetailDesc = Desc;
				DetailFooter = Footer;
				DetailPrice = Price;
				DetailColor = Color;
			}
			CX += CardW + 12.f;
		}
		if (bAny)
		{
			DrawText(ShopShelfName(Shelf), Gold, 40.f, Y + 26.f, GEngine->GetSmallFont());
			Y += CardH + RowGap;
		}
	}

	// ---- Your pack: backpack items, then talismans (sell with H) ----
	Y += 6.f;
	DrawText(FString::Printf(TEXT("YOUR PACK %d/%d"), Build->GetBag().Num(), Build->GetBackpackCapacity()), Gold, 40.f, Y + 26.f, GEngine->GetSmallFont());
	{
		float CX = X0;
		int32 Stop = Offers.Num();
		const float MaxX = SW - 40.f - CardW;
		for (const FName& Id : Build->GetBag())
		{
			if (CX <= MaxX)
			{
				FString Reason;
				const bool bCan = Build->CanEquip(Id, Reason);
				const FString Sell = FString::Printf(TEXT("sells for %d"), Build->GetItemSellPrice(Id));
				DrawCard(CX, Y, Cursor == Stop, Build->GetItemName(Id), bCan ? FString(TEXT("2: wear it")) : Reason, Sell,
					BabelLoot::RarityColor(Build->GetItemRarity(Id)), false);
				CX += CardW + 12.f;
			}
			if (Cursor == Stop)
			{
				DetailName = Build->GetItemName(Id);
				DetailDesc = Build->DescribeItemRolls(Id);
				const FName Worn = Build->GetEquippedFor(Id);
				DetailFooter = FString::Printf(TEXT("needs %s  -  %s"), *Build->GetItemRequirement(Id).Describe(),
					Worn.IsNone() ? TEXT("slot empty") : *FString::Printf(TEXT("you wear %s"), *Build->GetItemName(Worn)));
				DetailPrice = FString::Printf(TEXT("H sells it for %d gold"), Build->GetItemSellPrice(Id));
				DetailColor = BabelLoot::RarityColor(Build->GetItemRarity(Id));
			}
			++Stop;
		}
		for (const FName& Id : Build->GetTalismans())
		{
			const FBabelTalismanDef* Def = BabelEconomyCatalog::FindTalisman(Id);
			const FString Name = Def ? Def->Name.ToString() : Id.ToString();
			const FString Sell = FString::Printf(TEXT("sells for %d"), BabelEconomy::SellPrice(Id));
			if (CX <= MaxX)
			{
				DrawCard(CX, Y, Cursor == Stop, Name, TEXT("talisman"), Sell, Def ? ForceColor(Def->Force) : Bone, false);
				CX += CardW + 12.f;
			}
			if (Cursor == Stop)
			{
				DetailName = Name;
				DetailDesc = Def ? BabelEconomyCatalog::DescribePassives(Def->Passives) : FString();
				DetailFooter = TEXT("talisman");
				DetailPrice = FString::Printf(TEXT("H sells it for %d gold"), BabelEconomy::SellPrice(Id));
				DetailColor = Def ? ForceColor(Def->Force) : Bone;
			}
			++Stop;
		}
		if (Build->GetBag().Num() + Build->GetTalismans().Num() == 0)
		{
			DrawText(TEXT("Nothing spare. Gear you can't wear lands here; STR makes room."), Dim, X0, Y + 26.f, GEngine->GetSmallFont());
		}
		Y += CardH + RowGap;
	}

	// ---- The detail panel: the whole text of what the cursor is on ----
	{
		const float PW = FMath::Min(900.f, SW - 80.f);
		const float PX = SW * 0.5f - PW * 0.5f;
		const float PH = 110.f;
		const float PY = FMath::Min(Y + 8.f, SH - PH - 60.f);
		DrawPanel(PX, PY, PW, PH);
		DrawRect(DetailColor, PX, PY, PW, 3.f);
		DrawText(DetailName, DetailColor, PX + 12.f, PY + 10.f, GEngine->GetMediumFont());
		const int32 Wrap = FMath::Max(40, int32(PW / 7.5f));
		float LY = PY + 40.f;
		for (int32 Start = 0; Start < DetailDesc.Len() && LY < PY + PH - 34.f; Start += Wrap)
		{
			DrawText(DetailDesc.Mid(Start, Wrap), Bone, PX + 12.f, LY, GEngine->GetSmallFont());
			LY += 15.f;
		}
		DrawText(DetailFooter, Dim, PX + 12.f, PY + PH - 22.f, GEngine->GetSmallFont());
		DrawText(DetailPrice, Gold, PX + PW - 220.f, PY + PH - 22.f, GEngine->GetSmallFont());
	}

	DrawCentered(FString::Printf(TEXT("1 / 3 (D-pad) move  -  2 buy or wear  -  H (A) sell  -  R (X) restock for %d  -  4 leave"), GM->GetShopRerollPrice()),
		Dim, SW * 0.5f, SH - 40.f, GEngine->GetSmallFont());
}

void ABabelHUD::DrawBelt(ABabelCharacter* Champion, float SW, float SH)
{
	const UBabelBuildComponent* Build = Champion ? Champion->GetBuild() : nullptr;
	if (!Build)
	{
		return;
	}
	// A row of small slots above the health orb: H drinks, T uses the gold-framed one, R cycles.
	const int32 Slots = Build->GetBeltCapacity();
	const float Size = 38.f;
	const float X0 = 40.f;
	const float Y0 = SH - 230.f;
	const int32 Selected = Build->GetSelectedBeltSlot();
	const float DraughtIn = Champion->GetDraughtReadyIn();

	// Standing in one of your combo fields: say which, and what each kind of finisher would make of it.
	const EBabelComboField Underfoot = Champion->GetComboFieldUnderfoot();
	if (Underfoot != EBabelComboField::None)
	{
		const FString Burst = BabelCombo::Resolve(Underfoot, EBabelComboFinisher::Burst).Name;
		const FString Leap = BabelCombo::Resolve(Underfoot, EBabelComboFinisher::Leap).Name;
		const FString Shot = BabelCombo::Resolve(Underfoot, EBabelComboFinisher::Projectile).Name;
		const FString Sweep = BabelCombo::Resolve(Underfoot, EBabelComboFinisher::Sweep).Name;
		DrawText(FString::Printf(TEXT("%s FIELD  burst: %s  -  leap: %s  -  volley: %s  -  wave: %s"), *BabelCombo::FieldName(Underfoot).ToUpper(),
			*Burst, *Leap, *Shot, *Sweep), BabelCombo::FieldColor(Underfoot), X0, Y0 - 24.f, GEngine->GetSmallFont());
	}
	for (int32 i = 0; i < Slots; ++i)
	{
		const float X = X0 + i * (Size + 6.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X, Y0, Size, Size);
		if (!Build->GetBelt().IsValidIndex(i))
		{
			continue;
		}
		const FBabelBeltSlot& Slot = Build->GetBelt()[i];
		const FBabelConsumableDef* Def = BabelConsumables::Find(Slot.Id);
		const FLinearColor Color = Def ? (Def->IsHealing() ? FLinearColor(0.85f, 0.15f, 0.12f) : BabelLoot::RarityColor(Def->Rarity)) : Bone;
		DrawRect(Color * 0.7f, X + 4.f, Y0 + 4.f, Size - 8.f, Size - 8.f);
		if (Def && Def->IsHealing() && DraughtIn > 0.f)
		{
			// Cooldown shade drains from the top.
			const float Frac = FMath::Clamp(DraughtIn / BabelConsumables::DraughtCooldown, 0.f, 1.f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X + 4.f, Y0 + 4.f, Size - 8.f, (Size - 8.f) * Frac);
		}
		if (i == Selected)
		{
			DrawRect(Gold, X - 2.f, Y0 - 2.f, Size + 4.f, 2.f);
			DrawRect(Gold, X - 2.f, Y0 + Size, Size + 4.f, 2.f);
		}
		DrawText(Def ? Def->Name.ToString().Left(2) : TEXT("?"), Bone, X + 8.f, Y0 + 10.f, GEngine->GetSmallFont());
		DrawText(FString::Printf(TEXT("%d"), Slot.Count), Gold, X + Size - 12.f, Y0 + Size - 16.f, GEngine->GetSmallFont());
	}
	if (Build->GetBelt().IsValidIndex(Selected))
	{
		const FBabelConsumableDef* Def = BabelConsumables::Find(Build->GetBelt()[Selected].Id);
		DrawText(FString::Printf(TEXT("H draught   T %s   R next"), Def ? *Def->Name.ToString() : TEXT("")), Dim, X0, Y0 - 18.f, GEngine->GetSmallFont());
	}
}

void ABabelHUD::DrawMoment(float SW, float SH)
{
	const ABabelGameMode* GM = GetWorld()->GetAuthGameMode<ABabelGameMode>();
	if (!GM || GM->GetMoment().Kind == EBabelMoment::None)
	{
		return;
	}
	const FBabelMomentState& M = GM->GetMoment();
	const float T = GM->GetMomentElapsed();
	const bool bActive = GM->IsMomentActive();

	// Letterbox: two black bars that slide in from the edges.
	const float Bars = bActive ? BabelMoments::Letterbox(M.Kind, T) : (M.Kind == EBabelMoment::Fallen ? 1.f : 0.f);
	if (Bars > 0.f)
	{
		const float BarH = SH * 0.115f * Bars;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), 0.f, 0.f, SW, BarH);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 1.f), 0.f, SH - BarH, SW, BarH);
	}
	if (!bActive)
	{
		return;
	}

	const float A = BabelMoments::TitleAlpha(M.Kind, T);
	if (A <= 0.f || M.Title.IsEmpty())
	{
		return;
	}
	UFont* Big = GEngine->GetLargeFont();
	UFont* Small = GEngine->GetSmallFont();
	const FLinearColor TitleCol(Gold.R, Gold.G, Gold.B, A);
	const FLinearColor SubCol(Bone.R, Bone.G, Bone.B, A * 0.9f);
	const FLinearColor Shade(0.f, 0.f, 0.f, 0.55f * A);

	switch (M.Kind)
	{
	case EBabelMoment::FloorIntro:
	{
		// Centred card: the floor's name, a gold rule that draws outward, the rule of the floor beneath.
		const float CY = SH * 0.36f;
		const float Rise = (1.f - BabelMoments::EaseOutCubic(FMath::Clamp((T - 0.5f) / 0.6f, 0.f, 1.f))) * 18.f;
		const float Scale = 1.6f;
		float W = 0.f, H = 0.f;
		GetTextSize(M.Title, W, H, Big, Scale);
		DrawRect(Shade, SW * 0.5f - W * 0.5f - 60.f, CY - 16.f + Rise, W + 120.f, H + 64.f);
		DrawCentered(M.Title, TitleCol, SW * 0.5f, CY + Rise, Big, Scale);
		const float RuleW = (W + 80.f) * BabelMoments::EaseOutCubic(FMath::Clamp((T - 0.7f) / 0.5f, 0.f, 1.f));
		DrawRect(TitleCol, SW * 0.5f - RuleW * 0.5f, CY + H + 8.f + Rise, RuleW, 2.f);
		DrawCentered(M.Subtitle, SubCol, SW * 0.5f, CY + H + 18.f + Rise, Small, 1.2f);
		break;
	}
	case EBabelMoment::RivalEntrance:
	{
		// Name card low on the left, sliding in, with a coloured slash behind it.
		const float Slide = (1.f - BabelMoments::EaseOutCubic(FMath::Clamp((T - 0.4f) / 0.45f, 0.f, 1.f))) * -260.f;
		const float X = SW * 0.07f + Slide;
		const float Y = SH * 0.66f;
		const float Scale = 1.8f;
		float W = 0.f, H = 0.f;
		GetTextSize(M.Title, W, H, Big, Scale);
		DrawRect(FLinearColor(Ember.R * 0.5f, Ember.G * 0.3f, Ember.B * 0.2f, 0.75f * A), X - 24.f, Y - 10.f, W + 90.f, H + 46.f);
		DrawRect(FLinearColor(Ember.R, Ember.G, Ember.B, A), X - 24.f, Y - 10.f, 5.f, H + 46.f);
		DrawText(M.Title, TitleCol, X, Y, Big, Scale);
		DrawText(M.Subtitle, SubCol, X + 2.f, Y + H + 6.f, Small, 1.15f);
		DrawText(TEXT("RIVAL"), FLinearColor(Ember.R, Ember.G, Ember.B, A), X + 2.f, Y - 26.f, Small, 1.1f);
		break;
	}
	case EBabelMoment::WaveClear:
	{
		// A stamp: slams in big, settles, fades.
		const float Scale = 1.3f * BabelMoments::StampScale(T - 0.15f);
		const float CY = SH * 0.27f;
		float W = 0.f, H = 0.f;
		GetTextSize(M.Title, W, H, Big, Scale);
		DrawRect(Shade, SW * 0.5f - W * 0.5f - 40.f, CY - 10.f, W + 80.f, H + 40.f);
		DrawCentered(M.Title, TitleCol, SW * 0.5f, CY, Big, Scale);
		DrawCentered(M.Subtitle, SubCol, SW * 0.5f, CY + H + 4.f, Small);
		break;
	}
	default:
		break;
	}
}
