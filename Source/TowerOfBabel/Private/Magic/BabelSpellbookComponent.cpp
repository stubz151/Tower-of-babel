#include "Magic/BabelSpellbookComponent.h"
#include "Engine/World.h"

#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelCharacter.h"
#include "Combat/BabelTelegraphActor.h"
#include "Components/CapsuleComponent.h"
#include "Core/BabelTags.h"
#include "Progression/BabelBuildComponent.h"

UBabelSpellbookComponent::UBabelSpellbookComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	Perks.Init(0, static_cast<int32>(EBabelSpellPerk::Count));
	CastRng.Initialize(0x5BE11);
}

ABabelCharacter* UBabelSpellbookComponent::GetBabelOwner() const
{
	return Cast<ABabelCharacter>(GetOwner());
}

// ---------------------------------------------------------------------------------------------------------------------
// School

void UBabelSpellbookComponent::ChooseSchool(EBabelSpellSchool InSchool, FRandomStream& Rng)
{
	School = InSchool;
	Voice.Clear();
	Pages.Reset();
	PageBonuses.Reset();
	PageReadyAt.Reset();
	WordReadyAt.Reset();
	CastRng.Initialize(Rng.RandHelper(INT32_MAX));
	if (!Crafts())
	{
		// A book school starts with three pages: random for the Wildmage, and for the Bloodcaller too (they
		// choose every word after this).
		for (int32 i = 0; i < BabelSpells::BookPages; ++i)
		{
			LearnPage(RandomWordNotInBook(Rng), Rng);
		}
	}
	if (ABabelCharacter* Owner = GetBabelOwner())
	{
		Owner->RefreshWalkSpeed();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Crafting

bool UBabelSpellbookComponent::VoiceSyllable(EBabelSpellElement Syllable)
{
	if (!HasMagic() || !Crafts())
	{
		return false;
	}
	Voice.Voice(Syllable);
	if (ABabelCharacter* Owner = GetBabelOwner())
	{
		Owner->RefreshWalkSpeed();
		// Each syllable is a little sound in the mouth: higher for Gale, lower for Ash.
		const float Pitch = Syllable == EBabelSpellElement::Ash ? 0.8f : (Syllable == EBabelSpellElement::Gale ? 1.25f : 1.05f);
		UBabelAudioSubsystem::Play(Owner, EBabelSoundCue::MenuMove, Owner->GetActorLocation(), 0.5f, Pitch);
	}
	return true;
}

int32 UBabelSpellbookComponent::GetRank(EBabelSpellElement Syllable) const
{
	const int32 I = static_cast<int32>(Syllable);
	return I >= 1 && I <= 3 ? Ranks[I] : 0;
}

// ---------------------------------------------------------------------------------------------------------------------
// Book

int32 UBabelSpellbookComponent::GetMaxPages() const
{
	return Crafts() ? 0 : BabelSpells::BookPages + (HasPerk(EBabelSpellPerk::WildFourth) ? 1 : 0);
}

FName UBabelSpellbookComponent::RandomWordNotInBook(FRandomStream& Rng) const
{
	TArray<FName> Pool;
	for (const FBabelSpellWord& W : BabelSpells::Words())
	{
		if (!Pages.Contains(W.Id))
		{
			Pool.Add(W.Id);
		}
	}
	return Pool.Num() ? Pool[Rng.RandRange(0, Pool.Num() - 1)] : NAME_None;
}

void UBabelSpellbookComponent::LearnPage(FName Word, FRandomStream& Rng)
{
	if (Word.IsNone() || Pages.Contains(Word))
	{
		return;
	}
	if (Pages.Num() < GetMaxPages())
	{
		Pages.Add(Word);
		PageBonuses.Add(0.f);
		PageReadyAt.Add(0.f);
		return;
	}
	if (Pages.Num() > 0)
	{
		// The book is full: the new word replaces the page that's been there longest (the first), and the rest
		// move up, so a new word always lands on the last key.
		Pages.RemoveAt(0);
		PageBonuses.RemoveAt(0);
		PageReadyAt.RemoveAt(0);
		Pages.Add(Word);
		PageBonuses.Add(0.f);
		PageReadyAt.Add(0.f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Casting

FName UBabelSpellbookComponent::WordAt(int32 Page) const
{
	if (!HasMagic())
	{
		return NAME_None;
	}
	if (Crafts())
	{
		return Page < 0 ? Voice.Word() : NAME_None;
	}
	return Pages.IsValidIndex(Page) ? Pages[Page] : NAME_None;
}

float UBabelSpellbookComponent::GetWordCooldownRemaining(FName Word) const
{
	const float* At = WordReadyAt.Find(Word);
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	return At ? FMath::Max(0.f, *At - Now) : 0.f;
}

float UBabelSpellbookComponent::GetCooldownRemaining(int32 Page) const
{
	if (Crafts())
	{
		const FName Word = WordAt(Page);
		return Word.IsNone() ? 0.f : GetWordCooldownRemaining(Word);
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	return PageReadyAt.IsValidIndex(Page) ? FMath::Max(0.f, PageReadyAt[Page] - Now) : 0.f;
}

bool UBabelSpellbookComponent::IsReady(int32 Page) const
{
	return !WordAt(Page).IsNone() && GetCooldownRemaining(Page) <= 0.f;
}

FBabelSpellCaster UBabelSpellbookComponent::MakeCaster() const
{
	FBabelSpellCaster C;
	C.School = School;
	C.Perks = Perks;
	for (int32 i = 0; i < 4; ++i)
	{
		C.Ranks[i] = Ranks[i];
	}
	if (const ABabelCharacter* Owner = GetBabelOwner())
	{
		C.Stats = Owner->GetBuild() ? Owner->GetBuild()->GetFinalStats() : Owner->GetStats();
		C.MissingHealth = 1.f - Owner->GetHealth() / FMath::Max(1.f, Owner->GetMaxHealth());
	}
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	C.CadenceStacks = School == EBabelSpellSchool::Weaver ? Cadence.Current(Now) : 0;
	C.Inflected = Inflected;
	return C;
}

int32 UBabelSpellbookComponent::GetCadence() const
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	return School == EBabelSpellSchool::Weaver ? Cadence.Current(Now) : 0;
}

int32 UBabelSpellbookComponent::GetCadenceMax() const
{
	return HasPerk(EBabelSpellPerk::CadenceOfMany) ? 5 : BabelSpells::CadenceMax;
}

bool UBabelSpellbookComponent::PrepareCast(int32 Page, FBabelWeaponArt& OutMove, FName& OutWord)
{
	ABabelCharacter* Owner = GetBabelOwner();
	OutWord = WordAt(Page);
	if (!Owner || OutWord.IsNone() || !IsReady(Page))
	{
		return false;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	FBabelSpellCaster C = MakeCaster();

	// Weaver: this cast gets the Cadence built so far, then adds to it (or breaks it).
	if (School == EBabelSpellSchool::Weaver)
	{
		C.CadenceStacks = Cadence.Cast(OutWord, Now, GetCadenceMax());
	}
	if (School == EBabelSpellSchool::Wildmage)
	{
		C.PageBonus = GetPageBonus(Page);
	}
	const FBabelSpellTuning Tuning = BabelSpells::TuningFor(C);
	C.bSurge = CastRng.FRand() < Tuning.SurgeChance;
	bLastSurged = C.bSurge;

	if (!BabelSpells::BuildSpell(OutWord, C, OutMove))
	{
		return false;
	}

	// Weaving: spoken at the right moment, the word comes out better (before the cooldown is paid).
	LastWeave = BabelSpellFeel::Evaluate(WeaveClock, Now);
	if (LastWeave != EBabelWeave::None)
	{
		BabelSpellFeel::ApplyWeave(OutMove, LastWeave);
		WeaveClock.Spend(LastWeave);
		LastWeaveTime = Now;
		if (const FBabelWeaveDef* Weave = BabelSpellFeel::Find(LastWeave))
		{
			Owner->ShowPopup(Weave->Name.ToString().ToUpper(), Weave->Description.ToString(), Weave->Color);
			Owner->OnImpactKick(0.12f);
		}
	}

	LastCastWord = OutWord;
	LastCastPage = Page;
	// Pay: cooldown on the word (crafting) or the page (book).
	if (Crafts())
	{
		WordReadyAt.Add(OutWord, Now + OutMove.Cooldown);
	}
	else if (PageReadyAt.IsValidIndex(Page))
	{
		PageReadyAt[Page] = Now + OutMove.Cooldown;
	}

	// Bloodcaller: the price, and the ward when it's close to the bone.
	if (School == EBabelSpellSchool::Bloodcaller)
	{
		Owner->PayHealth(Owner->GetMaxHealth() * BabelSpells::BloodPricePct);
		if (HasPerk(EBabelSpellPerk::VeinWard) && Owner->GetHealth() / FMath::Max(1.f, Owner->GetMaxHealth()) < 0.35f)
		{
			FBabelMoveBuff Ward;
			Ward.Label = NSLOCTEXT("BabelSpells", "VeinWardBuff", "Vein Ward");
			Ward.Duration = 3.f;
			Ward.bHyperArmor = true;
			Ward.DefenseBonus = 25.f;
			Owner->AddBuff(Ward);
		}
	}

	// Perfect Pitch: Firstword resets the rest.
	if (OutWord == FName(TEXT("Firstword")) && HasPerk(EBabelSpellPerk::PerfectPitch))
	{
		for (TPair<FName, float>& Pair : WordReadyAt)
		{
			if (Pair.Key != OutWord)
			{
				Pair.Value = Now;
			}
		}
	}

	if (const FBabelSpellWord* W = BabelSpells::FindWord(OutWord))
	{
		if (W->Element != EBabelSpellElement::Unity)
		{
			LastElement = W->Element;
		}
		// Wordsworn: the word charges the next weapon hits.
		BabelImbues::OnWordCast(Loadout, ImbueState, W->Element);
	}
	SpokenWords.Add(OutWord);

	// Wildmage: the page may turn into another word after it's spoken.
	if (School == EBabelSpellSchool::Wildmage && Pages.IsValidIndex(Page) && CastRng.FRand() < BabelSpells::WildFluxChance)
	{
		const FName Next = RandomWordNotInBook(CastRng);
		if (!Next.IsNone())
		{
			Pages[Page] = Next;
			if (HasPerk(EBabelSpellPerk::Fluxcraft))
			{
				PageBonuses[Page] = FMath::Min(0.6f, PageBonuses[Page] + 0.15f);
			}
			if (HasPerk(EBabelSpellPerk::LuckyDraw))
			{
				PageReadyAt[Page] = Now;
			}
			if (const FBabelSpellWord* NW = BabelSpells::FindWord(Next))
			{
				Owner->ShowPopup(FString::Printf(TEXT("PAGE TURNS: %s"), *NW->Name.ToString().ToUpper()), FString(),
					BabelSpells::School(School).Color);
			}
		}
	}

	// Speaking empties the mouth: the syllables are spent into the word. (The Weaver re-voices; that's the dance.)
	if (Crafts())
	{
		Voice.Clear();
		Owner->RefreshWalkSpeed();
	}
	if (C.bSurge)
	{
		Owner->ShowPopup(TEXT("SURGE"), OutMove.Name.ToString(), FLinearColor(1.f, 0.55f, 0.85f));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Held syllables

float UBabelSpellbookComponent::HeldDamageScale() const
{
	if (!HasMagic() || !Crafts())
	{
		return 1.f;
	}
	return 1.f + BabelSpells::HeldAshDamage * Voice.CountOf(EBabelSpellElement::Ash) * (1.f + 0.25f * (Ranks[1] - 1));
}

float UBabelSpellbookComponent::HeldGuardScale() const
{
	if (!HasMagic() || !Crafts())
	{
		return 1.f;
	}
	return FMath::Max(0.6f, 1.f - BabelSpells::HeldHushGuard * Voice.CountOf(EBabelSpellElement::Hush) * (1.f + 0.25f * (Ranks[2] - 1)));
}

float UBabelSpellbookComponent::HeldSpeedScale() const
{
	if (!HasMagic() || !Crafts())
	{
		return 1.f;
	}
	return 1.f + BabelSpells::HeldGaleSpeed * Voice.CountOf(EBabelSpellElement::Gale) * (1.f + 0.25f * (Ranks[3] - 1));
}

// ---------------------------------------------------------------------------------------------------------------------
// Reactions

EBabelSpellElement UBabelSpellbookComponent::GetSpellbladeElement() const
{
	return HasPerk(EBabelSpellPerk::Spellblade) ? LastElement : EBabelSpellElement::None;
}

void UBabelSpellbookComponent::OnSpellHit(int32 Damage, bool bKilled, EBabelReaction Reaction)
{
	ABabelCharacter* Owner = GetBabelOwner();
	if (!Owner)
	{
		return;
	}
	if (Reaction != EBabelReaction::None)
	{
		LastReaction = Reaction;
		LastReactionTime = GetWorld()->GetTimeSeconds();
		++ReactionCount;
	}
	if (School == EBabelSpellSchool::Bloodcaller)
	{
		if (bKilled)
		{
			Owner->Heal(Owner->GetMaxHealth() * BabelSpells::BloodKillHealPct);
		}
		if (HasPerk(EBabelSpellPerk::RedTithe) && Owner->GetHealth() < Owner->GetMaxHealth() * 0.5f)
		{
			Owner->Heal(Damage * 0.2f);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Imbues

FBabelImbueProc UBabelSpellbookComponent::EvaluateImbues(const FBabelAttack& Attack, EBabelSpellElement VictimResidue, bool bVictimChilled)
{
	FBabelImbueHit Hit;
	Hit.Kind = BabelImbues::KindOf(Attack);
	Hit.VictimResidue = VictimResidue;
	Hit.bVictimChilled = bVictimChilled;
	Hit.Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (const ABabelCharacter* Owner = GetBabelOwner())
	{
		const FBabelStats Stats = Owner->GetBuild() ? Owner->GetBuild()->GetFinalStats() : Owner->GetStats();
		Hit.IntModifier = FBabelStats::Modifier(Stats.Intelligence);
	}
	FBabelImbueProc Proc = BabelImbues::Evaluate(Loadout, ImbueState, Hit);
	if (Proc.WordCooldownRefund > 0.f)
	{
		for (TPair<FName, float>& Pair : WordReadyAt)
		{
			Pair.Value -= Proc.WordCooldownRefund;
		}
		for (float& ReadyAt : PageReadyAt)
		{
			ReadyAt -= Proc.WordCooldownRefund;
		}
	}
	return Proc;
}

// ---------------------------------------------------------------------------------------------------------------------
// Glyphs

void UBabelSpellbookComponent::TrackGlyph(ABabelTelegraphActor* Glyph, const FBabelWeaponArt& Move, const FVector& At, float Yaw)
{
	if (!Glyph)
	{
		return;
	}
	FGlyph& G = Glyphs.AddDefaulted_GetRef();
	G.Actor = Glyph;
	G.Shape = Move.Shape;
	G.Hit = Move.Hit;
	G.At = At;
	G.Yaw = Yaw;
}

int32 UBabelSpellbookComponent::GetLiveGlyphs() const
{
	int32 N = 0;
	for (const FGlyph& G : Glyphs)
	{
		N += G.Actor.IsValid() && !G.Actor->HasDetonated() && !G.bDone ? 1 : 0;
	}
	return N;
}

void UBabelSpellbookComponent::WriteGlyph(const FBabelShapeParams& Shape, const FBabelAttack& Hit, const FVector& At, float Yaw, float Arm)
{
	ABabelCharacter* Owner = GetBabelOwner();
	if (!Owner)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.Owner = Owner;
	if (ABabelTelegraphActor* T = GetWorld()->SpawnActor<ABabelTelegraphActor>(ABabelTelegraphActor::StaticClass(), At, FRotator(0.f, Yaw, 0.f), Params))
	{
		T->Setup(Shape, Arm, Hit, Owner, Owner->GetTeam(), EBabelTelegraphStyle::Ally, /*bAutoDetonate*/ true);
		FGlyph& G = Glyphs.AddDefaulted_GetRef();
		G.Actor = T;
		G.Shape = Shape;
		G.Hit = Hit;
		G.At = At;
		G.Yaw = Yaw;
	}
}

void UBabelSpellbookComponent::TickGlyphs()
{
	ABabelCharacter* Owner = GetBabelOwner();
	if (!Owner)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	const bool bDashing = Owner->HasStateTag(BabelTags::State_Dodging);
	const float HalfHeight = Owner->GetCapsuleComponent() ? Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
	const FVector Feet = Owner->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);

	// Trail Sigils: a dodge writes a small Gale glyph where it started.
	if (School == EBabelSpellSchool::Glyphwright && HasPerk(EBabelSpellPerk::TrailSigils) && Owner->GetLastDodgeStartTime() > SeenDodgeTime)
	{
		SeenDodgeTime = Owner->GetLastDodgeStartTime();
		if (Now - LastSigilTime >= 3.f)
		{
			LastSigilTime = Now;
			FBabelShapeParams Small;
			Small.Shape = EBabelTelegraphShape::Circle;
			Small.Radius = 160.f;
			FBabelAttack Hit;
			Hit.DisplayName = NSLOCTEXT("BabelSpells", "TrailSigil", "Trail Sigil");
			Hit.BaseDamage = 4;
			Hit.DiceCount = 1;
			Hit.DiceSides = 4;
			Hit.DamageType = EBabelDamageType::Physical;
			Hit.ScalingStat = EBabelStat::Intelligence;
			Hit.PoiseDamage = 15.f;
			Hit.Knockback = 200.f;
			Hit.bIsSkill = true;
			Hit.bUnparryable = true;
			Hit.SpellElement = static_cast<uint8>(EBabelSpellElement::Gale);
			WriteGlyph(Small, Hit, Feet, Owner->GetActorRotation().Yaw, BabelSpells::GlyphArmSeconds);
		}
	}

	TArray<FVector> ChainFrom;
	// A dash through a glyph sets it off now, harder. Collected first and written after the loop: writing a
	// glyph grows the array, and nothing may hold a reference into it across that.
	struct FStruck { FBabelShapeParams Shape; FBabelAttack Hit; FVector At; float Yaw; };
	TArray<FStruck> Struck;
	for (FGlyph& G : Glyphs)
	{
		ABabelTelegraphActor* T = G.Actor.Get();
		if (!T || G.bDone)
		{
			G.bDone = true;
			continue;
		}
		if (T->HasDetonated())
		{
			G.bDone = true;
			ChainFrom.Add(G.At);
			continue;
		}
		const FVector Forward = FRotator(0.f, G.Yaw, 0.f).Vector();
		if (bDashing && BabelShapes::IsInside(G.Shape, G.At, Forward, Feet, 30.f))
		{
			G.bDone = true;
			T->Cancel();
			FBabelAttack Hit = G.Hit;
			Hit.BaseDamage = FMath::RoundToInt(Hit.BaseDamage * BabelSpells::GlyphDashBonus);
			Hit.PoiseDamage *= BabelSpells::GlyphDashBonus;
			Hit.DisplayName = FText::Format(NSLOCTEXT("BabelSpells", "DashStruckFmt", "{0} (dash-struck)"), G.Hit.DisplayName);
			Struck.Add({ G.Shape, Hit, G.At, G.Yaw });
			ChainFrom.Add(G.At);
		}
	}
	for (const FStruck& S : Struck)
	{
		const int32 Before = Glyphs.Num();
		WriteGlyph(S.Shape, S.Hit, S.At, S.Yaw, 0.05f);
		if (Glyphs.Num() > Before)
		{
			Glyphs.Last().bDone = true; // spent the moment it lands
		}
		UBabelAudioSubsystem::Play(Owner, EBabelSoundCue::EmberIgnite, S.At, 0.9f);
		if (HasPerk(EBabelSpellPerk::Dashwritten))
		{
			for (TPair<FName, float>& Pair : WordReadyAt)
			{
				Pair.Value -= 1.5f;
			}
		}
	}

	// Chain Script: a glyph going off sets off its neighbours.
	if (HasPerk(EBabelSpellPerk::ChainScript))
	{
		for (const FVector& From : ChainFrom)
		{
			for (FGlyph& G : Glyphs)
			{
				ABabelTelegraphActor* T = G.Actor.Get();
				if (T && !G.bDone && !T->HasDetonated() && FVector::DistSquared2D(G.At, From) <= FMath::Square(500.f))
				{
					G.bDone = true;
					T->Detonate();
				}
			}
		}
	}
	Glyphs.RemoveAll([](const FGlyph& G) { return G.bDone && (!G.Actor.IsValid() || G.Actor->HasDetonated()); });
}

void UBabelSpellbookComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (Glyphs.Num() > 0 || HasPerk(EBabelSpellPerk::TrailSigils))
	{
		TickGlyphs();
	}
	if (HasMagic())
	{
		TickReadyPings();
	}
}

void UBabelSpellbookComponent::NoteWeave(EBabelWeave Weave)
{
	if (HasMagic() && GetWorld())
	{
		WeaveClock.Note(Weave, GetWorld()->GetTimeSeconds());
	}
}

EBabelWeave UBabelSpellbookComponent::GetOpenWeave() const
{
	return GetWorld() ? BabelSpellFeel::Evaluate(WeaveClock, GetWorld()->GetTimeSeconds()) : EBabelWeave::None;
}

float UBabelSpellbookComponent::GetOpenWeaveTimeLeft() const
{
	const EBabelWeave Open = GetOpenWeave();
	return Open == EBabelWeave::None ? 0.f : BabelSpellFeel::TimeLeft(WeaveClock, Open, GetWorld()->GetTimeSeconds());
}

void UBabelSpellbookComponent::RefundLastCast(float Fraction)
{
	if (!GetWorld() || Fraction <= 0.f)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	auto Refund = [Now, Fraction](float& ReadyAt)
	{
		const float Left = ReadyAt - Now;
		if (Left > 0.f)
		{
			ReadyAt -= Left * FMath::Clamp(Fraction, 0.f, 1.f);
		}
	};
	if (Crafts())
	{
		if (float* ReadyAt = WordReadyAt.Find(LastCastWord))
		{
			Refund(*ReadyAt);
		}
	}
	else if (PageReadyAt.IsValidIndex(LastCastPage))
	{
		Refund(PageReadyAt[LastCastPage]);
	}
}

bool UBabelSpellbookComponent::IsReadyFlashing(int32 Page) const
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (Page < 0)
	{
		return Now < VoicedFlashUntil;
	}
	return PageFlashUntil.IsValidIndex(Page) && Now < PageFlashUntil[Page];
}

void UBabelSpellbookComponent::TickReadyPings()
{
	ABabelCharacter* Owner = GetBabelOwner();
	if (!Owner || !Owner->IsPlayerControlled())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	constexpr float Flash = 0.45f;
	bool bPing = false;
	if (Crafts())
	{
		// Only the word in the mouth pings: changing the word isn't a cooldown ending.
		const FName Voiced = GetVoicedWord();
		const bool bReady = !Voiced.IsNone() && IsReady(-1);
		if (Voiced != LastVoicedWord)
		{
			LastVoicedWord = Voiced;
			bVoicedWasReady = bReady;
		}
		else if (BabelSpellFeel::RisingEdge(bVoicedWasReady, bReady))
		{
			VoicedFlashUntil = Now + Flash;
			bPing = true;
		}
	}
	else
	{
		PageWasReady.SetNum(Pages.Num());
		PageFlashUntil.SetNum(Pages.Num());
		for (int32 i = 0; i < Pages.Num(); ++i)
		{
			bool bWas = PageWasReady[i];
			if (BabelSpellFeel::RisingEdge(bWas, IsReady(i)))
			{
				PageFlashUntil[i] = Now + Flash;
				bPing = true;
			}
			PageWasReady[i] = bWas;
		}
	}
	if (bPing)
	{
		UBabelAudioSubsystem::Play(Owner, EBabelSoundCue::BuffCast, Owner->GetActorLocation(), 0.35f, 1.5f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Rewards

void UBabelSpellbookComponent::SetPerk(EBabelSpellPerk Perk, int32 Stacks)
{
	const int32 I = static_cast<int32>(Perk);
	if (Perks.IsValidIndex(I))
	{
		Perks[I] = Stacks;
	}
}

TArray<FName> UBabelSpellbookComponent::SchoolOptions()
{
	TArray<FName> Out;
	for (const FBabelSchoolDef& S : BabelSpells::Schools())
	{
		if (S.School != EBabelSpellSchool::None)
		{
			Out.Add(BabelSpells::SchoolOption(S.School));
		}
	}
	return Out;
}

TArray<FName> UBabelSpellbookComponent::RollRewardOptions(int32 Count, FRandomStream& Rng) const
{
	TArray<FName> Out;
	if (!HasMagic())
	{
		return SchoolOptions();
	}
	// Book schools are offered a word first: random for the Wildmage (that's the school), a choice of words the
	// book doesn't have for the Bloodcaller.
	if (School == EBabelSpellSchool::Wildmage)
	{
		Out.Add(BabelSpells::WordOption(RandomWordNotInBook(Rng)));
	}
	else if (School == EBabelSpellSchool::Bloodcaller)
	{
		TArray<FName> Unknown;
		for (const FBabelSpellWord& W : BabelSpells::Words())
		{
			if (!Pages.Contains(W.Id)) { Unknown.Add(W.Id); }
		}
		for (int32 i = 0; i < 1 && Unknown.Num() > 0; ++i)
		{
			const int32 Pick = Rng.RandRange(0, Unknown.Num() - 1);
			Out.Add(BabelSpells::WordOption(Unknown[Pick]));
			Unknown.RemoveAt(Pick);
		}
	}
	// One imbue for the weapon (new, or a rank on one you carry).
	{
		TArray<FName> Imbues;
		for (const FBabelImbueDef& D : BabelImbues::Imbues())
		{
			const int32 Have = Loadout.RankOf(D.Imbue);
			if (Have < BabelImbues::MaxRank)
			{
				Imbues.Add(D.Id);
			}
		}
		if (Imbues.Num() > 0)
		{
			Out.Add(BabelSpells::ImbueOption(Imbues[Rng.RandRange(0, Imbues.Num() - 1)]));
		}
	}
	// One Inflection, for a word you know (book) or have spoken (crafting), half the time.
	{
		TArray<FName> Words;
		for (const FBabelSpellWord& W : BabelSpells::Words())
		{
			const bool bKnown = Crafts() ? SpokenWords.Contains(W.Id) : Pages.Contains(W.Id);
			if (bKnown && !Inflected.Contains(W.Id))
			{
				Words.Add(W.Id);
			}
		}
		if (Words.Num() > 0 && Out.Num() < Count && Rng.FRand() < 0.5f)
		{
			Out.Add(BabelSpells::InflectOption(Words[Rng.RandRange(0, Words.Num() - 1)]));
		}
	}
	TArray<EBabelSpellPerk> Pool = BabelSpells::AvailablePerks(MakeCaster());
	while (Out.Num() < Count && Pool.Num() > 0)
	{
		// School perks come up twice as often as the shared tongues.
		TArray<float> Weights;
		float Total = 0.f;
		for (EBabelSpellPerk P : Pool)
		{
			const FBabelPerkDef* D = BabelSpells::FindPerk(P);
			const float W = D && D->School != EBabelSpellSchool::None ? 2.f : 1.f;
			Weights.Add(W);
			Total += W;
		}
		float Roll = Rng.FRand() * Total;
		int32 Pick = 0;
		for (; Pick < Pool.Num() - 1; ++Pick)
		{
			Roll -= Weights[Pick];
			if (Roll <= 0.f) { break; }
		}
		Out.Add(BabelSpells::PerkOption(Pool[Pick]));
		Pool.RemoveAt(Pick);
	}
	Out.Remove(NAME_None);
	return Out;
}

bool UBabelSpellbookComponent::ApplyOption(FName Option, FRandomStream& Rng)
{
	const FName InflectWord = BabelSpells::ParseInflectOption(Option);
	if (!InflectWord.IsNone())
	{
		if (Inflected.Contains(InflectWord))
		{
			return false;
		}
		Inflected.Add(InflectWord);
		return true;
	}
	if (const FBabelImbueDef* Imbue = BabelImbues::FindById(BabelSpells::ParseImbueOption(Option)))
	{
		return BabelImbues::Equip(Loadout, Imbue->Imbue);
	}

	EBabelSpellSchool NewSchool;
	EBabelSpellPerk Perk;
	FName Word;
	if (!BabelSpells::ParseOption(Option, NewSchool, Perk, Word))
	{
		return false;
	}
	if (NewSchool != EBabelSpellSchool::None)
	{
		if (HasMagic())
		{
			return false;
		}
		ChooseSchool(NewSchool, Rng);
		return true;
	}
	if (!Word.IsNone())
	{
		if (Crafts() || Pages.Contains(Word))
		{
			return false;
		}
		LearnPage(Word, Rng);
		return true;
	}
	if (Perk != EBabelSpellPerk::None)
	{
		const FBabelPerkDef* D = BabelSpells::FindPerk(Perk);
		if (!D || GetPerkStacks(Perk) >= D->MaxStacks)
		{
			return false;
		}
		SetPerk(Perk, GetPerkStacks(Perk) + 1);
		switch (Perk)
		{
		case EBabelSpellPerk::RankAsh:  Ranks[1] = FMath::Min(BabelSpells::MaxRank, Ranks[1] + 1); break;
		case EBabelSpellPerk::RankHush: Ranks[2] = FMath::Min(BabelSpells::MaxRank, Ranks[2] + 1); break;
		case EBabelSpellPerk::RankGale: Ranks[3] = FMath::Min(BabelSpells::MaxRank, Ranks[3] + 1); break;
		case EBabelSpellPerk::WildFourth:
			LearnPage(RandomWordNotInBook(Rng), Rng);
			break;
		default:
			break;
		}
		if (ABabelCharacter* Owner = GetBabelOwner())
		{
			Owner->RefreshWalkSpeed();
		}
		return true;
	}
	return false;
}
