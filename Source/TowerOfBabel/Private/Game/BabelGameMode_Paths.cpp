// The stairs between floors: what each one does when you take it.

#include "Game/BabelGameMode.h"

#include "Audio/BabelAudioSubsystem.h"
#include "Characters/BabelCharacter.h"
#include "Data/BabelCatalog.h"
#include "Progression/BabelBuildComponent.h"

bool ABabelGameMode::ApplyPath(FName PathId, UBabelBuildComponent* Build, ABabelCharacter* Player)
{
	const FBabelPathDef* Def = BabelPaths::Find(PathId);
	if (!Def || !Build)
	{
		return false;
	}

	NextPath = PathId;
	NextFloorMods = BabelPaths::ModsFor(Def->Path);
	const int32 NextFloor = FloorIndex + 1;
	ReportCombat(FString::Printf(TEXT("You take %s."), *Def->Name.ToString()));
	UBabelAudioSubsystem::Play(this, EBabelSoundCue::StairStep, FVector::ZeroVector);

	// Follow-up choices go right after this step, which ChooseOption removes from the front.
	auto QueueNext = [this, Build](EBabelRewardKind Kind)
	{
		FBabelRewardStep Step;
		Step.Kind = Kind;
		RollStepOptions(Step, Build);
		if (Step.Options.Num())
		{
			RewardQueue.Insert(Step, FMath::Min(1, RewardQueue.Num()));
		}
	};

	switch (Def->Path)
	{
	case EBabelPath::Gauntlet:
		Banner = TEXT("THE GAUNTLET: more blood, more gold");
		break;

	case EBabelPath::Quiet:
		Banner = TEXT("THE QUIET STAIR");
		break;

	case EBabelPath::TrainingYard:
	{
		const FBabelWeaponProfile* Weapon = Build->GetWeapon();
		if (Weapon)
		{
			const EBabelProficiency Before = Build->GetWeaponProficiency(Weapon->Family);
			Build->TrainWeapon(Weapon->Family);
			const EBabelProficiency After = Build->GetWeaponProficiency(Weapon->Family);
			if (After != Before)
			{
				ReportCombat(FString::Printf(TEXT("%s training: %s."), *BabelText::FamilyName(Weapon->Family), *BabelText::ProficiencyName(After)));
				Banner = FString::Printf(TEXT("%s: %s"), *BabelText::FamilyName(Weapon->Family).ToUpper(), *BabelText::ProficiencyName(After).ToUpper());
			}
			else
			{
				// Already a master: the yard pays you to teach instead.
				PayPlayer(BabelPaths::CountingHouseGold(NextFloor), TEXT("You teach the yard"), false);
			}
		}
		break;
	}

	case EBabelPath::DiceAltar:
	{
		const int32 Raw = RunRng.RandRange(1, 20);
		const int32 Roll = BabelPaths::AltarRoll(Raw, FBabelStats::Modifier(Build->GetFinalStats().Luck));
		const EBabelAltarOutcome Outcome = BabelPaths::AltarOutcome(Roll);
		UBabelAudioSubsystem::Play(this, EBabelSoundCue::DiceRoll, FVector::ZeroVector);
		const FString RollText = Roll != Raw ? FString::Printf(TEXT("%d (%d + luck)"), Roll, Raw) : FString::FromInt(Roll);
		switch (Outcome)
		{
		case EBabelAltarOutcome::Cursed:
			NextFloorMods.StartHealth = 0.7f;
			Banner = FString::Printf(TEXT("THE ALTAR ROLLS %s: CURSED"), *RollText);
			ReportCombat(TEXT("You will start the next floor hurt."));
			break;
		case EBabelAltarOutcome::Coin:
			Banner = FString::Printf(TEXT("THE ALTAR ROLLS %s: COIN"), *RollText);
			PayPlayer(BabelPaths::AltarGold(NextFloor), TEXT("The altar"), true);
			break;
		case EBabelAltarOutcome::Blessing:
		case EBabelAltarOutcome::Jackpot:
		{
			FBabelRewardStep Gift;
			Gift.Kind = EBabelRewardKind::Augment;
			RollStepOptions(Gift, Build);
			if (Gift.Options.Num() && Build->AddAugment(Gift.Options[0]))
			{
				if (const FBabelAugmentDef* Aug = BabelCatalog::FindAugment(Gift.Options[0]))
				{
					ReportCombat(FString::Printf(TEXT("The altar grants %s."), *Aug->Name.ToString()));
				}
			}
			if (Outcome == EBabelAltarOutcome::Jackpot)
			{
				PayPlayer(BabelPaths::AltarGold(NextFloor), TEXT("The altar overflows"), true);
			}
			Banner = FString::Printf(TEXT("THE ALTAR ROLLS %s: %s"), *RollText, Outcome == EBabelAltarOutcome::Jackpot ? TEXT("JACKPOT") : TEXT("BLESSED"));
			break;
		}
		}
		break;
	}

	case EBabelPath::Library:
		QueueNext(EBabelRewardKind::Skill);
		Banner = TEXT("THE SCRIBES' LIBRARY");
		break;

	case EBabelPath::Pact:
		QueueNext(EBabelRewardKind::Augment);
		Banner = TEXT("A PACT IS STRUCK. THE NEXT RIVAL KNOWS.");
		break;

	case EBabelPath::CountingHouse:
		PayPlayer(BabelPaths::CountingHouseGold(NextFloor), TEXT("The counting house"), false);
		Banner = TEXT("THE COUNTING HOUSE");
		break;
	}
	return true;
}
