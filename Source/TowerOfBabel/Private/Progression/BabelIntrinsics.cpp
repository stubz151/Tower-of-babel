#include "Progression/BabelIntrinsics.h"
#include "Engine/World.h"

#include "Characters/BabelCharacter.h"
#include "Combat/BabelDice.h"
#include "Combat/BabelWeaponArt.h"
#include "EngineUtils.h"

#define LOCTEXT_NAMESPACE "BabelIntrinsics"

// ---------------------------------------------------------------------------------------------------------------------
// Plain state

bool FBabelHand::Play(FName Move)
{
	if (Move.IsNone())
	{
		return false;
	}
	if (Cards.Contains(Move))
	{
		if (bForgiving)
		{
			return false; // Forgiving Table: a repeat just doesn't count
		}
		// Repeating yourself throws the hand in; this card starts the next one.
		Cards.Reset();
		bReady = false;
	}
	Cards.Add(Move);
	if (Cards.Num() >= FMath::Max(2, Need))
	{
		Cards.Reset();
		bReady = true;
		return true;
	}
	return false;
}

void FBabelMomentum::Tick(float DeltaSeconds)
{
	if (Stacks <= 0)
	{
		SinceGain = 0.f;
		DecayTimer = 0.f;
		return;
	}
	SinceGain += DeltaSeconds;
	if (SinceGain < Delay)
	{
		DecayTimer = 0.f;
		return;
	}
	// Past the delay: the first stack drops at once, then one per second.
	if (DecayTimer <= 0.f)
	{
		--Stacks;
		DecayTimer = StepSeconds;
		return;
	}
	DecayTimer -= DeltaSeconds;
	if (DecayTimer <= 0.f)
	{
		Stacks = FMath::Max(0, Stacks - 1);
		DecayTimer = Stacks > 0 ? StepSeconds : 0.f;
	}
}

bool FBabelWeave::Cast(float Now)
{
	const bool bWeaves = Now - LastCastTime <= WindowSeconds;
	Chain = bWeaves ? Chain + 1 : 0;
	LastCastTime = Now;
	if (Chain >= FMath::Max(1, BlinkNeed))
	{
		bBlinkReady = true;
		Chain = 0;
	}
	return bWeaves;
}

// ---------------------------------------------------------------------------------------------------------------------
// Catalog

