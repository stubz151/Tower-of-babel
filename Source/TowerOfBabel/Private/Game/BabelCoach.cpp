// Tower of Babel combat demo.

#include "Game/BabelCoach.h"

void FBabelCoach::Offer(EBabelTip Tip, float Now)
{
	if (!bEnabled || Tip >= EBabelTip::Count || HasSeen(Tip))
	{
		return;
	}
	SeenMask |= 1u << uint32(Tip);
	Queue.Add(Tip);
	Tick(Now);
}

void FBabelCoach::Tick(float Now)
{
	if (Current != EBabelTip::Count && Now - ShownAt >= ShowSeconds)
	{
		Current = EBabelTip::Count;
		ClearedAt = Now;
	}
	if (Current == EBabelTip::Count && Queue.Num() > 0 && Now - ClearedAt >= GapSeconds && bEnabled)
	{
		Current = Queue[0];
		Queue.RemoveAt(0);
		ShownAt = Now;
	}
}

FString FBabelCoach::GetCurrentText() const
{
	return Current == EBabelTip::Count || !bEnabled ? FString() : Text(Current);
}

float FBabelCoach::GetAlpha(float Now) const
{
	if (Current == EBabelTip::Count)
	{
		return 0.f;
	}
	const float T = Now - ShownAt;
	return FMath::Clamp(FMath::Min(T / 0.2f, (ShowSeconds - T) / 0.5f), 0.f, 1.f);
}

FString FBabelCoach::Text(EBabelTip Tip)
{
	switch (Tip)
	{
	case EBabelTip::FirstTelegraph: return TEXT("Red ground is about to be hit. Dodge out (Space) as it fills: dodging right at the end slows time.");
	case EBabelTip::PerfectDodge: return TEXT("Perfect dodge. Dodge late, just as the fill completes, and you get slow-mo and a free counter.");
	case EBabelTip::OwnField: return TEXT("You're in your own field. Cast a burst, leap, volley or wave from here and it becomes a combo (shown over the skill).");
	case EBabelTip::EnemyField: return TEXT("Enemy ground: they fight harder from it. Stay off it, or burst inside it to put it out.");
	case EBabelTip::LowHealth: return TEXT("Low on health. H drinks a draught from your belt.");
	case EBabelTip::Broker: return TEXT("Each Broker keeper stocks different shelves. R restocks for gold; a Fate Token buys a reroll. Gold you keep earns interest.");
	case EBabelTip::AugmentTree: return TEXT("Some augments need another first. Cards say what they need and what they open: plan a path.");
	case EBabelTip::SkillCombo: return TEXT("This skill combos with one on your bar: one lays a field, the other cashes it.");
	case EBabelTip::FirstCombo: return TEXT("Combo! Fields from one skill change the next one cast through them. Mix layers and finishers.");
	case EBabelTip::BossPhase: return TEXT("Phase change. Rings ripple out: stand in a gap between them, then step clear of the dive.");
	case EBabelTip::BackpackFull: return TEXT("Your pack was full, so it was sold. More STR, more room.");
	default: return FString();
	}
}
