#pragma once

#include "CoreMinimal.h"
#include "Game/BabelCoach.h"
#include "Game/BabelSlice.h"
#include "Game/BabelMoments.h"
#include "GameFramework/GameModeBase.h"
#include "Game/BabelPaths.h"
#include "Game/BabelBarks.h"
#include "Data/BabelItemTypes.h"
#include "Game/BabelEncounter.h"
#include "Data/BabelEconomyTypes.h"
#include "BabelGameMode.generated.h"

class ABabelCharacter;
class ABabelArena;
class ABabelEnemyCharacter;
class UBabelBuildComponent;
class UBabelSaveGame;

USTRUCT()
struct FBabelCombatLogLine
{
	GENERATED_BODY()

	FString Text;
	float Time = 0.f;
};

/** A floating damage number with its dice breakdown. */
USTRUCT()
struct FBabelHitPopup
{
	GENERATED_BODY()

	FVector WorldLocation = FVector::ZeroVector;
	FString Headline;
	FString Breakdown;
	FLinearColor Color = FLinearColor::White;
	float Time = 0.f;
	/** Damage dealt (sizes the number). 0 for words. */
	float Magnitude = 0.f;
	/** EBabelPopupStyle (UI/BabelPopupStyle): how it moves and what colour it reads. */
	uint8 Style = 0;
	/** Per-popup throw, so a flurry fans out. */
	int32 Seed = 0;
};

/** Each floor's rule: the thing that makes fighting there different. */
UENUM(BlueprintType)
enum class EBabelFloorRule : uint8
{
	None,
	Reform,      // Foundations: the dead reform once unless the killing blow was a crit
	EmberPools,  // Kilns: fire pools rise and spread when left alone
	Roots,       // Hanging Terraces: anyone standing still is rooted (chilled)
	RepeatTax,   // Hall of Scribes: casting the same move twice in a row costs more
	Scramble,    // Confusion: telegraph colours lie; trust the sound
	Beams,       // Stair of Stars: light beams sweep the floor
	ForcesWar,   // Unfinished Crown: angels, demons and spirits hit each other too
	Decrees      // Summit: the Architect speaks decrees that bind both duelists
};

/** The Architect's decrees on the Summit. */
UENUM(BlueprintType)
enum class EBabelDecree : uint8
{
	None,
	Silence,   // no arts, skills, ultimates or borrowed moves
	Fervor,    // both hit harder
	Stillness, // both lose their dashes
	Clarity    // both crit far more often
};

/** One floor of the climb (design doc floor table). */
USTRUCT(BlueprintType)
struct FBabelFloorDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") EBabelForce Force = EBabelForce::Neutral;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") FText Rule;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") EBabelFloorRule RuleId = EBabelFloorRule::None;
};

UENUM(BlueprintType)
enum class EBabelRunPhase : uint8
{
	Encounter, // waves of the floor's denizens
	Duel,      // the floor's rival champion
	Reward,
	RunOver,
	Victory,
	ChampionSelect // before the climb: pick who climbs
};

/** Things the run summary counts for the player. */
enum class EBabelRunEvent : uint8
{
	PerfectDodge,
	DashStrike,
	Borrowed,
	Ultimate
};

/** The climb in numbers, for the run summary. */
USTRUCT(BlueprintType)
struct FBabelRunStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Kills = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 EliteKills = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 RivalsBeaten = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 DamageDealt = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 DamageTaken = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 BiggestHit = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Crits = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Parries = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Ripostes = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 PerfectDodges = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 DashStrikes = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 MovesBorrowed = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 Ultimates = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") int32 GoldEarned = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float StartRealTime = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Run") float EndRealTime = 0.f;

	float GetMinutes() const { return FMath::Max(0.f, (EndRealTime > 0.f ? EndRealTime : StartRealTime) - StartRealTime) / 60.f; }
};

