#pragma once

#include "CoreMinimal.h"
#include "Characters/BabelCharacter.h"
#include "Audio/BabelAudioTypes.h"
#include "Data/BabelEnemyTypes.h"
#include "Combat/BabelTelegraphActor.h"
#include "Game/BabelEncounter.h"
#include "Data/BabelEnemyTraits.h"
#include "BabelEnemyCharacter.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EBabelEnemyState : uint8
{
	Spawning,   // rising out of the floor, untouchable
	Reposition, // spacing: approach, kite or strafe, waiting for an attack token
	BlinkOut,   // vanished, about to reappear (Blink moves)
	Telegraph,  // winding up: the ground shape fills, the body crouches and flashes
	Active,     // charging or mid-leap
	Recover,    // the punish window
	PhaseShift, // bosses: untouchable while the next phase begins
	Dead
};

/**
 * A Tower denizen: same hit pipeline as champions (poise, stagger, parry, dice), but its attacks are
 * Hades-style telegraphs from the enemy catalog. Readable first (ground shape, crouch, white flash),
 * then fast and heavy, then a clear punish window. Enemies take turns through the game mode's attack
 * tokens, so a crowd never lands five things on the same frame.
 *
 * Until art exists, each enemy builds a greybox silhouette from basic shapes, tinted by its force.
 */
UCLASS()
class TOWEROFBABEL_API ABabelEnemyCharacter : public ABabelCharacter
{
	GENERATED_BODY()

public:
	ABabelEnemyCharacter();

	/** Call before BeginPlay (SpawnActorDeferred). */
	void SetEnemyId(FName InId) { EnemyId = InId; }
	/** Floor scaling: health multiplier and flat damage bonus. */
	void SetFloorScale(float InHealthScale, int32 InDamageBonus) { HealthScale = InHealthScale; DamageBonus = InDamageBonus; }

	/** Elite affixes, rolled by the game mode. Call before BeginPlay. */
	void SetAffixes(const TArray<EBabelEliteAffix>& InAffixes) { Affixes = InAffixes; }
	const TArray<EBabelEliteAffix>& GetAffixes() const { return Affixes; }
	bool HasAffix(EBabelEliteAffix Affix) const { return Affixes.Contains(Affix); }
	/** "Molten  Vampiric" for the enemy bar. Empty without affixes. */
	FString GetAffixText() const;

	/** Called in by another enemy (or split from one): no affixes, doesn't split again. */
	void SetSummoned(bool bOn) { bSummoned = bOn; }
	bool IsSummoned() const { return bSummoned; }
	/** This enemy's signature rule (see BabelEnemyTraits). */
	EBabelEnemyTrait GetTrait() const { return Trait; }
	/** Mid-string: the second part of an attack string is coming. */
	bool IsLinking() const { return PendingFollowUp != INDEX_NONE; }
	/** "FRONT PLATE: get behind it", or the trait's live state ("PHASED", "SHIELDED", "HARDENED"). Empty without one. */
	FString GetTraitLabel() const;

	FName GetEnemyId() const { return EnemyId; }
	EBabelEnemyRole GetRole() const { return Role; }
	const FBabelEnemyDef* GetDef() const;
	EBabelEnemyState GetEnemyState() const { return State; }
	bool IsElite() const;
	bool IsBoss() const;
	/** Bosses: 0 for the first phase, +1 for each threshold crossed. */
	int32 GetBossPhase() const { return BossPhase; }
	int32 GetBossPhaseCount() const;

	/** The attack being wound up or performed, or empty. */
	FText GetCurrentAttackName() const;
	/** If the current attack is the first part of a string, the second part's name. */
	FText GetFollowUpName() const;

	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsPunishable() const override;

protected:
	virtual bool UsesChampionBuild() const override { return false; }
	virtual void InitNonChampion() override;
	virtual void ApplyDefaultMeshIfMissing() override;
	virtual void OnStaggerBegin(float Duration) override;
	virtual void OnDeathBegin(ABabelCharacter* Killer) override;
	virtual void OnHitReaction(const FBabelHitReactInput& In, const FVector& BlowDirection) override;
	virtual EBabelBodyWeight GetBodyWeight() const override;
	virtual float ScaleIncomingDamage(ABabelCharacter* Attacker, const FBabelAttack& Attack, EBabelDamageType Type, bool bFrontal) override;
	virtual void OnLandedHit(ABabelCharacter* Victim, int32 Damage, EBabelHitOutcome Outcome) override;
	virtual void FlashHit(const FLinearColor& Color, float Duration) override;
	virtual FBabelRollContext MakeAttackRollContext(const FBabelAttack& Attack) override;
	virtual bool IsHeavyFooted() const override;
	virtual float GetFootstepScale() const override;

