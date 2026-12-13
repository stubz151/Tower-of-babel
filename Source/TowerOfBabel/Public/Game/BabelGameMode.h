#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Data/BabelItemTypes.h"
#include "Game/BabelEncounter.h"
#include "Data/BabelEconomyTypes.h"
#include "BabelGameMode.generated.h"

class ABabelCharacter;
class ABabelArena;
class ABabelEnemyCharacter;
class UBabelBuildComponent;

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
};

/** One floor of the climb (design doc floor table). */
USTRUCT(BlueprintType)
struct FBabelFloorDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") FText Name;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") EBabelForce Force = EBabelForce::Neutral;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Floor") FText Rule;
};

UENUM(BlueprintType)
enum class EBabelRunPhase : uint8
{
	Encounter, // waves of the floor's denizens
	Duel,      // the floor's rival champion
	Reward,
	RunOver,
	Victory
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
	Shop      // the Broker: spend gold on talismans, draughts, tomes, lessons and blessings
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

	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	// ---- Combat reporting (HUD reads these) ----
	void ReportCombat(const FString& Line);
	void ReportHit(const FVector& WorldLocation, const FString& Headline, const FString& Breakdown, const FLinearColor& Color);
	void OnChampionDied(ABabelCharacter* Victim, ABabelCharacter* Killer);

	const TArray<FBabelCombatLogLine>& GetCombatLog() const { return CombatLog; }
	const TArray<FBabelHitPopup>& GetHitPopups() const { return HitPopups; }
	const FString& GetBanner() const { return Banner; }

	// ---- Run state ----
	UFUNCTION(BlueprintPure, Category = "Babel|Run")
	EBabelRunPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category = "Babel|Run")
	int32 GetFloorIndex() const { return FloorIndex; }

	int32 GetNumFloors() const { return Floors.Num(); }
	const FBabelFloorDef& GetFloor() const;
	FString GetFloorTitle() const;

	const FBabelRewardStep* GetCurrentReward() const { return RewardQueue.Num() ? &RewardQueue[0] : nullptr; }

	/** Number keys 1-4 land here during rewards and on the run-over screen. Index from 0. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Run")
	void ChooseOption(int32 Index);

	ABabelCharacter* GetCurrentRival() const { return CurrentRival.Get(); }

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
	EBabelRunPhase GetPhase() const { return Phase; }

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
	/** Gold the player earned this floor (kills, waves, rival, interest), for the shop header. */
	int32 GetFloorEarnings() const { return FloorEarnings; }
	int32 GetLastInterest() const { return LastInterest; }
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

	UPROPERTY(EditAnywhere, Category = "Babel")
	float PopupLifetime = 1.4f;

	/** The damage log keeps the last 10 rolls (design doc). */
	UPROPERTY(EditAnywhere, Category = "Babel")
	int32 MaxLogLines = 10;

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
	void RollShopOffers(UBabelBuildComponent* Build);
	/** Buy offer Index. False if it can't be afforded or is gone. */
	bool BuyShopOffer(int32 Index, UBabelBuildComponent* Build, ABabelCharacter* Player);
	void FinishRewards();
	void SetPaused(bool bPaused);
	ABabelCharacter* GetPlayerChampion() const;

	TArray<FBabelCombatLogLine> CombatLog;
	TArray<FBabelHitPopup> HitPopups;
	FString Banner;

	EBabelRunPhase Phase = EBabelRunPhase::Duel;
	int32 FloorIndex = 0;
	TArray<FName> RivalOrder;
	TArray<FBabelRewardStep> RewardQueue;
	/** The current reward screen is the skill shrine: the rival follows it, not the next floor. */
	bool bDuelAfterRewards = false;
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
	int32 FloorEarnings = 0;
	int32 LastInterest = 0;
	/** Ids of spawns that are still rising (counted by the director). */
	TArray<FName> PendingIds;
	float NextReinforceTime = 0.f;
	FTimerHandle DirectorTimer;
	TArray<TWeakObjectPtr<ABabelEnemyCharacter>> AliveEnemies;
	TArray<TWeakObjectPtr<AActor>> AttackTokens;
};