namespace BabelIntrinsics
{
	const FBabelIntrinsicDef& Get(EBabelIntrinsic Id)
	{
		static const TArray<FBabelIntrinsicDef> Defs = []()
		{
			TArray<FBabelIntrinsicDef> L;
			auto Add = [&L](EBabelIntrinsic InId, const FText& Name, const FText& Desc, const FText& Synergy)
			{
				FBabelIntrinsicDef D;
				D.Id = InId;
				D.Name = Name;
				D.Description = Desc;
				D.Synergy = Synergy;
				L.Add(D);
			};
			Add(EBabelIntrinsic::None, FText::GetEmpty(), FText::GetEmpty(), FText::GetEmpty());
			Add(EBabelIntrinsic::FullHouse, LOCTEXT("FullHouse", "Full House"),
				LOCTEXT("FullHouseD", "Use three different moves in a row (light, heavy, dash strike, art, skills) to complete a hand. Your next hit adds 2d6 and takes 2s off every cooldown. Repeating a move throws the hand in."),
				LOCTEXT("FullHouseS", "Feeds on a full skill bar and cooldown reduction."));
			Add(EBabelIntrinsic::ThroughTheGap, LOCTEXT("ThroughTheGap", "Through the Gap"),
				LOCTEXT("ThroughTheGapD", "+1 dash charge. Dashing through an enemy marks it for 4s. A dash strike on a marked enemy adds 1d10 and gives a dash back. Kills refill every dash."),
				LOCTEXT("ThroughTheGapS", "Feeds on DEX, crit range and anything that rewards kills."));
			Add(EBabelIntrinsic::Momentum, LOCTEXT("Momentum", "Momentum"),
				LOCTEXT("MomentumD", "Dashes and landed hits build Momentum (up to 5): +1 damage per stack. After a skill, your next dash within 1.5s is free. At 5 stacks your next heavy spends it all: +1d6 per stack and double poise damage."),
				LOCTEXT("MomentumS", "Feeds on fast weapons, skills with short cooldowns and heavy hitters."));
			Add(EBabelIntrinsic::WildGrowth, LOCTEXT("WildGrowth", "Wild Growth"),
				LOCTEXT("WildGrowthD", "When an afflicted enemy dies, its burn, chill, sunder and bleed spread to everyone within 4m. Area skills heal you 2 for every enemy caught."),
				LOCTEXT("WildGrowthS", "Feeds on status weapons, status augments and big areas."));
			Add(EBabelIntrinsic::TongueThief, LOCTEXT("TongueThief", "Tongue-Thief"),
				LOCTEXT("TongueThiefD", "Parrying or riposting a champion steals their best move. Prong's borrowed moves last two casts, hit harder (+2, +1 die) and each cast takes 3s off your skills."),
				LOCTEXT("TongueThiefS", "Feeds on parry timing, INT and duels against strong rivals."));
			Add(EBabelIntrinsic::Overcharge, LOCTEXT("Overcharge", "Overcharge"),
				LOCTEXT("OverchargeD", "A skill cast within 2.5s of another is a weave: no stamina, +1 die. Three weaves in a row turn your next dodge into a blink (further, untouchable the whole way)."),
				LOCTEXT("OverchargeS", "Feeds on a full skill bar and cooldown reduction."));
			Add(EBabelIntrinsic::ColdBlood, LOCTEXT("ColdBlood", "Cold Blood"),
				LOCTEXT("ColdBloodD", "Your dashes body-check whoever you run into (knockback, 20 poise damage). Below 40% health your blood runs cold: 12% lifesteal and half poise damage taken."),
				LOCTEXT("ColdBloodS", "Feeds on max health, armor and lifesteal."));
			return L;
		}();
		const FBabelIntrinsicDef* Found = Defs.FindByPredicate([Id](const FBabelIntrinsicDef& D) { return D.Id == Id; });
		return Found ? *Found : Defs[0];
	}

