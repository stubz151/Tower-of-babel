#include "Game/BabelBarks.h"

namespace
{
	using FBarkTable = TMap<FName, TArray<TArray<FString>>>;

	FBarkTable BuildBarks()
	{
		FBarkTable T;
		auto Add = [&T](const TCHAR* Champion, EBabelBark Bark, std::initializer_list<const TCHAR*> Lines)
		{
			TArray<TArray<FString>>& ByBark = T.FindOrAdd(FName(Champion));
			ByBark.SetNum(static_cast<int32>(EBabelBark::Count));
			for (const TCHAR* Line : Lines)
			{
				ByBark[static_cast<int32>(Bark)].Add(FString(Line));
			}
		};
		// Each champion in their own voice. Brawn: plain-spoken farmer. Bard: theatre and cards. Silhouette:
		// terse, whispered. Aurene: forest calm. Prong: contracts and debts. Fizz: excitable alchemist.
		// Lizard: old, hungry, short words.
		Add(TEXT("Brawn"), EBabelBark::FloorStart, { TEXT("Another floor. Same as ploughing, just more shouting."), TEXT("Right. Boots on, head down."), TEXT("Smells like a barn fire up here."), TEXT("Higher we go. Grandad never left the valley.") });
		Add(TEXT("Brawn"), EBabelBark::Kill, { TEXT("Down you go."), TEXT("That's one."), TEXT("Stay down."), TEXT("Back to the soil.") });
		Add(TEXT("Brawn"), EBabelBark::EliteKill, { TEXT("Big ones fall harder."), TEXT("Now that was a day's work."), TEXT("Felled like an old oak.") });
		Add(TEXT("Brawn"), EBabelBark::LowHealth, { TEXT("Not yet. Not yet."), TEXT("Seen worse at harvest."), TEXT("Breathe, Sterkfoot. Breathe.") });
		Add(TEXT("Brawn"), EBabelBark::PerfectDodge, { TEXT("Ha! Too slow."), TEXT("Missed me."), TEXT("Nearly had me there.") });
		Add(TEXT("Brawn"), EBabelBark::BigCrit, { TEXT("Felt that one in my shoulders!"), TEXT("Clean through!"), TEXT("That's how we split stumps.") });
		Add(TEXT("Brawn"), EBabelBark::RivalMeet, { TEXT("You. Fine. Let's settle it."), TEXT("I don't want your tower. I want my valley to be heard."), TEXT("Show me what your people grow.") });
		Add(TEXT("Brawn"), EBabelBark::RivalBeaten, { TEXT("Good fight. Get up when you can."), TEXT("Tell your people a farmer did that."), TEXT("No hard feelings. Mostly.") });
		Add(TEXT("Brawn"), EBabelBark::BossMeet, { TEXT("So you're the one who drew all this."), TEXT("Big. Bright. Still bleeds, I bet."), TEXT("I've come a long way to talk to you.") });
		Add(TEXT("Brawn"), EBabelBark::BossPhase, { TEXT("Changing your plans won't save you."), TEXT("Keep building. I'll keep knocking it down."), TEXT("Harder? Fine.") });
		Add(TEXT("Brawn"), EBabelBark::Victory, { TEXT("Hear us. The valley speaks."), TEXT("Done. Can I go home now?"), TEXT("Our words. Our tower.") });
		Add(TEXT("Brawn"), EBabelBark::Death, { TEXT("Tell them... I tried."), TEXT("Too high. Too far."), TEXT("Should've stayed in the fields.") });
		Add(TEXT("Bard"), EBabelBark::FloorStart, { TEXT("Curtain up, darlings."), TEXT("A new stage! Mind the trapdoors."), TEXT("Shuffle, deal, and let's see the hand."), TEXT("Act two. Or is it three? I lose count.") });
		Add(TEXT("Bard"), EBabelBark::Kill, { TEXT("Exit, stage left."), TEXT("Folded."), TEXT("That card's been played."), TEXT("Applause, please.") });
		Add(TEXT("Bard"), EBabelBark::EliteKill, { TEXT("The headliner falls!"), TEXT("A royal flush of a finish."), TEXT("Now that's a closing number.") });
		Add(TEXT("Bard"), EBabelBark::LowHealth, { TEXT("Not the dramatic death scene, please."), TEXT("I'm bluffing. Mostly."), TEXT("The house always wins. I am the house. Right?") });
		Add(TEXT("Bard"), EBabelBark::PerfectDodge, { TEXT("Sleight of hand."), TEXT("Now you see me."), TEXT("Choreographed.") });
		Add(TEXT("Bard"), EBabelBark::BigCrit, { TEXT("Ace high!"), TEXT("The jackpot!"), TEXT("Read 'em and weep.") });
		Add(TEXT("Bard"), EBabelBark::RivalMeet, { TEXT("Shall we duel in verse?"), TEXT("Every story needs a villain. Volunteering?"), TEXT("Cut the deck. Your fate's in it.") });
		Add(TEXT("Bard"), EBabelBark::RivalBeaten, { TEXT("Bow. Graciously. You lost."), TEXT("A tragic ending, I'm afraid."), TEXT("I'll write you a lovely ballad.") });
		Add(TEXT("Bard"), EBabelBark::BossMeet, { TEXT("The author himself! I'm a great fan."), TEXT("Finally, someone with a sense of scale."), TEXT("Let's improvise.") });
		Add(TEXT("Bard"), EBabelBark::BossPhase, { TEXT("A costume change? Bold."), TEXT("The plot thickens."), TEXT("Ooh, a twist.") });
		Add(TEXT("Bard"), EBabelBark::Victory, { TEXT("And scene."), TEXT("The court will sing of this."), TEXT("Take a bow, Tower.") });
		Add(TEXT("Bard"), EBabelBark::Death, { TEXT("Not... the finale I wrote."), TEXT("The cards... lied."), TEXT("Encore... someday.") });
		Add(TEXT("Silhouette"), EBabelBark::FloorStart, { TEXT("Quiet now."), TEXT("Shadows here too. Good."), TEXT("Count the exits."), TEXT("Move. Don't stop.") });
		Add(TEXT("Silhouette"), EBabelBark::Kill, { TEXT("Hush."), TEXT("Gone."), TEXT("Never saw me."), TEXT("Clean.") });
		Add(TEXT("Silhouette"), EBabelBark::EliteKill, { TEXT("Bigger target. Same blade."), TEXT("It bled like the rest."), TEXT("Contract fulfilled.") });
		Add(TEXT("Silhouette"), EBabelBark::LowHealth, { TEXT("They're catching up."), TEXT("Bleeding. Keep moving."), TEXT("Not here. Not like this.") });
		Add(TEXT("Silhouette"), EBabelBark::PerfectDodge, { TEXT("Missed."), TEXT("Through the gap."), TEXT("Too loud. I heard you.") });
		Add(TEXT("Silhouette"), EBabelBark::BigCrit, { TEXT("Between the ribs."), TEXT("Found the seam."), TEXT("There.") });
		Add(TEXT("Silhouette"), EBabelBark::RivalMeet, { TEXT("You can't hit what you can't find."), TEXT("I know your name. You don't know mine."), TEXT("Watch your back.") });
		Add(TEXT("Silhouette"), EBabelBark::RivalBeaten, { TEXT("You never saw it."), TEXT("Stay in the dark a while."), TEXT("Nothing personal.") });
		Add(TEXT("Silhouette"), EBabelBark::BossMeet, { TEXT("Everything casts a shadow. Even you."), TEXT("Big things have big blind spots."), TEXT("Let's see where you're soft.") });
		Add(TEXT("Silhouette"), EBabelBark::BossPhase, { TEXT("Changing shape. Watch the edges."), TEXT("New pattern. Learn it."), TEXT("Patience.") });
		Add(TEXT("Silhouette"), EBabelBark::Victory, { TEXT("The city of shadows will be heard."), TEXT("In the open, at last."), TEXT("Done. Now we disappear.") });
		Add(TEXT("Silhouette"), EBabelBark::Death, { TEXT("Caught... in the light."), TEXT("Should have... stayed hidden."), TEXT("Shadows... fade.") });
		Add(TEXT("Aurene"), EBabelBark::FloorStart, { TEXT("Even stone remembers being earth."), TEXT("I can hear roots under this floor."), TEXT("Breathe slowly. Listen."), TEXT("The forest is far. I carry it.") });
		Add(TEXT("Aurene"), EBabelBark::Kill, { TEXT("Return to the soil."), TEXT("Rest now."), TEXT("The cycle turns."), TEXT("Forgive me.") });
		Add(TEXT("Aurene"), EBabelBark::EliteKill, { TEXT("A great tree falls."), TEXT("Strong, but rootless."), TEXT("Rest, old one.") });
		Add(TEXT("Aurene"), EBabelBark::LowHealth, { TEXT("My bark is cracking."), TEXT("The sap runs thin."), TEXT("Not yet. The spring comes.") });
		Add(TEXT("Aurene"), EBabelBark::PerfectDodge, { TEXT("Like wind through leaves."), TEXT("Bend, don't break."), TEXT("Too heavy to catch the breeze.") });
		Add(TEXT("Aurene"), EBabelBark::BigCrit, { TEXT("The wild answers!"), TEXT("Thorn and fang!"), TEXT("The old forest strikes.") });
		Add(TEXT("Aurene"), EBabelBark::RivalMeet, { TEXT("You cut down to build up. I won't let you."), TEXT("Let the wild judge us."), TEXT("There's no shame in yielding.") });
		Add(TEXT("Aurene"), EBabelBark::RivalBeaten, { TEXT("Rise when you're ready. Not before."), TEXT("Grow wiser."), TEXT("The forest forgives.") });
		Add(TEXT("Aurene"), EBabelBark::BossMeet, { TEXT("You built this on felled trees."), TEXT("Every brick was once a living thing."), TEXT("I've come to plant something.") });
		Add(TEXT("Aurene"), EBabelBark::BossPhase, { TEXT("Seasons change. So do you."), TEXT("Your stone is cracking."), TEXT("Roots break stone, given time.") });
		Add(TEXT("Aurene"), EBabelBark::Victory, { TEXT("Let the forest speak from the summit."), TEXT("Green over grey."), TEXT("We were always here. Now they hear us.") });
		Add(TEXT("Aurene"), EBabelBark::Death, { TEXT("Back... to the roots."), TEXT("Winter... came early."), TEXT("The forest... will grow again.") });
		Add(TEXT("Prong"), EBabelBark::FloorStart, { TEXT("Another floor. Another bill to pay."), TEXT("The pact hungers. Good."), TEXT("Hot up here. Feels like home."), TEXT("Let's be quick. My patron is impatient.") });
		Add(TEXT("Prong"), EBabelBark::Kill, { TEXT("Payment received."), TEXT("Your soul's on account."), TEXT("Burned."), TEXT("Charge it to the pact.") });
		Add(TEXT("Prong"), EBabelBark::EliteKill, { TEXT("A rich harvest."), TEXT("My patron thanks you."), TEXT("Delicious.") });
		Add(TEXT("Prong"), EBabelBark::LowHealth, { TEXT("The pact doesn't cover this."), TEXT("Not this way. The contract has clauses."), TEXT("I owe too much to die now.") });
		Add(TEXT("Prong"), EBabelBark::PerfectDodge, { TEXT("Read the fine print."), TEXT("Missed. Pity."), TEXT("You telegraph like an amateur.") });
		Add(TEXT("Prong"), EBabelBark::BigCrit, { TEXT("Interest, compounded!"), TEXT("Paid in full!"), TEXT("That's the late fee.") });
		Add(TEXT("Prong"), EBabelBark::RivalMeet, { TEXT("Shall we negotiate? No? Fine."), TEXT("Everything has a price. Yours is low."), TEXT("Sign here.") });
		Add(TEXT("Prong"), EBabelBark::RivalBeaten, { TEXT("Contract void."), TEXT("I'll keep what you dropped."), TEXT("Read the terms next time.") });
		Add(TEXT("Prong"), EBabelBark::BossMeet, { TEXT("So you're the landlord."), TEXT("I have a counter-offer."), TEXT("Let's discuss ownership.") });
		Add(TEXT("Prong"), EBabelBark::BossPhase, { TEXT("Renegotiating? So am I."), TEXT("Raising the stakes."), TEXT("Your terms change. Mine don't.") });
		Add(TEXT("Prong"), EBabelBark::Victory, { TEXT("The desert owns the summit. Pay rent."), TEXT("Deal closed."), TEXT("The pact is fulfilled. For now.") });
		Add(TEXT("Prong"), EBabelBark::Death, { TEXT("The debt... comes due."), TEXT("Should've read... the clauses."), TEXT("Collected...") });
		Add(TEXT("Fizz"), EBabelBark::FloorStart, { TEXT("Ooh, new floor! New samples!"), TEXT("Notes, notes, take notes!"), TEXT("What do you think THAT does?"), TEXT("Hypothesis: we survive. Testing now.") });
		Add(TEXT("Fizz"), EBabelBark::Kill, { TEXT("Results confirmed!"), TEXT("Reaction complete!"), TEXT("Fizzled!"), TEXT("Boom. Science.") });
		Add(TEXT("Fizz"), EBabelBark::EliteKill, { TEXT("A big reaction! Write that down!"), TEXT("Fascinating! It popped!"), TEXT("Peer reviewed!") });
		Add(TEXT("Fizz"), EBabelBark::LowHealth, { TEXT("Not good not good not good."), TEXT("Need a potion. Need ANY potion."), TEXT("My calculations were off!") });
		Add(TEXT("Fizz"), EBabelBark::PerfectDodge, { TEXT("Calculated!"), TEXT("Predicted that."), TEXT("Whoops! No, I meant that.") });
		Add(TEXT("Fizz"), EBabelBark::BigCrit, { TEXT("Critical mass!"), TEXT("Exothermic!"), TEXT("That's a record!") });
		Add(TEXT("Fizz"), EBabelBark::RivalMeet, { TEXT("You'll make an excellent test subject!"), TEXT("Let's compare methods!"), TEXT("I've read about you. Footnotes, mostly.") });
		Add(TEXT("Fizz"), EBabelBark::RivalBeaten, { TEXT("Data collected. Thank you!"), TEXT("Don't worry, you'll be in my paper."), TEXT("Science wins again!") });
		Add(TEXT("Fizz"), EBabelBark::BossMeet, { TEXT("The Architect! I have SO many questions."), TEXT("What's your foundation made of?"), TEXT("Can I take a sample? No? Fine, I'll take it anyway.") });
		Add(TEXT("Fizz"), EBabelBark::BossPhase, { TEXT("A phase change! Like water to steam!"), TEXT("It's reacting!"), TEXT("Unstable! Wonderful!") });
		Add(TEXT("Fizz"), EBabelBark::Victory, { TEXT("The alchemists' city will be heard! Loudly!"), TEXT("Eureka!"), TEXT("I'm putting this on the cover.") });
		Add(TEXT("Fizz"), EBabelBark::Death, { TEXT("Experiment... failed."), TEXT("Note to self... don't..."), TEXT("Should've... wear goggles.") });
		Add(TEXT("Lizard"), EBabelBark::FloorStart, { TEXT("Up. Always up. Not like the dark."), TEXT("New smells."), TEXT("Lizard climbs."), TEXT("Warm here. Good.") });
		Add(TEXT("Lizard"), EBabelBark::Kill, { TEXT("Crunch."), TEXT("Food."), TEXT("Lizard wins."), TEXT("Small.") });
		Add(TEXT("Lizard"), EBabelBark::EliteKill, { TEXT("Big food!"), TEXT("Strong one. Lizard stronger."), TEXT("Lizard eats well today.") });
		Add(TEXT("Lizard"), EBabelBark::LowHealth, { TEXT("Hurt. Lizard angry now."), TEXT("Blood. Lizard's blood."), TEXT("Not die. Not yet.") });
		Add(TEXT("Lizard"), EBabelBark::PerfectDodge, { TEXT("Too slow."), TEXT("Lizard quick."), TEXT("Ha!") });
		Add(TEXT("Lizard"), EBabelBark::BigCrit, { TEXT("ROAR!"), TEXT("Big bite!"), TEXT("Lizard smash!") });
		Add(TEXT("Lizard"), EBabelBark::RivalMeet, { TEXT("You. Prey."), TEXT("Lizard was here first. Before tower."), TEXT("Run. Lizard likes chase.") });
		Add(TEXT("Lizard"), EBabelBark::RivalBeaten, { TEXT("Lizard wins. You sleep."), TEXT("Weak. Go home."), TEXT("Tower is Lizard's.") });
		Add(TEXT("Lizard"), EBabelBark::BossMeet, { TEXT("You built on Lizard's home."), TEXT("Lizard remembers before."), TEXT("Big. Lizard bigger inside.") });
		Add(TEXT("Lizard"), EBabelBark::BossPhase, { TEXT("Shiny changes. Still food."), TEXT("Lizard not scared."), TEXT("More angry. Good.") });
		Add(TEXT("Lizard"), EBabelBark::Victory, { TEXT("Lizard on top! Everyone hear!"), TEXT("From the deep, to the sky."), TEXT("ROAR!") });
		Add(TEXT("Lizard"), EBabelBark::Death, { TEXT("Lizard... cold."), TEXT("Back... to dark."), TEXT("Tired...") });
		return T;
	}