UENUM(BlueprintType)
enum class EBabelRewardKind : uint8
{
	StatPoint,
	Augment,
	Gear,
	Skill,    // learn a new skill or rank one up
	Rune,     // a skill reached rank 3: pick how it changes
	Ultimate, // level 4: choose your ultimate
	Shop,     // the Broker: spend gold on talismans, draughts, tomes, lessons and blessings
	Path,     // choose the stair to the next floor
	Mastery,  // a skill reached rank 5: choose what it becomes
	Trophy,     // a floor guardian fell: claim one of its trophies
	SpellSchool, // the first shrine: choose how you'll speak the old words
	Spell,       // every shrine after: a perk for your school, or a new word for your book
	Discipline,  // every shrine: a Form, a Technique or a Vow for your fighting
	Crossroad,   // levels 3, 5 and 7: one of two roads for your champion's trait
	Spellcraft   // every floor: a link for one of your skills, or a school's keystone
};

/** One choice screen after a duel: "Assign a stat point", "Choose an augment", "Take gear". */
USTRUCT(BlueprintType)
struct FBabelRewardStep
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Reward") EBabelRewardKind Kind = EBabelRewardKind::Augment;
	UPROPERTY(BlueprintReadOnly, Category = "Reward") TArray<FName> Options;

	/** Rune steps: the skill whose runes are on offer (the options are its rune ids). */
	UPROPERTY(BlueprintReadOnly, Category = "Reward") FName Subject;
};

/**
 * The duel ladder: the run's spine until event-card floors exist. Each floor of the Tower puts a rival
 * champion in front of you, one level higher and carrying more augments and gear. Win and you level up,
 * assign a stat point on odd levels, pick 1 of 3 augments you qualify for from the floor's force, and
 * maybe take a piece of gear. Lose and the run ends. Clear floor 7 and the summit to win.
 */