	// ---- Brain ----
	ABabelCharacter* FindTarget();
	void TickReposition(float DeltaSeconds, ABabelCharacter* Target);
	bool TryStartAttack(ABabelCharacter* Target);
	void StartAttack(int32 Index, ABabelCharacter* Target);
	void TickTelegraph(float DeltaSeconds, ABabelCharacter* Target);
	void Execute(ABabelCharacter* Target);
	void TickActive(float DeltaSeconds);
	/** Into the punish window, or (bAllowFollowUp, and the attack has a string) a short breath before its second part. */
	void EnterRecover(float Duration, bool bAllowFollowUp = false);
	void CancelAttack();
	void FireProjectiles(ABabelCharacter* Target);
	/** Death effects of affixes: fire pools, frost rings, explosions, splitting. */
	void TriggerDeathAffixes();
	/** Vortex: drag the target toward us while the circle fills. */
	void TickVortexPull(float DeltaSeconds, ABabelCharacter* Target, const FBabelEnemyAttackDef& A);
	void Reappear(ABabelCharacter* Target);
	/** Bosses: a threshold was crossed. Cancel, rise, shockwave, call help, then come back with new moves. */
	void BeginPhaseShift(int32 NewPhase);
	void TickPhaseShift(float DeltaSeconds);
	/** The body language of the current attack (wind-up, release, recovery), every frame. */
	void UpdateAttackPose();
	/** The signature trait's timers: phasing, shields, regrowth, auras, enrage, blinks, hops, hardening. */
	void TickTrait(float DeltaSeconds);
	/** Volatile, Dying Hex and Taskmaster fire when the body falls. */
	void TriggerDeathTrait();
	/** Living enemies (not us) within Radius, optionally only of one kind. */
	int32 CountEnemiesNear(float Radius, FName OnlyId = NAME_None) const;
	/** Hyper armor from a trait, for Seconds (stacks with an attack's own). */
	void GrantTraitArmor(float Seconds);
	/** Hit reaction: pose and slide, under the attack pose (an attack in progress wins). */
	void TickHitReaction(float DeltaSeconds);
	/** The chosen death, played out on the greybox body: travel, arc, spin, tint, shrink. */
	void TickDeath(float DeltaSeconds);
	/** Plays an enemy cue pitched by body size: big things sound bigger. */
	void PlayBodyCue(EBabelSoundCue Cue, float Intensity = 1.f);

	// ---- Helpers ----
	ABabelTelegraphActor* SpawnTelegraph(const FVector& Feet, const FRotator& Facing, const FBabelShapeParams& Shape, float Duration,
		bool bAutoDetonate, EBabelTelegraphStyle Style, float Linger, bool bOwned);
	/** Any telegraph with its own hit (death effects). Vampiric healing hooks in here too. */
	ABabelTelegraphActor* SpawnHazard(const FVector& Feet, float Yaw, const FBabelShapeParams& Shape, float Duration, const FBabelAttack& Hit,
		EBabelTelegraphStyle Style, bool bAutoDetonate, float Linger);
	void UpdateTrackedTelegraphs();
	FVector GetFeet() const;
	FVector FeetOf(const ABabelCharacter* Other) const;
	FVector ClampToArena(const FVector& Point) const;
	void FaceTowards(const FVector& Point, float DeltaSeconds, float DegreesPerSecond);
	void SetBodyColor(const FLinearColor& Color, float EyeGlow = 6.f);
	void BuildBody();
	UStaticMeshComponent* AddPart(UStaticMesh* ShapeMesh, const FVector& Location, const FVector& Scale, const FRotator& Rotation = FRotator::ZeroRotator, bool bEye = false);
	const FBabelEnemyAttackDef* GetCurrentAttack() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Enemy")
	FName EnemyId = TEXT("KilnThrall");

	/** Enemies never walk past this square around the arena centre. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Enemy")
	float ArenaLimit = 1300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Enemy")
	float SpawnRiseTime = 0.7f;

	/** Leap peak height, cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Enemy")
	float LeapHeight = 320.f;

	/** Charging into a wall stuns: bait chargers into pillars. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Enemy")
	float WallStunDuration = 1.6f;

	UPROPERTY(VisibleAnywhere, Category = "Babel|Enemy")
	TObjectPtr<USceneComponent> BodyRoot;

	/** The enemy's attacks: its catalog kit plus whatever its affixes add. */
	UPROPERTY(Transient)
	TArray<FBabelEnemyAttackDef> Kit;