	const FBarkTable& Table()
	{
		static const FBarkTable T = BuildBarks();
		return T;
	}
}

bool FBabelBarkGate::IsImportant(EBabelBark Bark)
{
	switch (Bark)
	{
	case EBabelBark::RivalMeet:
	case EBabelBark::RivalBeaten:
	case EBabelBark::BossMeet:
	case EBabelBark::BossPhase:
	case EBabelBark::Victory:
	case EBabelBark::Death:
		return true;
	default:
		return false;
	}
}

float FBabelBarkGate::CooldownFor(EBabelBark Bark)
{
	switch (Bark)
	{
	case EBabelBark::Kill: return 20.f;
	case EBabelBark::EliteKill: return 12.f;
	case EBabelBark::LowHealth: return 25.f;
	case EBabelBark::PerfectDodge: return 18.f;
	case EBabelBark::BigCrit: return 15.f;
	case EBabelBark::FloorStart: return 10.f;
	default: return 0.f;
	}
}

float FBabelBarkGate::ChanceFor(EBabelBark Bark)
{
	switch (Bark)
	{
	case EBabelBark::Kill: return 0.25f;
	case EBabelBark::PerfectDodge: return 0.5f;
	case EBabelBark::BigCrit: return 0.6f;
	default: return 1.f;
	}
}