UCLASS()
class TOWEROFBABEL_API ABabelGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABabelGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** The cinematic beat in play (Game/BabelMoments): the player camera and the HUD read it. */
	const FBabelMomentState& GetMoment() const { return Moment; }
	float GetMomentElapsed() const;
	bool IsMomentActive() const;
	/** True during the opening beat of a floor intro or a rival entrance: the player's input waits. */
	bool IsMomentLockingInput() const;
	void PlayMoment(EBabelMoment Kind, const FString& Title = FString(), const FString& Subtitle = FString(), AActor* Focus = nullptr);
	virtual void RestartPlayer(AController* NewPlayer) override;

	// ---- Combat reporting (HUD reads these) ----
	void ReportCombat(const FString& Line);
	void ReportHit(const FVector& WorldLocation, const FString& Headline, const FString& Breakdown, const FLinearColor& Color,
		float Magnitude = 0.f, uint8 Style = 0);

	/** The current multikill callout ("TRIPLE"), when it began (game time) and its kill count. */
	const FString& GetCalloutText() const { return CalloutText; }
	float GetCalloutTime() const { return CalloutTime; }
	int32 GetCalloutCount() const { return CalloutCount; }
	void OnChampionDied(ABabelCharacter* Victim, ABabelCharacter* Killer);

	const TArray<FBabelCombatLogLine>& GetCombatLog() const { return CombatLog; }
	const TArray<FBabelHitPopup>& GetHitPopups() const { return HitPopups; }
	const FString& GetBanner() const { return Banner; }

	// ---- The demo coach (Game/BabelCoach): one tip, once, when a system first matters ----
	void OfferTip(EBabelTip Tip);
	FString GetCoachText() const { return Coach.GetCurrentText(); }
	float GetCoachAlpha() const;
	void SetCoachEnabled(bool bOn) { Coach.bEnabled = bOn; }
	bool IsCoachEnabled() const { return Coach.bEnabled; }

	// ---- Run state ----
	UFUNCTION(BlueprintPure, Category = "Babel|Run")
	EBabelRunPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "Babel|Run")
	int32 GetFloorIndex() const { return FloorIndex; }

	int32 GetNumFloors() const { return Floors.Num(); }
	const TArray<FBabelFloorDef>& GetFloors() const { return Floors; }
	bool IsSlice() const { return Slice.bEnabled; }
	const FBabelSliceConfig& GetSlice() const { return Slice; }
	/** Drop reward screens the slice has switched off. */
	void FilterRewardsForSlice();
	/** The last floor of the full climb (the Summit: no waves, the rival, then the Architect). Never in the slice. */
	bool IsSummitFloor() const { return !Slice.bEnabled && FloorIndex >= Floors.Num() - 1; }
	/** Impact art for BabelImpact::Play (may be null: the flash fallback still plays). */
	const class UBabelImpactSet* GetImpactSet() const { return ImpactSet.Get(); }
	const FBabelFloorDef& GetFloor() const;
	FString GetFloorTitle() const;

	const FBabelRewardStep* GetCurrentReward() const { return RewardQueue.Num() ? &RewardQueue[0] : nullptr; }

	/** The stair you took to this floor, and what it changed. */
	const FBabelFloorMods& GetFloorMods() const { return CurrentFloorMods; }
	FName GetCurrentPath() const { return CurrentPath; }

	/** Number keys 1-4 land here during rewards and on the run-over screen. Index from 0. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Run")
	void ChooseOption(int32 Index);

	ABabelCharacter* GetCurrentRival() const { return CurrentRival.Get(); }

	// ---- The Architect ----
	/** The boss on the field, if any (for the boss bar). */
	ABabelEnemyCharacter* GetBoss() const { return Boss.Get(); }
	bool IsBossFight() const { return bBossFight || bMiniBossFight; }
	bool IsGuardianFight() const { return bMiniBossFight; }
	/** A boss crossed into a new phase: banner, line, music duck. */
	void AnnounceBossPhase(ABabelEnemyCharacter* Who, const FString& Line);

	// ---- Voice ----
	/** The player's champion says something about this moment, if the gate allows. */
	void Bark(EBabelBark Moment);
	/** The line on screen now, or empty. */
	const FString& GetBarkText() const { return BarkText; }
	/** 0..1, fades out at the end. */
	float GetBarkAlpha() const;

	// ---- Floor rules ----
	EBabelFloorRule GetFloorRule() const;
	EBabelDecree GetActiveDecree() const;
	/** Silence decree: no special moves right now. */
	bool IsSilenced() const { return GetActiveDecree() == EBabelDecree::Silence; }
	/** Seconds left on the decree, for the HUD. */
	float GetDecreeTimeLeft() const;
	static FString DecreeName(EBabelDecree Decree);

	// ---- Champion select ----
	/** The champion card highlighted on the select screen. */
	int32 GetChampionSelectIndex() const { return ChampionSelectIndex; }
	/** Who climbs this run (from the level's options), or None before a pick. */
	FName GetSelectedChampion() const { return SelectedChampion; }

	/** What the Tower remembers between climbs (records, the conqueror). */
	const UBabelSaveGame* GetSave() const { return SaveData; }

	// ---- Pause menu ----
	bool IsPauseMenuOpen() const { return bPauseMenuOpen; }
	void TogglePauseMenu();
	/** 1 resume, 2 restart the climb, 3 choose another champion, 4 quit. */
	void ChoosePauseOption(int32 Index);

	// ---- Run summary ----
	const FBabelRunStats& GetRunStats() const { return RunStats; }
	/** A hit between anyone: counts toward the summary when the player is one side. */
	void RecordHit(const ABabelCharacter* Attacker, const ABabelCharacter* Victim, int32 Damage, EBabelHitOutcome Outcome, bool bCrit);
	void RecordPlayerEvent(const ABabelCharacter* Who, EBabelRunEvent Event);
	/** Real seconds since the climb started (for first-floor hints). */
	float GetRunSeconds() const;

	// ---- Encounters ----
	int32 GetWaveIndex() const { return WaveIndex; }
	int32 GetNumWaves() const { return NumWaves; }
	/** Everything left in the wave: on the field, rising, and still in reserve. */
	int32 GetEnemiesRemaining() const;
	/** Alive or rising right now. */
	int32 GetEnemiesOnField() const;
	/** Threat of everything on the field (summons count half, rounded up). For the director and the music. */
	int32 GetFieldThreat() const;
	/** 0..1 how hot the fight is: drives the adaptive music. */
	float GetCombatIntensity() const;

	/**
	 * Enemies take turns: only a few may wind up at once, so the player reads one telegraph at a time.
	 * Elites always get one. Returns true if the caller may start an attack.
	 */
	bool RequestAttackToken(AActor* Attacker, bool bPriority);
	void ReleaseAttackToken(AActor* Attacker);

	/**
	 * An enemy calls for help (summons, splitters). A violet circle warns for Delay + the spawn warning,
	 * then it rises. Summons have no affixes and don't split. Refused past MaxAliveEnemies.
	 */
	bool SummonEnemy(FName EnemyId, FVector Location, float Delay);

	// ---- Rerolls ----
	/** Rerolls left this run (R or gamepad X on an augment, skill or gear screen). */
	int32 GetRerollsLeft() const { return FMath::Max(0, RerollsLeft); }

	// ---- The Broker (shop) ----
	const TArray<FBabelShopOffer>& GetShopOffers() const { return ShopOffers; }
	int32 GetShopRerollPrice() const { return BabelEconomy::ShopRerollPrice(ShopRerolls); }
	/** Who keeps the table this visit: decides which shelves run deep. Restocking keeps the keeper. */
	EBabelBrokerTheme GetShopTheme() const { return ShopTheme; }
	int32 GetFateTokensBought() const { return FateTokensBought; }
	/** Gold the player earned this floor (kills, waves, rival, interest), for the shop header. */
	int32 GetFloorEarnings() const { return FloorEarnings; }
	int32 GetLastInterest() const { return LastInterest; }
	/**
	 * The Broker's screen has a cursor: shelves first, then your pack (backpack items, then talismans).
	 * 1 / 3 (D-pad left / right) move it, 2 (up) buys or equips, 4 (down) leaves, H (gamepad A) sells, R restocks.
	 */
	int32 GetShopCursor() const { return ShopCursor; }
	/** Shelves + pack entries the cursor can rest on. */
	int32 GetShopCursorStops() const;
	void MoveShopCursor(int32 Delta);
	/** Sell what the cursor is on in your pack. False if it isn't on your pack. */
	bool ShopSellCurrent();
	/** True while the Broker's screen is up. */
	bool IsShopOpen() const;
	/** Pay the player and show it. Applies their gold find. */
	void PayPlayer(int32 BaseAmount, const FString& Reason, bool bApplyGoldFind);
	bool CanRerollCurrent() const;
	/** Roll the current reward screen again. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Run")
	void RerollCurrent();
	/** 1, plus your LUCK modifier: lucky champions get more second looks. */
	static int32 StartingRerolls(int32 Luck);

	/** Global slow motion for a moment (perfect dodges). Extends rather than stacks. */
	void TriggerSlowMo(float Dilation, float RealSeconds);