	EBabelIntrinsic ForChampion(FName ChampionId)
	{
		if (ChampionId == TEXT("Bard")) return EBabelIntrinsic::FullHouse;
		if (ChampionId == TEXT("Silhouette")) return EBabelIntrinsic::ThroughTheGap;
		if (ChampionId == TEXT("Brawn")) return EBabelIntrinsic::Momentum;
		if (ChampionId == TEXT("Aurene")) return EBabelIntrinsic::WildGrowth;
		if (ChampionId == TEXT("Prong")) return EBabelIntrinsic::TongueThief;
		if (ChampionId == TEXT("Fizz")) return EBabelIntrinsic::Overcharge;
		if (ChampionId == TEXT("Lizard")) return EBabelIntrinsic::ColdBlood;
		return EBabelIntrinsic::None;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Component

UBabelIntrinsicComponent::UBabelIntrinsicComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

ABabelCharacter* UBabelIntrinsicComponent::GetChampion() const
{
	return Cast<ABabelCharacter>(GetOwner());
}

void UBabelIntrinsicComponent::SetIntrinsic(EBabelIntrinsic InId)
{
	Id = InId;
	Tuning = FBabelCrossroadTuning();
	ResetForFight();
}

void UBabelIntrinsicComponent::SetCrossroads(const TArray<FName>& Taken)
{
	Tuning = BabelCrossroads::Tune(Taken);
	ApplyTuning();
}

void UBabelIntrinsicComponent::ApplyTuning()
{
	Hand.Need = Tuning.HandSize;
	Hand.bForgiving = Tuning.bForgivingHand;
	Momentum.Cap = FMath::Max(1, Tuning.MomentumMax);
	Momentum.Delay = Tuning.MomentumDecayDelay;
	Momentum.StepSeconds = FMath::Max(0.1f, Tuning.MomentumStepSeconds);
	Momentum.Stacks = FMath::Min(Momentum.Stacks, Momentum.Cap);
	Weave.WindowSeconds = Tuning.WeaveWindow;
	Weave.BlinkNeed = Tuning.BlinkAt;
}

void UBabelIntrinsicComponent::ResetForFight()
{
	Hand.Clear();
	Momentum = FBabelMomentum();
	Weave.Reset();
	ApplyTuning();
	if (Id == EBabelIntrinsic::Momentum && Tuning.bStartFull)
	{
		Momentum.Stacks = Momentum.Cap; // Hot Start
	}
	BlinkStrikeUntil = -1.f;
	LastWordUntil = -1.f;
	bFreeDash = false;
	Marks.Reset();
	CheckedThisDash.Reset();
	bInDash = false;
}

FString UBabelIntrinsicComponent::GetStatusText() const
{
	switch (Id)
	{
	case EBabelIntrinsic::FullHouse:
		return Hand.bReady ? FString(TEXT("FULL HOUSE: next hit")) : FString::Printf(TEXT("Hand %d/%d"), Hand.Cards.Num(), Hand.Need);
	case EBabelIntrinsic::ThroughTheGap:
	{
		int32 Live = 0;
		const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
		for (const TPair<TWeakObjectPtr<ABabelCharacter>, float>& Pair : Marks)
		{
			Live += (Pair.Key.IsValid() && Pair.Value > Now) ? 1 : 0;
		}
		return Live > 0 ? FString::Printf(TEXT("%d marked"), Live) : FString();
	}
	case EBabelIntrinsic::Momentum:
		return Momentum.IsFull() ? FString(TEXT("MOMENTUM FULL: heavy!")) : FString::Printf(TEXT("Momentum %d/%d%s"), Momentum.Stacks, Momentum.Cap,
			bFreeDash ? TEXT("  free dash") : TEXT(""));
	case EBabelIntrinsic::Overcharge:
		return Weave.bBlinkReady ? FString(TEXT("BLINK READY")) : (Weave.Chain > 0 ? FString::Printf(TEXT("Weave %d/%d"), Weave.Chain, Weave.BlinkNeed) : FString());
	case EBabelIntrinsic::ColdBlood:
		return IsColdBloodActive() ? FString(TEXT("COLD BLOOD")) : FString();
	default:
		return FString();
	}
}

void UBabelIntrinsicComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Momentum.Tick(DeltaTime);
	if (bFreeDash && GetWorld() && GetWorld()->GetTimeSeconds() > FreeDashUntil)
	{
		bFreeDash = false;
	}
}

int32 UBabelIntrinsicComponent::GetBonusDashCharges() const
{
	return (Id == EBabelIntrinsic::ThroughTheGap ? 1 : 0) + Tuning.ExtraDashCharges;
}

void UBabelIntrinsicComponent::ModifyDash(FBabelDodgeShape& Shape)
{
	if (Id == EBabelIntrinsic::Overcharge && Weave.bBlinkReady)
	{
		Weave.bBlinkReady = false;
		Shape.DistanceScale *= 1.6f;
		Shape.DurationScale *= 0.8f;
		Shape.InvulnerableScale = 10.f; // capped at the dodge's length: untouchable the whole way
		Shape.RecoveryScale *= 0.5f;
		if (Tuning.bBlinkStrike && GetWorld())
		{
			BlinkStrikeUntil = GetWorld()->GetTimeSeconds() + 2.f;
		}
		if (ABabelCharacter* C = GetChampion())
		{
			C->Popup(TEXT("BLINK"), Tuning.bBlinkStrike ? TEXT("next hit +1d12") : FString(), FLinearColor(0.45f, 0.6f, 1.f));
			if (Tuning.bBlinkRefundsDash)
			{
				C->RefundDashCharges(1);
			}
		}
	}
}

bool UBabelIntrinsicComponent::ConsumeFreeDash()
{
	if (bFreeDash)
	{
		bFreeDash = false;
		if (Tuning.FreeDashStacks > 1)
		{
			Momentum.Gain(Tuning.FreeDashStacks - 1); // Second Wind (the dash itself builds the first)
		}
		return true;
	}
	return false;
}

void UBabelIntrinsicComponent::OnDashStarted()
{
	bInDash = true;
	CheckedThisDash.Reset();
	if (Id == EBabelIntrinsic::Momentum)
	{
		Momentum.Gain();
	}
}

void UBabelIntrinsicComponent::OnDashEnded()
{
	bInDash = false;
	CheckedThisDash.Reset();
}

void UBabelIntrinsicComponent::OnPassedThrough(ABabelCharacter* Enemy)
{
	if (!Enemy || CheckedThisDash.Contains(Enemy))
	{
		return;
	}
	CheckedThisDash.Add(Enemy);
	ABabelCharacter* C = GetChampion();
	if (!C)
	{
		return;
	}
	if (Id == EBabelIntrinsic::ThroughTheGap)
	{
		Marks.Add(Enemy, GetWorld()->GetTimeSeconds() + Tuning.MarkSeconds);
		Enemy->Popup(TEXT("MARKED"), FString(), FLinearColor(0.75f, 0.2f, 0.3f));
	}
	if (Id == EBabelIntrinsic::ColdBlood)
	{
		Enemy->BodyCheckedBy(C);
		if (Tuning.TailChill > 0)
		{
			Enemy->ApplyStatus(EBabelStatus::Chill, Tuning.TailChill, C);
		}
		if (Tuning.bRam)
		{
			C->RefundDashCharges(1);
		}
	}
}

bool UBabelIntrinsicComponent::IsMarked(const ABabelCharacter* Enemy) const
{
	const float* Until = Marks.Find(const_cast<ABabelCharacter*>(Enemy));
	return Until && GetWorld() && *Until > GetWorld()->GetTimeSeconds();
}

void UBabelIntrinsicComponent::ModifyBuiltMove(FBabelWeaponArt& Move) const
{
	if (Id == EBabelIntrinsic::WildGrowth && Move.UsesArea())
	{
		Move.HealPerHit += Tuning.AreaHealPerHit;
	}
}

float UBabelIntrinsicComponent::OnMoveCast(FBabelWeaponArt& Move, FName MoveKey)
{
	float StaminaScale = 1.f;
	switch (Id)
	{
	case EBabelIntrinsic::FullHouse:
		OnAttackStarted(MoveKey, false);
		break;
	case EBabelIntrinsic::Momentum:
		bFreeDash = true;
		FreeDashUntil = GetWorld()->GetTimeSeconds() + Tuning.FreeDashWindow;
		break;
	case EBabelIntrinsic::TongueThief:
		if (MoveKey == TEXT("Borrowed"))
		{
			if (Tuning.bBorrowedFree)
			{
				StaminaScale = 0.f;
			}
			const ABabelCharacter* C = GetChampion();
			if (Tuning.bLastWord && C && C->GetBorrowedUses() <= 1)
			{
				LastWordUntil = GetWorld()->GetTimeSeconds() + 2.5f;
			}
		}
		break;
	case EBabelIntrinsic::Overcharge:
		if (Weave.Cast(GetWorld()->GetTimeSeconds()))
		{
			StaminaScale = 0.f;
			Move.Hit.DiceCount += Tuning.WeaveDice;
			if (ABabelCharacter* C = GetChampion())
			{
				C->Popup(Weave.bBlinkReady ? TEXT("WEAVE - BLINK READY") : TEXT("WEAVE"), FString(), FLinearColor(0.45f, 0.6f, 1.f));
				if (Tuning.WeaveCooldownCut > 0.f)
				{
					C->ReduceCooldowns(Tuning.WeaveCooldownCut);
				}
			}
		}
		break;
	default:
		break;
	}
	return StaminaScale;
}

void UBabelIntrinsicComponent::OnAttackStarted(FName AttackKey, bool bHeavy)
{
	if (Id == EBabelIntrinsic::FullHouse && Hand.Play(AttackKey))
	{
		if (ABabelCharacter* C = GetChampion())
		{
			C->Popup(TEXT("FULL HOUSE"), FString::Printf(TEXT("next hit +%dd6"), Tuning.HandDice), FLinearColor(0.9f, 0.75f, 0.3f));
			if (Tuning.bHandRefillsDash)
			{
				C->RefundDashCharges(1);
			}
		}
		if (Tuning.bEncore)
		{
			Hand.Cards.Add(AttackKey); // Encore: this move opens the next hand
		}
	}
}

void UBabelIntrinsicComponent::ModifyOutgoing(ABabelCharacter* Victim, const FBabelAttack& Attack, bool bDashStrike, FBabelRollContext& Ctx)
{
	switch (Id)
	{
	case EBabelIntrinsic::FullHouse:
		if (Hand.bReady)
		{
			Hand.bReady = false;
			for (int32 i = 0; i < Tuning.HandDice; ++i)
			{
				Ctx.ExtraDiceSides.Add(6);
				Ctx.ExtraDiceLabels.Add(TEXT("full house"));
			}
			if (Tuning.bHandForcesMax)
			{
				Ctx.bForceMax = true; // House Edge
			}
			if (ABabelCharacter* C = GetChampion())
			{
				C->ReduceCooldowns(Tuning.HandCooldownCut);
			}
		}
		break;
	case EBabelIntrinsic::ThroughTheGap:
		if (IsMarked(Victim) && (bDashStrike || Tuning.bAnyHitCashes))
		{
			Marks.Remove(Victim);
			Cash(Victim, bDashStrike ? Tuning.MarkDie : 6, TEXT("through the gap"), Ctx);
			if (bDashStrike)
			{
				if (ABabelCharacter* C = GetChampion())
				{
					C->RefundDashCharges(Tuning.CashDashRefund);
				}
			}
		}
		break;
	case EBabelIntrinsic::Momentum:
		if (Attack.bIsHeavy && Momentum.IsFull())
		{
			const int32 Spent = Momentum.Spend();
			for (int32 i = 0; i < Spent; ++i)
			{
				Ctx.ExtraDiceSides.Add(Tuning.MomentumDie);
				Ctx.ExtraDiceLabels.Add(TEXT("momentum"));
			}
			if (Tuning.bKeepHalf)
			{
				Momentum.Gain(Spent / 2); // Wrecking Ball
			}
		}
		else
		{
			Ctx.FlatBonus += Momentum.Stacks * Tuning.MomentumPerStack;
		}
		break;
	case EBabelIntrinsic::WildGrowth:
		if (Tuning.bThorns && Victim)
		{
			Ctx.FlatBonus += Victim->GetStatusEffects().NumActive(); // Thorned
		}
		break;
	case EBabelIntrinsic::TongueThief:
		if (Attack.bIsSkill && GetWorld() && GetWorld()->GetTimeSeconds() < LastWordUntil)
		{
			LastWordUntil = -1.f;
			Ctx.bForceMax = true; // Last Word
		}
		break;
	case EBabelIntrinsic::Overcharge:
		if (GetWorld() && GetWorld()->GetTimeSeconds() < BlinkStrikeUntil)
		{
			BlinkStrikeUntil = -1.f;
			Ctx.ExtraDiceSides.Add(12);
			Ctx.ExtraDiceLabels.Add(TEXT("blink strike"));
		}
		break;
	case EBabelIntrinsic::ColdBlood:
		if (Tuning.ColdDie > 0 && IsColdBloodActive())
		{
			Ctx.ExtraDiceSides.Add(Tuning.ColdDie);
			Ctx.ExtraDiceLabels.Add(TEXT("predator"));
		}
		break;
	default:
		break;
	}
}

void UBabelIntrinsicComponent::Cash(ABabelCharacter* Victim, int32 Die, const TCHAR* Label, FBabelRollContext& Ctx) const
{
	Ctx.ExtraDiceSides.Add(Die);
	Ctx.ExtraDiceLabels.Add(Label);
	// Coup de Grace: the wounded pay twice.
	if (Tuning.bCoupDeGrace && Victim && Victim->GetHealth() < Victim->GetMaxHealth() * 0.5f)
	{
		Ctx.ExtraDiceSides.Add(Die);
		Ctx.ExtraDiceLabels.Add(TEXT("coup de grace"));
	}
}

void UBabelIntrinsicComponent::OnHitLanded(ABabelCharacter* Victim, const FBabelAttack& Attack, int32 Damage)
{
	if (Id == EBabelIntrinsic::Momentum && !Attack.bIsSkill)
	{
		Momentum.Gain();
	}
}

void UBabelIntrinsicComponent::OnKill(ABabelCharacter* Victim)
{
	ABabelCharacter* C = GetChampion();
	if (!C || !Victim)
	{
		return;
	}
	switch (Id)
	{
	case EBabelIntrinsic::ThroughTheGap:
		C->RefundDashCharges(10);
		Marks.Remove(Victim);
		break;
	case EBabelIntrinsic::WildGrowth:
	{
		const FBabelStatusSet& Statuses = Victim->GetStatusEffects();
		if (Statuses.NumActive() == 0)
		{
			break;
		}
		const FVector At = Victim->GetActorLocation();
		int32 Spread = 0;
		for (TActorIterator<ABabelCharacter> It(GetWorld()); It; ++It)
		{
			ABabelCharacter* Other = *It;
			if (Other == Victim || Other == C || Other->IsDead() || Other->GetTeam() == C->GetTeam()
				|| FVector::DistSquared(Other->GetActorLocation(), At) > FMath::Square(Tuning.SpreadRadius))
			{
				continue;
			}
			for (int32 s = 1; s < static_cast<int32>(EBabelStatus::Count); ++s)
			{
				const EBabelStatus Status = static_cast<EBabelStatus>(s);
				const int32 Stacks = Statuses.GetStacks(Status);
				if (Stacks > 0)
				{
					Other->ApplyStatus(Status, Stacks + Tuning.SpreadBonusStacks, C);
				}
			}
			if (Tuning.RotBleed > 0)
			{
				Other->ApplyStatus(EBabelStatus::Bleed, Tuning.RotBleed, C);
			}
			++Spread;
		}
		if (Spread > 0 && Tuning.BloomHeal > 0.f)
		{
			C->Heal(Tuning.BloomHeal * Spread);
		}
		if (Spread > 0)
		{
			Victim->Popup(TEXT("WILD GROWTH"), FString::Printf(TEXT("spreads to %d"), Spread), FLinearColor(0.35f, 0.75f, 0.3f));
		}
		break;
	}
	default:
		break;
	}
}

void UBabelIntrinsicComponent::EmpowerBorrowed(FBabelWeaponArt& Move) const
{
	if (Id == EBabelIntrinsic::TongueThief)
	{
		Move.Hit.BaseDamage += Tuning.BorrowedDamage;
		Move.Hit.DiceCount += Tuning.BorrowedDice;
	}
}

void UBabelIntrinsicComponent::OnBorrowedCast()
{
	if (Id == EBabelIntrinsic::TongueThief)
	{
		if (ABabelCharacter* C = GetChampion())
		{
			C->ReduceCooldowns(Tuning.BorrowedCooldownCut);
			if (Tuning.bBorrowedRefundsDash)
			{
				C->RefundDashCharges(1);
			}
		}
	}
}

bool UBabelIntrinsicComponent::IsColdBloodActive() const
{
	const ABabelCharacter* C = GetChampion();
	return Id == EBabelIntrinsic::ColdBlood && C && !C->IsDead() && C->GetHealth() < C->GetMaxHealth() * Tuning.ColdThreshold;
}

float UBabelIntrinsicComponent::GetLifestealBonus() const
{
	return IsColdBloodActive() ? Tuning.ColdLifesteal : 0.f;
}

float UBabelIntrinsicComponent::GetPoiseScale() const
{
	return IsColdBloodActive() ? Tuning.ColdPoiseScale : 1.f;
}

#undef LOCTEXT_NAMESPACE