bool FBabelBarkGate::CanSpeak(EBabelBark Bark, float Now) const
{
	const int32 I = static_cast<int32>(Bark);
	if (I < 0 || I >= static_cast<int32>(EBabelBark::Count))
	{
		return false;
	}
	if (IsImportant(Bark))
	{
		return true;
	}
	if (Now - LastAny < GlobalGap)
	{
		return false;
	}
	return !bAnySpoken[I] || Now - LastByBark[I] >= CooldownFor(Bark);
}

void FBabelBarkGate::NoteSpoken(EBabelBark Bark, float Now)
{
	const int32 I = static_cast<int32>(Bark);
	if (I < 0 || I >= static_cast<int32>(EBabelBark::Count))
	{
		return;
	}
	LastAny = Now;
	LastByBark[I] = Now;
	bAnySpoken[I] = true;
}

const TArray<FString>& BabelBarks::Lines(FName Champion, EBabelBark Bark)
{
	static const TArray<FString> None;
	const TArray<TArray<FString>>* ByBark = Table().Find(Champion);
	const int32 I = static_cast<int32>(Bark);
	return ByBark && ByBark->IsValidIndex(I) ? (*ByBark)[I] : None;
}

FString BabelBarks::Pick(FName Champion, EBabelBark Bark, FRandomStream& Rng, int32& InOutLastIndex)
{
	const TArray<FString>& All = Lines(Champion, Bark);
	if (All.Num() == 0)
	{
		return FString();
	}
	int32 Index = Rng.RandRange(0, All.Num() - 1);
	if (All.Num() > 1 && Index == InOutLastIndex)
	{
		Index = (Index + 1 + Rng.RandRange(0, All.Num() - 2)) % All.Num();
	}
	InOutLastIndex = Index;
	return All[Index];
}