protected:
	UPROPERTY(EditAnywhere, Category = "Babel")
	TSubclassOf<ABabelCharacter> RivalClass;

	UPROPERTY(EditAnywhere, Category = "Babel")
	float RivalSpawnDistance = 700.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	TSubclassOf<ABabelEnemyCharacter> EnemyClass;

	/** Waves before the rival on floors 1-4; one more from floor 5. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	int32 WavesPerFloor = 2;

	/** Threat budget of the first wave on floor 1. Grows by one per floor and per wave. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	int32 BaseWaveThreat = 3;

	/** Enemies winding up at the same time (one more from floor 5). */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	int32 MaxAttackTokens = 2;

	/** The violet spawn circle shows this long before an enemy rises. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	float SpawnWarningTime = 1.2f;

	/** Skills offered at the shrine when a floor's waves fall. */
	UPROPERTY(EditAnywhere, Category = "Babel|Skills")
	int32 SkillChoices = 3;

	/** Summons stop here so a caller can't flood the arena. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	int32 MaxAliveEnemies = 7;

	/** Scales the director's field threat cap. 1 = Hades-like pacing; raise for a Diablo-like horde. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters", meta = (ClampMin = "0.5"))
	float FieldThreatScale = 1.f;

	/** Breather between waves, seconds. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters")
	float WaveBreather = 3.f;

	/** Optional sound set (cues and music). Without one, the built-in synth plays placeholder sounds. */
	UPROPERTY(EditAnywhere, Category = "Babel|Audio")
	TObjectPtr<class UBabelSoundSet> SoundSet;

	/** Optional impact art (sparks, floor marks, extra sound layers per kind of blow). Without one, hits still
	 *  flash a short coloured light so they read in the greybox. */
	UPROPERTY(EditAnywhere, Category = "Babel|Feedback")
	TObjectPtr<class UBabelImpactSet> ImpactSet;

	/** Health back when the last wave falls, before the rival. */
	UPROPERTY(EditAnywhere, Category = "Babel|Encounters", meta = (ClampMin = "0", ClampMax = "1"))
	float WaveClearHealFraction = 0.25f;

	/** Spawn the greybox Kilns arena when the level has no ABabelArena. Turn off once real levels exist. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	bool bSpawnArenaIfMissing = true;

	UPROPERTY(EditAnywhere, Category = "Babel")
	TSubclassOf<ABabelArena> ArenaClass;

	UPROPERTY(EditAnywhere, Category = "Babel")
	TArray<FBabelFloorDef> Floors;

	/** The vertical slice (Game/BabelSlice): on by default; "?Full=1" plays the whole climb. */
	UPROPERTY(EditAnywhere, Category = "Babel|Slice")
	FBabelSliceConfig Slice;

	/** Cinematic beats on (floor intros, wave-clear slow motion, rival entrances, finishing blows). */
	UPROPERTY(EditAnywhere, Category = "Babel|Feedback")
	bool bMoments = true;

	FBabelMomentState Moment;
	/** The moment set global time dilation and must hand it back. */
	bool bMomentOwnsDilation = false;

	UPROPERTY(EditAnywhere, Category = "Babel")
	float PopupLifetime = 1.4f;

	/** The damage log keeps the last 10 rolls (design doc). */
	UPROPERTY(EditAnywhere, Category = "Babel")
	int32 MaxLogLines = 10;

	/** Show the champion select screen when the level opens without a Champion= option. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	bool bChampionSelect = true;

	/** Fixed seed for repeatable runs while testing. 0 = random. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	int32 RunSeed = 0;

private:
	void BuildDefaultFloors();
	void PickRivalOrder();
	void StartFloor();
	void SpawnWave();
	/** Every half second during a wave: send in a reinforcement when the field has room. */
	void TickDirector();
	/** Queue the reserve entry at Index (removes it). */
	void SendReinforcement(int32 Index);
	TArray<EBabelEnemyRole> GetFieldRoles() const;
	FVector PickSpawnPointForRole(EBabelEnemyRole Role);
	void SpawnEnemyAt(FName EnemyId, FVector Location, bool bSummoned = false);
	/** A violet warning circle, then the spawn. */
	void QueueSpawn(FName EnemyId, FVector Location, float Delay, bool bSummoned);
	/** Refill the options of a reward step (first roll and rerolls). */
	void RollStepOptions(FBabelRewardStep& Step, UBabelBuildComponent* Build);
	void OnEnemyDied(ABabelEnemyCharacter* Enemy);
	FVector PickSpawnPoint();
	void StartDuel();
	void SpawnRival();
	void EndDuelWon();
	void BeginRewards();
	/** Between the last wave and the rival: the Tower teaches you a move (or deepens one). */
	void BeginSkillShrine();
	/** If a skill is waiting for its rune, put the rune choice at the front of the queue. */
	void QueueRuneIfPending(UBabelBuildComponent* Build, int32 InsertAt);
	/** Same for a skill that reached rank 5 and hasn't chosen its Mastery. */
	void QueueMasteryIfPending(UBabelBuildComponent* Build, int32 InsertAt);
	void RollShopOffers(UBabelBuildComponent* Build);
	/** Buy offer Index. False if it can't be afforded or is gone. */
	bool BuyShopOffer(int32 Index, UBabelBuildComponent* Build, ABabelCharacter* Player);
	/** Shelf price with the player's relic discount. */
	int32 ShopPrice(int32 BasePrice, const UBabelBuildComponent* Build) const;
	/** Forged items the shelves and the current reward card still show (kept when the registry is pruned). */
	TArray<FName> OfferedForgedIds() const;
	void FinishRewards();
	void SetPaused(bool bPaused);
	/** Reload the level for a fresh climb, as Champion (None: back to champion select). Keeps slice or full mode,
	 *  unless bFullTower asks for the whole climb. */
	void OpenClimb(FName Champion, bool bFullTower = false);
	void BeginClimb();
	/** Four times a second while a floor's fight runs: the floor rule's hazards and bookkeeping. */
	void TickFloorRule();
	void StartFloorRule();
	void SpawnEmberPool(const FVector& At);
	void SpawnBeam();
	void SpeakDecree();
	FVector RandomArenaPoint(float MinFromPlayer, float MaxFromPlayer);
	ABabelCharacter* GetPlayerChampion() const;

	FBabelRunStats RunStats;
	UPROPERTY(Transient)
	TObjectPtr<UBabelSaveGame> SaveData;
	bool bRunRecorded = false;
	void RecordRunEnd(bool bWon, ABabelCharacter* Killer);
	FTimerHandle FloorRuleTimer;
	float NextHazardTime = 0.f;
	struct FEmberPool
	{
		TWeakObjectPtr<class ABabelTelegraphActor> Pool;
		float SpawnedAt = 0.f;
		bool bSpread = false;
	};
	TArray<FEmberPool> EmberPools;
	TMap<TWeakObjectPtr<ABabelCharacter>, float> StillTime;
	EBabelDecree ActiveDecree = EBabelDecree::None;
	float DecreeUntil = 0.f;
	FName SelectedChampion;
	int32 ChampionSelectIndex = 0;
	bool bPauseMenuOpen = false;
	bool bClimbStarted = false;

	TArray<FBabelCombatLogLine> CombatLog;
	TArray<FBabelHitPopup> HitPopups;
	int32 PopupSeed = 0;
	/** Game times of recent kills, for multikill callouts. */
	TArray<float> RecentKills;
	FString CalloutText;
	float CalloutTime = -100.f;
	int32 CalloutCount = 0;
	void NoteKillForCallout(const FVector& Where);
	FString Banner;

	EBabelRunPhase Phase = EBabelRunPhase::Duel;
	int32 FloorIndex = 0;
	TArray<FName> RivalOrder;
	TArray<FBabelRewardStep> RewardQueue;
	/** The current reward screen is the skill shrine: the rival follows it, not the next floor. */
	bool bDuelAfterRewards = false;

	// ---- The Architect: after the Summit's rival, the judge itself ----
	TWeakObjectPtr<ABabelEnemyCharacter> Boss;

	FBabelBarkGate BarkGate;
	FString BarkText;
	float BarkUntil = 0.f;
	int32 BarkLastIndex[static_cast<int32>(EBabelBark::Count)] = {};
	FTimerHandle BarkTimer;
	bool bBossFight = false;
	bool bBossBeaten = false;
	// Floor guardians (mini bosses): after the last wave on floors 2, 4 and 6.
	bool bMiniBossFight = false;
	bool bGuardianDone = false;
	FName MiniBossId;
	FName PendingTrophyFrom;
	void BeginMiniBoss(FName GuardianId);
	void SpawnMiniBoss();
	void BeginArchitect();
	void SpawnArchitect();
	void WinRun();

	// ---- Stairs between floors ----
	FBabelFloorMods CurrentFloorMods;
	FBabelFloorMods NextFloorMods;
	FName CurrentPath;
	FName NextPath;
	/** Take a stair. Follow-up choices (a skill, an augment) go in the queue right after the current step. */
	bool ApplyPath(FName PathId, UBabelBuildComponent* Build, ABabelCharacter* Player);
	/** -1 until the first reward screen, when the player's LUCK sets it. */
	int32 RerollsLeft = -1;
	TWeakObjectPtr<ABabelCharacter> CurrentRival;
	FRandomStream RunRng;
	FTimerHandle PhaseTimer;
	FTimerHandle SlowMoTimer;

	int32 WaveIndex = 0;
	int32 NumWaves = 0;
	int32 PendingSpawns = 0;
	/** Planned enemies not yet sent in this wave, in order. */
	TArray<FName> WaveReserve;
	TArray<FBabelShopOffer> ShopOffers;
	int32 ShopRerolls = 0;
	int32 ShopCursor = 0;
	EBabelBrokerTheme ShopTheme = EBabelBrokerTheme::ArmsDealer;
	int32 FateTokensBought = 0;
	int32 FloorEarnings = 0;
	int32 LastInterest = 0;
	/** Ids of spawns that are still rising (counted by the director). */
	TArray<FName> PendingIds;
	float NextReinforceTime = 0.f;
	FTimerHandle DirectorTimer;
	FTimerHandle CoachTimer;
	FBabelCoach Coach;
	/** Watches for the moments the coach speaks about (fields, enemy ground, low health, the Broker, ...). */
	void TickCoach();
	TArray<TWeakObjectPtr<ABabelEnemyCharacter>> AliveEnemies;
	TArray<TWeakObjectPtr<AActor>> AttackTokens;
};
