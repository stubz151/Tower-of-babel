// Tower of Babel combat demo.

#include "Animation/BabelMontageTiming.h"

#include "Animation/AnimMontage.h"
#include "Animation/BabelAnimNotify_GameplayEvent.h"
#include "Animation/BabelAnimNotifyState_GrantTag.h"
#include "Animation/BabelAnimSet.h"
#include "Characters/BabelCharacter.h"
#include "Core/BabelTags.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TowerOfBabel.h"

float BabelMontageTiming::FitPlayRate(float AuthoredHitTime, float DesiredWindup)
{
	if (AuthoredHitTime <= 0.f || DesiredWindup <= 0.f)
	{
		return 1.f;
	}
	// The montage plays Rate times as fast, so its impact lands at AuthoredHitTime / Rate.
	return FMath::Clamp(AuthoredHitTime / DesiredWindup, MinRate, MaxRate);
}

float BabelMontageTiming::FindEventTime(const UAnimMontage* Montage, const FGameplayTag& Tag, FName Section)
{
	if (!Montage)
	{
		return -1.f;
	}
	float SectionStart = 0.f;
	float SectionEnd = Montage->GetPlayLength();
	if (!Section.IsNone())
	{
		const int32 Index = Montage->GetSectionIndex(Section);
		if (Index != INDEX_NONE)
		{
			Montage->GetSectionStartAndEndTime(Index, SectionStart, SectionEnd);
		}
	}
	float Best = -1.f;
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		const UBabelAnimNotify_GameplayEvent* Notify = Cast<UBabelAnimNotify_GameplayEvent>(Event.Notify);
		const float T = Event.GetTriggerTime();
		if (Notify && Notify->EventTag == Tag && T >= SectionStart && T <= SectionEnd && (Best < 0.f || T - SectionStart < Best))
		{
			Best = T - SectionStart;
		}
	}
	return Best;
}

bool BabelMontageTiming::HasTagWindow(const UAnimMontage* Montage, const FGameplayTag& Tag)
{
	if (!Montage)
	{
		return false;
	}
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		const UBabelAnimNotifyState_GrantTag* State = Cast<UBabelAnimNotifyState_GrantTag>(Event.NotifyStateClass);
		if (State && State->Tag == Tag)
		{
			return true;
		}
	}
	return false;
}

BabelMontageTiming::FAudit BabelMontageTiming::Audit(const UBabelAnimSet* Set)
{
	FAudit Out;
	if (!Set)
	{
		Out.Lines.Add(TEXT("No anim set: the procedural rig is doing all the work."));
		++Out.Problems;
		return Out;
	}
	auto Problem = [&Out](const FString& Line)
	{
		Out.Lines.Add(Line);
		++Out.Problems;
	};
	auto CheckAttack = [&](const UAnimMontage* M, const FString& What)
	{
		if (!M)
		{
			Problem(FString::Printf(TEXT("%s: no montage (procedural pose)"), *What));
			return;
		}
		++Out.Montages;
		if (FindEventTime(M, BabelTags::Event_Attack_Hit) < 0.f)
		{
			Problem(FString::Printf(TEXT("%s (%s): no Event.Attack.Hit notify on the impact frame"), *What, *M->GetName()));
		}
		if (FindEventTime(M, BabelTags::Event_Attack_ChainOpen) < 0.f)
		{
			Problem(FString::Printf(TEXT("%s (%s): no Event.Attack.ChainOpen notify (cancels fall back to timers)"), *What, *M->GetName()));
		}
		if (!M->HasRootMotion())
		{
			Out.Lines.Add(FString::Printf(TEXT("%s (%s): no root motion (the code lunge moves the body instead)"), *What, *M->GetName()));
		}
	};
	for (int32 i = 0; i < Set->LightCombo.Num(); ++i)
	{
		CheckAttack(Set->LightCombo[i], FString::Printf(TEXT("Light %d"), i + 1));
	}
	CheckAttack(Set->HeavyAttack, TEXT("Heavy"));
	for (const UAnimMontage* Dodge : { Set->Dodge.Get(), Set->DodgeForward.Get(), Set->DodgeBack.Get(), Set->DodgeLeft.Get(), Set->DodgeRight.Get() })
	{
		if (Dodge)
		{
			++Out.Montages;
			if (!HasTagWindow(Dodge, BabelTags::State_Invulnerable))
			{
				Problem(FString::Printf(TEXT("Dodge (%s): no State.Invulnerable window (i-frames fall back to timers)"), *Dodge->GetName()));
			}
		}
	}
	if (!Set->Dodge)
	{
		Problem(TEXT("Dodge: no montage (procedural roll)"));
	}
	if (Set->Block)
	{
		++Out.Montages;
		if (!HasTagWindow(Set->Block, BabelTags::State_Parrying))
		{
			Problem(FString::Printf(TEXT("Block (%s): no State.Parrying window on the raise (parry falls back to timers)"), *Set->Block->GetName()));
		}
	}
	for (const UAnimMontage* React : { Set->HitReactFront.Get(), Set->HitReactBack.Get(), Set->HitReactLeft.Get(), Set->HitReactRight.Get(), Set->Stagger.Get() })
	{
		Out.Montages += React ? 1 : 0;
	}
	return Out;
}

namespace
{
	FAutoConsoleCommandWithWorld AnimAuditCommand(TEXT("babel.AnimAudit"), TEXT("Check the player's anim set for the notifies the combat needs."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			const ABabelCharacter* Player = World ? Cast<ABabelCharacter>(UGameplayStatics::GetPlayerPawn(World, 0)) : nullptr;
			const BabelMontageTiming::FAudit Audit = BabelMontageTiming::Audit(Player ? Player->GetActiveAnimSet() : nullptr);
			UE_LOG(LogBabel, Display, TEXT("Anim audit: %d montages, %d problems."), Audit.Montages, Audit.Problems);
			for (const FString& Line : Audit.Lines)
			{
				UE_LOG(LogBabel, Display, TEXT("  %s"), *Line);
			}
		}));
}