	/** Vampiric: fraction of max health back each time an attack lands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Enemy")
	float VampiricHealFraction = 0.08f;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> BodyParts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyMaterials;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> EyeMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> SphereMesh;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> ConeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> ShapeMaterial;

private:
	EBabelEnemyState State = EBabelEnemyState::Spawning;
	float StateTime = 0.f;
	float TelegraphDuration = 1.f;
	float RecoverDuration = 1.f;
	float NextDecisionTime = 0.f;
	float NextStrafeFlip = 0.f;
	float StrafeSign = 1.f;

	// ---- Tactics ----
	EBabelEnemyRole Role = EBabelEnemyRole::Brute;
	/** Movement intent, smoothed: bodies lean into a change of direction instead of snapping. */
	FVector SmoothedMove = FVector::ZeroVector;
	int32 SlotIndex = 0;
	int32 SlotCount = 1;
	float AnchorYaw = 0.f;
	float NextSlotRefresh = 0.f;
	/** Asked for a turn to attack and was told to wait: hover at the edge of reach. */
	bool bWaitingForTurn = false;
	int32 LastAttackIndex = INDEX_NONE;
	void RefreshSlot(const ABabelCharacter* Target);
	float HealthScale = 1.f;
	int32 DamageBonus = 0;
	int32 CurrentAttackIndex = INDEX_NONE;
	// Strings (AI/BabelEnemyIntent)
	/** Parts of the current string so far (1 for a lone attack). */
	int32 StringDepth = 1;
	/** The current attack hit something. */
	bool bCurrentAttackLanded = false;
	/** Kit index of the part coming after this breath, or INDEX_NONE. */
	int32 PendingFollowUp = INDEX_NONE;
	/** Scale on the next attack's telegraph (follow-ups are quicker). */
	float NextTelegraphScale = 1.f;
	bool bHoldsToken = false;
	bool bFlashing = false;
	TArray<float> CooldownUntil;
	TArray<TWeakObjectPtr<ABabelTelegraphActor>> OwnedTelegraphs;
	TArray<float> AimOffsets; // projectile fan angles while aiming
	TSet<TWeakObjectPtr<AActor>> ChargeHits;
	FVector ActiveDirection = FVector::ForwardVector;
	FVector LeapStart = FVector::ZeroVector;
	FVector LeapEnd = FVector::ZeroVector;
	float ActiveDistanceLeft = 0.f;
	float LeapDuration = 0.5f;
	FLinearColor BaseColor = FLinearColor::Gray;
	FTimerHandle BodyFlashTimer;
	FRandomStream Rng;
	TArray<EBabelEliteAffix> Affixes;
	bool bSummoned = false;
	TArray<FVector> SummonSpots;
	int32 BossPhase = 0;
	// Attack pose
	bool bPoseActive = false;
	EBabelEnemyMove PoseMove = EBabelEnemyMove::Strike;
	bool bNowCuePlayed = false;
	bool bBreathPlayed = false;
	bool bPhaseShockwaveDone = false;
	// Phase shift choreography (Combat/BabelPhaseShift)
	bool bFinalPhaseShift = false;
	uint8 PhaseBeatPlayed = 0; // EBabelPhaseBeat as a byte: the last beat whose entry effects have fired
	FLinearColor PhaseGlowColor = FLinearColor::White;
	/** Entry effects of each beat (slow-mo, the floor wiped, the rings, the dive's impact, the roar). */
	void EnterPhaseBeat(uint8 Beat);
	// Hit reactions and deaths
	EBabelHitReaction Reaction = EBabelHitReaction::None;
	float ReactionTime = 0.f;
	float ReactionDuration = 0.f;
	float ReactionSlideDone = 0.f;
	FVector ReactionDirection = FVector::ForwardVector;
	FBabelReactFrame ReactionFrame;
	EBabelDeathStyle DeathStyle = EBabelDeathStyle::Crumple;
	float DeathTime = 0.f;
	float DeathTravelDone = 0.f;
	float DeathSpinDone = 0.f;
	FVector DeathDirection = FVector::ForwardVector;
	FVector DeathStartScale = FVector::OneVector;
	bool bDeathToppled = false;
	bool bDeathCuePlayed = false;
	// Signature trait
	EBabelEnemyTrait Trait = EBabelEnemyTrait::None;
	float TraitClock = 0.f;
	float PhaseOffset = 0.f;
	bool bWasPhased = false;
	bool bArmorCracked = false;
	bool bShieldUp = true;
	float ShieldTimer = 0.f;
	TArray<float> RecentHitTimes;
	float LastHurtTime = -100.f;
	float SkittishReadyAt = 0.f;
	float HopRemaining = 0.f;
	FVector HopDirection = FVector::ZeroVector;
	float CloseTime = 0.f;
	float BlinkReadyAt = 0.f;
	bool bEnraged = false;
	int32 ShellStepsTaken = 0;
	float HardenUntil = -1.f;
	bool bTraitArmor = false;
	float TraitArmorUntil = -1.f;
	float CenserPulse = 0.f;
	bool bFuseLit = false;
	bool bFuseBlown = false;
	float FuseBurstAt = -1.f;
};
