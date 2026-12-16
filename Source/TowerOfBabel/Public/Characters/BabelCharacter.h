#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayAbilitySpec.h"
#include "GameplayTagContainer.h"
#include "Combat/BabelCombatTypes.h"
#include "Combat/BabelDice.h"
#include "Combat/BabelStatusEffects.h"
#include "Combat/BabelWeaponArt.h"
#include "Data/BabelSkillTypes.h"
#include "Data/BabelItemTypes.h"
#include "Movement/BabelMovementComponent.h"
#include "Data/BabelEconomyTypes.h"
#include "Movement/BabelFlow.h"
#include "Combat/BabelCastStyle.h"
#include "Combat/BabelSwingPose.h"
#include "Combat/BabelHitReact.h"
#include "Magic/BabelSpells.h"
#include "Magic/BabelImbues.h"
#include "Combat/BabelAttackControls.h"
#include "Magic/BabelSpellFeel.h"
#include "Combat/BabelCombo.h"
#include "Combat/BabelOmens.h"
#include "Combat/BabelAbilityKit.h"
#include "Data/BabelSpellcraft.h"
#include "AI/BabelEnemyIntent.h"
#include "BabelCharacter.generated.h"

class UAbilitySystemComponent;
class UBabelAttributeSet;
class UGameplayAbility;
class UAnimMontage;
class UAnimInstance;
class USkeletalMesh;
class UBabelBuildComponent;
class UBabelProceduralAnimComponent;
class UBabelIntrinsicComponent;
class UBabelSpellbookComponent;
class UBabelDisciplineComponent;
class UBabelAnimSet;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FBabelHitSignature, ABabelCharacter*, Other, const FBabelDamageResult&, Result, EBabelHitOutcome, Outcome);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FBabelDeathSignature, ABabelCharacter*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FBabelPerfectDodgeSignature);

/** A move's buff while it runs. Not reflected: it lives and dies within a duel. */
struct FBabelActiveBuff
{
	FBabelMoveBuff Buff;
	float EndTime = 0.f;
	bool bHoldsHyperArmor = false;
};

/**
 * Base champion: owns the Ability System Component, stats, attacks and the whole hit pipeline
 * (parry, block, poise, stagger, riposte, knockback, death). The player and the AI rival both
 * derive from this, so they fight by exactly the same rules.
 */
UCLASS(Abstract)
class TOWEROFBABEL_API ABabelCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABabelCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float DeltaSeconds) override;

	// ---- Actions (player input and AI use the same calls) ----
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryLightAttack();

	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryHeavyAttack();

	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryDodge(FVector WorldDirection);

	/** Hold to sprint (not while locked on). Drains stamina; stops when it runs out. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	void SetWantsSprint(bool bWants);

	UFUNCTION(BlueprintPure, Category = "Babel|Movement")
	bool IsSprinting() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Movement")
	UBabelMovementComponent* GetBabelMovement() const;

	/** The dodge the next dodge ability will perform. Set by TryDodge from the direction and lock-on. */
	const FBabelDodgeShape& GetPendingDodgeShape() const { return PendingDodgeShape; }

	/** The montage for a dodge kind, falling back to the generic dodge. */
	UAnimMontage* GetDodgeMontageFor(EBabelDodgeKind Kind) const;

	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryBlock();

	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	void StopBlocking();

	/** The equipped weapon's special move (Q / gamepad Y). */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryWeaponArt();

	/** A learned skill from the bar (keys 1-4, gamepad d-pad). Slot from 0. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TrySkill(int32 Slot);

	// ---- Weapon art ----
	bool IsWeaponArtReady() const;
	float GetWeaponArtCooldownRemaining() const;
	const FBabelWeaponArt& GetWeaponArt() const { return WeaponArt; }

	// ---- Learned skills ----
	int32 GetNumSkills() const { return Skills.Num(); }
	/** Null for an empty slot. */
	const FBabelWeaponArt* GetSkill(int32 Slot) const { return Skills.IsValidIndex(Slot) ? &Skills[Slot] : nullptr; }
	bool IsSkillReady(int32 Slot) const;
	/** Charges ready on a skill with charges (-1 for a plain cooldown skill). */
	int32 GetSkillCharges(int32 Slot) const;
	/** A recast skill whose window is open: the next press is its next part. */
	bool IsSkillRecastOpen(int32 Slot) const;
	/** Seconds left on an open recast window (0 if none). */
	float GetSkillRecastTimeLeft(int32 Slot) const;
	/** Shield left (0 if none or expired). */
	float GetShield() const;
	float GetSkillCooldownRemaining(int32 Slot) const;

	// ---- Special moves: the weapon art and every skill run through one ability ----
	/** Slot value meaning "the weapon art" rather than a skill. */
	static constexpr int32 WeaponArtSlot = -1;
	/** Slot value meaning "the ultimate". */
	static constexpr int32 UltimateSlot = -2;
	/** Slot value meaning "the move borrowed from someone else". */
	static constexpr int32 BorrowedSlot = -3;
	/** Slot value meaning "a spell" (PendingSpellPage says which). */
	static constexpr int32 SpellSlot = -4;

	// ---- Borrowed moves (parry or riposte a champion to take their best move) ----
	/** Cast the borrowed move (E / left stick click). */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryBorrowed();
	bool HasBorrowed() const { return BorrowedUses > 0 && BorrowedMove.IsValid(); }
	const FBabelWeaponArt& GetBorrowedMove() const { return BorrowedMove; }
	int32 GetBorrowedUses() const { return BorrowedUses; }
	FText GetBorrowedFrom() const { return BorrowedFrom; }
	/** Take Victim's best move: their ultimate, else their weapon art, else a skill. */
	void StealMoveFrom(ABabelCharacter* Victim);

	// ---- Flow: dash charges, chains, dash strikes and cancels ----
	const FBabelDashCharges& GetDashCharges() const { return DashCharges; }
	int32 GetDashChainIndex() const { return DashChainIndex; }
	/** World time the last dodge started (camera punch, movement feel). */
	float GetLastDodgeStartTime() const { return LastDodgeStartTime; }
	/** The running swing came out of a dash. */
	bool IsDashStriking() const { return bAttackInProgress && bCurrentDashStrike; }
	void RefundDashCharges(int32 Count);
	/** The dodge ability reports the end of its travel: from here the recovery can be cancelled into a dash strike. */
	void NotifyDodgeTravelEnded();
	/** The dodge ability ended (or was cancelled). */
	void NotifyDodgeEnded();
	/** An attack pressed now would come out as a dash strike. */
	bool IsInDashStrikeWindow() const;
	/** Take Seconds off the weapon art and every skill cooldown. */
	void ReduceCooldowns(float Seconds);

	/** Spellcraft: finish the cooldown of every bar skill whose link answers this trigger. */
	void FireLinkTrigger(EBabelLinkTrigger Trigger);
	/** Someone's dash ran into us (Cold Blood). */
	void BodyCheckedBy(ABabelCharacter* By);

	// ---- Intrinsic ----
	UBabelIntrinsicComponent* GetIntrinsics() const { return Intrinsics; }

	// ---- Magic (Magic/BabelSpells) ----
	UBabelSpellbookComponent* GetSpellbook() const { return Spellbook; }
	/** Crafting schools: put a syllable in the mouth (Z, X, V / right stick). */
	bool VoiceSyllable(EBabelSpellElement Syllable);
	/** Page -1 speaks the voiced word; 0.. casts a page of the book. Runs through the special-move ability. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TrySpell(int32 Page);
	bool IsSpellReady(int32 Page) const;
	/** The residue a word left on this body (Kindled, Frosted, Stirred), or None once it fades. */
	EBabelSpellElement GetSpellResidue() const;
	float GetSpellResidueTimeLeft() const;
	/** Lose health without a hit (blood prices). Never kills: leaves at least 1. */
	void PayHealth(float Amount);
	/** Recompute walk speed (buffs, augments, held Gale). */
	void RefreshWalkSpeed() { UpdateWalkSpeed(); }
	// ---- Discipline (Combat/BabelDiscipline) ----
	UBabelDisciplineComponent* GetDiscipline() const { return Discipline; }
	/** Light while holding block: spend breath on the learned technique. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryTechnique();
	/** Something landed hard (a technique, a reaction, a woven word): players shake the camera. */
	virtual void OnImpactKick(float Trauma) {}

	// ---- Combo chain (Combat/BabelCombo): variety pays ----
	/** A landed action of this kind (players only): extends the chain, may climb a tier or fire a recipe. */
	void NoteCombo(EBabelComboLink Link);
	const FBabelComboChain& GetCombo() const { return Combo; }
	/** Outgoing damage multiplier from the live chain's tier. */
	float GetComboDamageScale() const;

	// ---- Omens (Combat/BabelOmens): what a hit does, beyond its number ----
	/** Laid Bare: takes more damage from everything for a moment. */
	bool IsExposed() const;
	/** Unnerve: deals less damage for a moment. */
	bool IsUnnerved() const;
	/** Exposes this body: +Pct% damage from everything for Seconds (Laid Bare, an Ashen Brander's brand). */
	void Expose(float Seconds, float Pct);
	/** "EXPOSED  SEAL x3 0.6s" for the enemy bar. */
	FString GetOmenText() const;
	/** Overwhelm: swings until the next one overwhelms (0 without the augment). */
	int32 GetOverwhelmLeft() const;
	/** Grudge: damage waiting to come back (0 if none or gone cold). */
	int32 GetGrudgeBanked() const;

	// ---- Habits (AI/BabelEnemyIntent): what the player leans on, read by the Tower's enemies ----
	const FBabelHabits& GetHabits() const { return Habits; }
	void NoteHabit(EBabelAnswer Habit, float Amount) { Habits.Note(Habit, Amount); }
	/** The habit the Tower has read, or None. */
	EBabelAnswer GetReadHabit() const { return Habits.Dominant(BabelEnemyIntent::ReadThreshold); }

	// ---- Charged heavy (Combat/BabelAttackControls) ----
	/** The next heavy comes out shaped by this release (the player sets it on letting go). */
	void SetPendingCharge(const FBabelChargeRelease& Release) { PendingCharge = Release; }
	/** Coiling a heavy: slower walk, the coil pose. Meter 0..1; Gleam: inside the Perfect window. */
	void SetHeavyCharge(bool bCharging, float Meter, bool bGleam);
	bool IsChargingHeavy() const { return bChargingHeavy; }
	float GetHeavyChargeMeter() const { return bChargingHeavy ? HeavyChargeMeter : 0.f; }
	bool IsHeavyChargeGleaming() const { return bChargingHeavy && bHeavyChargeGleam; }

	/** A floating headline over this body (other systems' announcements). */
	void ShowPopup(const FString& Headline, const FString& Sub, const FLinearColor& Color) { Popup(Headline, Sub, Color); }
	/** The element of the combo field you're standing in (your own team's or the floor's), for the HUD. */
	EBabelComboField GetComboFieldUnderfoot() const;
	/** The moveset in use (the equipped weapon's family, else the default), for the anim audit. */
	const UBabelAnimSet* GetActiveAnimSet() const { return ActiveAnimSet ? ActiveAnimSet.Get() : DefaultAnimSet.Get(); }
	/** Combos landed this run, for the run summary and the coach. */
	int32 GetCombosLanded() const { return CombosLanded; }

	// ---- Cast animation ----
	/** The body language of the move being cast. */
	EBabelCastStyle GetActiveCastStyle() const { return bMoveActive ? ActiveCastStyle : EBabelCastStyle::Auto; }
	/** The cast pose right now (neutral when not casting). */
	FBabelCastPose GetCastPose(EBabelCastPhase& OutPhase) const;

	// ---- Ultimate and Wrath ----
	/** The ultimate (F / left trigger). Needs a full Wrath meter, which empties on use. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Actions")
	bool TryUltimate();
	bool HasUltimate() const { return UltimateMove.IsValid(); }
	const FBabelWeaponArt& GetUltimateMove() const { return UltimateMove; }
	float GetWrath() const { return Wrath; }
	bool IsUltimateReady() const { return HasUltimate() && Wrath >= BabelEconomy::MaxWrath; }
	void AddWrath(float Amount);

	// ---- Belt (Data/BabelConsumables) ----
	/** H / gamepad A: drink the best healing draught on the belt. Draughts share a short cooldown. */
	bool DrinkDraught();
	/** T, or block + H / A: use the belt slot the selection rests on (R / X in a fight moves it). */
	bool UseBeltItem();
	/** Use one of a consumable: heal, buff, burst or wrath. The plume can't be used by hand. */
	bool UseConsumable(FName ConsumableId);
	/** Seconds until the next draught, 0 when ready. */
	float GetDraughtReadyIn() const;
	float GetBuffLifesteal() const;
	/** The ability asks: is the move that was just requested off cooldown? */
	bool IsPendingMoveReady() const;
	/** Called by the ability: spend stamina, start the cooldown, face the target, play the montage. Returns the move and its slot. */
	FBabelWeaponArt BeginSpecialMove(int32& OutSlot);
	/** Called by the ability at the end of the wind-up: movement, buffs and the hit itself. */
	void ReleaseSpecialMove(const FBabelWeaponArt& Move, int32 Slot);
	/** Seconds the release keeps the user busy and untouchable (a leap's air time). 0 for most moves. */
	static float GetMoveTravelTime(const FBabelWeaponArt& Move);
	/** The move being performed right now, if any (anim instance, HUD). */
	const FBabelWeaponArt* GetActiveMove() const { return bMoveActive ? &ActiveMove : nullptr; }
	void NotifySpecialMoveEnded();
	/** The move has released and is in recovery: a dash or another word may cut it (Magic/BabelSpellFeel). */
	void NotifySpecialMoveRecovering() { bMoveRecovering = true; }

	// ---- Drawing a word (hold the cast key through the wind-up) ----
	/** The player holds (or let go of) the key that cast the current word. */
	void SetCastKeyHeld(bool bHeld) { bCastKeyHeld = bHeld; }
	/** At the end of the wind-up: a word whose key is still held gets drawn out. */
	bool WantsToDrawMove() const { return bMoveActive && bActiveMoveIsSpell && bCastKeyHeld && IsPlayerControlled(); }
	void BeginDraw();
	/** Polled while drawing: false once the key is let go or the limit is reached. Plays the gleam cue. */
	bool TickDraw();
	/** Shape the move by how long it was drawn and pay out a Perfect draw. */
	void FinishDraw(FBabelWeaponArt& Move);
	bool IsDrawing() const { return bDrawingMove; }
	float GetDrawExtra() const;
	float GetDrawMeter() const { return bDrawingMove ? BabelSpellFeel::DrawMeter(GetDrawExtra()) : 0.f; }
	bool IsDrawGleaming() const { return bDrawingMove && BabelSpellFeel::IsDrawGleam(GetDrawExtra()); }

	// ---- Buffs from moves ----
	void AddBuff(const FBabelMoveBuff& Buff);
	const TArray<FBabelActiveBuff>& GetActiveBuffs() const { return ActiveBuffs; }
	int32 GetBuffFlatDamage() const;
	float GetBuffDefense() const;
	int32 GetBuffCritDrop() const;

	/** Called on the killer when something it hit dies (Bloodrush). */
	void NotifyKilledOther(ABabelCharacter* Victim);

	// ---- Status effects ----
	/** Add stacks of a status. Source gets credit for burn and bleed kills. */
	void ApplyStatus(EBabelStatus Status, int32 Stacks, ABabelCharacter* Source);
	const FBabelStatusSet& GetStatusEffects() const { return StatusEffects; }

	/** Damage that skips the hit pipeline (burn ticks, bleed bursts): no defense, no flinch. */
	void ApplyDirectDamage(int32 Amount, ABabelCharacter* Source, const FString& Label, const FLinearColor& Color);

	/** Chill slows movement through here. */
	virtual void AddMovementInput(FVector WorldDirection, float ScaleValue = 1.0f, bool bForce = false) override;

	/** Weapon family of the equipped main hand (None when unarmed or not a champion). */
	EBabelWeaponFamily GetWeaponFamily() const;

	// ---- Lock-on ----
	UFUNCTION(BlueprintCallable, Category = "Babel|Lock On")
	void SetLockTarget(ABabelCharacter* NewTarget);

	UFUNCTION(BlueprintPure, Category = "Babel|Lock On")
	ABabelCharacter* GetLockTarget() const { return LockTarget.Get(); }

	UFUNCTION(BlueprintPure, Category = "Babel|Lock On")
	bool IsLockedOn() const { return LockTarget.IsValid(); }

	// ---- State ----
	/** False while committed to an attack, dodging, staggered or dead. Blocking still allows a slow walk. */
	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool CanMove() const;

	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool HasStateTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool IsDead() const { return bIsDead; }

	/** Perfect Read is primed: the next hit rolls max. */
	bool IsPerfectReadReady() const { return bPerfectReadReady; }

	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool IsTelegraphing() const { return bTelegraphing; }

	/** Seconds until the current wind-up lands, or a large number when not winding up. Lets AI time parries. */
	UFUNCTION(BlueprintPure, Category = "Babel|State")
	float GetTimeUntilHit() const;

	/** True during an attack's recovery, before the chain window: the moment to punish. */
	UFUNCTION(BlueprintPure, Category = "Babel|State")
	bool IsInRecovery() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetHealth() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetStamina() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetMaxStamina() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetPoise() const;

	UFUNCTION(BlueprintPure, Category = "Babel|Vitals")
	float GetMaxPoise() const;

	float GetDefenseRating(EBabelDamageType Type) const;

	UFUNCTION(BlueprintPure, Category = "Babel|Build")
	UBabelBuildComponent* GetBuild() const { return Build; }

	/** Untrained weapons only get their basic attack (design doc training table). */
	bool CanHeavyAttack() const;

	/** Stamina an attack really costs, after set bonuses. */
	float GetAttackStaminaCost(const FBabelAttack& Attack) const;

	void RefundStamina(float Amount);
	void Heal(float Amount);

	/** Clear once-per-duel effects (Tower's Favor, Seraph's Vigil), refill stamina and poise, and optionally health. */
	UFUNCTION(BlueprintCallable, Category = "Babel|Build")
	void ResetForDuel(bool bRestoreHealth = true);

	/** Enemy telegraphs aimed at this character last this much longer (Foresight). 1 = normal. */
	float GetTelegraphTimeScale() const;

	/** For an enemy's Punisher check: is this character in an attack's recovery right now? */
	virtual bool IsPunishable() const { return IsInRecovery(); }

	UBabelProceduralAnimComponent* GetProceduralAnim() const { return ProceduralAnim; }

	// ---- Animation-facing state (read by UBabelAnimInstance) ----
	/** 0..1 through the current wind-up, 0 when not winding up. */
	float GetWindupAlpha() const;
	/** World direction the last hit came from (attacker to us) and when. */
	FVector GetLastHitDirection() const { return LastHitDirection; }
	float GetLastHitTime() const { return LastHitTakenTime; }
	float GetLastHitStrength() const { return LastHitStrength; }
	float GetLastPerfectDodgeTime() const { return LastPerfectDodgeTime; }

	/** Choose the champion before BeginPlay (e.g. with SpawnActorDeferred). */
	void SetChampionId(FName InId) { ChampionId = InId; }
	FName GetChampionId() const { return ChampionId; }

	/** First light attack or the heavy, for range checks and the HUD. */
	const FBabelAttack& GetAttack(bool bHeavy) const;
	const TArray<FBabelAttack>& GetLightCombo() const { return LightCombo; }
	int32 GetComboIndex() const { return ComboIndex; }
	/** Wind-ups are multiplied by this: the base multiplier, slowed further while chilled. */
	float GetWindupMultiplier() const { return WindupMultiplier * StatusEffects.WindupScale(); }
	void SetWindupMultiplier(float Value) { WindupMultiplier = FMath::Max(0.5f, Value); }
	int32 GetAttackSerial() const { return AttackSerial; }
	int32 GetTeam() const { return Team; }
	/** The Unfinished Crown puts each force on its own side. */
	void SetTeam(int32 InTeam) { Team = InTeam; }
	/** Stillness decree: every dash charge gone (they refill as normal). */
	void DrainDashCharges() { DashCharges.Charges = 0; DashCharges.Progress = 0.f; }
	const FText& GetChampionName() const { return ChampionName; }
	const FBabelStats& GetStats() const { return Stats; }
	FVector GetLastMoveDirection() const { return LastMoveDirection; }
	UAnimMontage* GetDodgeMontage() const { return DodgeMontage; }
	UAnimMontage* GetBlockMontage() const { return BlockMontage; }

	/** The closest living enemy, or null. */
	ABabelCharacter* FindNearestEnemy(float MaxDistance) const;

	// ---- Called by abilities ----
	/** Returns the attack to perform now and advances the light combo. */
	FBabelAttack ConsumeNextAttack(bool bHeavy);
	void NotifyAttackFinished(bool bWasCancelled);
	void SpendStamina(float Amount);
	void BeginAttack(const FBabelAttack& Attack);
	void PerformAttackHit(const FBabelAttack& Attack);
	void EndTelegraph();
	FVector ConsumeDodgeDirection();

	/** Turn to face the lock target, or the nearest enemy in reach, or the stick direction. */
	void FaceBestTarget();

	/**
	 * Returns true if the attack connected (including blocked and parried). SourceLocation is where the
	 * hit comes from for facing and knockback (a slam's centre, a projectile); defaults to the attacker.
	 */
	bool ReceiveHit(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FVector* SourceLocation = nullptr);

	/** Stagger for a duration: cancels everything, opens you to a riposte. */
	void BeginStagger(float Duration);

	/** Fired on the victim. Bind camera shake, VFX, sounds. */
	UPROPERTY(BlueprintAssignable, Category = "Babel|Events")
	FBabelHitSignature OnHitTaken;

	/** Fired on the attacker. */
	UPROPERTY(BlueprintAssignable, Category = "Babel|Events")
	FBabelHitSignature OnHitLanded;

	UPROPERTY(BlueprintAssignable, Category = "Babel|Events")
	FBabelDeathSignature OnDied;

	/** Dodged through a hit right at the start of the dodge. Slow-mo, refunds, afterimages. */
	UPROPERTY(BlueprintAssignable, Category = "Babel|Events")
	FBabelPerfectDodgeSignature OnPerfectDodge;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void ApplyBuild();

	// ---- Hooks for non-champion combatants (enemies) ----
	/** Champions take stats, gear and attacks from the build component. Enemies return false and set themselves up. */
	virtual bool UsesChampionBuild() const { return true; }
	virtual void InitNonChampion() {}
	virtual void OnStaggerBegin(float Duration) {}
	virtual void OnDeathBegin(ABabelCharacter* Killer) {}
	/** A clean hit landed and we're still standing: play the body's reaction (enemies pick a pose). */
	virtual void OnHitReaction(const FBabelHitReactInput& In, const FVector& BlowDirection) {}
	/** The victim's own damage rules (enemy traits: front plates, phasing, wisp shields). 1 = unchanged. */
	virtual float ScaleIncomingDamage(ABabelCharacter* Attacker, const FBabelAttack& Attack, EBabelDamageType Type, bool bFrontal) { return 1.f; }
	/** We landed a clean hit on Victim (after damage). */
	virtual void OnLandedHit(ABabelCharacter* Victim, int32 Damage, EBabelHitOutcome Outcome) {}
	/** How heavy this body is for reactions and deaths. */
	virtual EBabelBodyWeight GetBodyWeight() const { return EBabelBodyWeight::Medium; }
	/** What the killing blow looked like (valid from OnDeathBegin on). */
	const FBabelKillContext& GetLastKill() const { return LastKill; }
	/** White flash on the body when hit. */
	virtual void FlashHit(const FLinearColor& Color, float Duration);

	virtual FBabelRollContext MakeAttackRollContext(const FBabelAttack& Attack);
	virtual void Landed(const FHitResult& Hit) override;

	/** Victim-side dice: Punisher, Shatter, Executioner, Opportunist. Adds to the attacker's context. */
	void AddVictimDice(ABabelCharacter* Attacker, const FBabelAttack& Attack, FBabelRollContext& Ctx, bool& bOutShatter) const;
	/** After a clean hit: the attack's status and the attacker's status augments. */
	void ApplyOnHitStatuses(ABabelCharacter* Attacker, const FBabelAttack& Attack);
	void TickStatusEffects(float DeltaSeconds);
	/** Pick montages for the equipped weapon family from AnimSets. */
	void ApplyAnimSet();
	/** Skills: per-skill montage from the anim set, else one for the move's kind. */
	void ApplySkillMontages();
	/** Where a placed move lands: on the target (up to TravelDistance away) or straight ahead. */
	FVector PickMovePoint(const FBabelWeaponArt& Move);
	/** The damaging part of a move at a place: the area, or the volley. Echoes call it again. */
	void FireMoveHit(const FBabelWeaponArt& InMove, const FVector& At, float Yaw, float FillTime, int32 Slot);
	/**
	 * Combo fields: if this move is a finisher and it starts (or lands) inside one of your fields, reshape it (status,
	 * damage, push), buff or heal you, and say so. Inside an enemy field a Burst finisher unmakes the ground instead.
	 * Returns true if anything happened. ExtraBurst is set when the combo adds a second circle at At.
	 */
	bool TryComboFinisher(FBabelWeaponArt& Move, const FVector& At, float& OutExtraBurst);
	float LastComboTime = -100.f;
	float LastComboStepTime = -100.f;
	int32 CombosLanded = 0;
	/** Heal and buff the caster from a combo or a step. */
	void ApplyComboPayout(const FBabelComboResult& R);
	/** A dash out of your own field (BabelCombo::ResolveStep). */
	void TryComboStep();
	void TickBuffs();
	void ClearBuffs();
	void UpdateWalkSpeed();
	void TickSprint(float DeltaSeconds);
	/** Footsteps from distance travelled (stride length by speed), so they match the legs with or without animation. */
	void TickFootsteps(float DeltaSeconds);
	/** Wrath, lifesteal, thorns, bash and the kill streak, for one landed hit. May turn a hit into a stagger. */
	void ApplyTalismanHitEffects(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FBabelDamageResult& Result, EBabelHitOutcome& Outcome);
	/** Cleave: splash part of a swing onto enemies around the one it hit. */
	void ApplyCleave(const FBabelAttack& Attack, const ABabelCharacter* Primary);
	/** Attacker-side omens after a swing lands: arcs, aftershocks, undertow, overwhelm, grudge. */
	void ApplyOmensOnSwing(const FBabelAttack& Attack, ABabelCharacter* Primary);
	/** Victim-side omens after a hit resolves: exposure, unnerve, seals, overkill, the grudge bank. */
	void ApplyOmensOnReceive(ABabelCharacter* Attacker, const FBabelAttack& Attack, float HealthBefore, int32 Dealt, EBabelHitOutcome Outcome);
	/** A seal that's due bursts. */
	void TickOmens();
	/** Retort: the parry's shockwave. */
	void FireRetort(const FBabelAttack& Parried);
	/** The nearest living foe of this character within Range of Point, skipping Exclude. */
	ABabelCharacter* NearestFoeTo(const FVector& Point, float Range, const ABabelCharacter* Exclude) const;
	void PlayHitSounds(const FBabelAttack& Attack, const FBabelDamageResult& Result, EBabelHitOutcome Outcome, bool bCrit, const FVector& HitDirection);

public:
	/** One footstep sound at the feet. Called by stride tracking, or by the Babel Footstep anim notify. */
	void PlayFootstep();

	/** Where the player (or AI) wants to go right now, world space, for aim assist. Zero if no input. */
	virtual FVector GetAimInputDirection() const;

	/** Best enemy to swing at: inside a cone around the input, nearest first; no input: nearest. */
	ABabelCharacter* FindAimTarget(float MaxDistance) const;

	/** Step-in distance for an attack, magnetised to the target so swings connect without sliding through. */
	float GetAttackLungeDistance(const FBabelAttack& Attack) const;

	/** Heavy footfalls (brutes, golems). */
	virtual bool IsHeavyFooted() const { return false; }
	/** Body size for stride length. */
	virtual float GetFootstepScale() const { return 1.f; }

	/** True until a hard landing's recovery ends. */
	bool IsRecoveringFromLanding() const { return GetWorld() && GetWorld()->GetTimeSeconds() < LandRecoveryUntil; }

	/** Set when real locomotion animations carry Babel Footstep notifies: stride tracking stops. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Babel|Audio")
	bool bFootstepsFromAnimNotifies = false;

protected:
	/** Camera kick and similar on release. Players override. */
	virtual void OnSpecialMoveReleased(const FBabelWeaponArt& Move) {}
	bool TryDeathSave(float& InOutHealth);
	void HandleDodgedHit(const FBabelAttack& Attack);
	void Popup(const FString& Headline, const FString& Sub, const FLinearColor& Color);
	virtual void ApplyDefaultMeshIfMissing();
	void StartHitStop(float Duration);
	void ApplyKnockback(const FVector& From, float Strength);
	void Die(ABabelCharacter* Killer);
	void UpdateFacing(float DeltaSeconds);
	void RegenerateVitals(float DeltaSeconds);
	void ReportToGameMode(ABabelCharacter* Attacker, const FBabelAttack& Attack, const FBabelRollResult& Roll, EBabelHitOutcome Outcome);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|GAS")
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UBabelAttributeSet> Attributes;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|Build")
	TObjectPtr<UBabelBuildComponent> Build;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UBabelProceduralAnimComponent> ProceduralAnim;

	/** The champion's innate trait. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel")
	TObjectPtr<UBabelIntrinsicComponent> Intrinsics;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|Magic")
	TObjectPtr<UBabelSpellbookComponent> Spellbook;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|Discipline")
	TObjectPtr<UBabelDisciplineComponent> Discipline;

	/** Set when heavy is released after a hold; read and cleared by the next heavy. */
	FBabelChargeRelease PendingCharge;
	bool bChargingHeavy = false;
	/** The swing in progress ends the light chain / is a Full charged heavy (weaves key off both). */
	bool bSwingIsChainEnd = false;
	FBabelComboChain Combo;
	// Omens
	float ExposedUntil = -1.f;
	float ExposedPct = 0.f;
	float UnnervedUntil = -1.f;
	float UnnervePct = 0.f;
	FBabelSeal Seal;
	TWeakObjectPtr<ABabelCharacter> SealOwner;
	int32 SealPerStack = 0;
	FBabelOverwhelm Overwhelm;
	FBabelGrudge Grudge;
	FBabelHabits Habits;
	/** The special move in progress is a word, it's in recovery, its key is held, it's being drawn. */
	bool bActiveMoveIsSpell = false;
	bool bMoveRecovering = false;
	bool bCastKeyHeld = false;
	bool bDrawingMove = false;
	float DrawStartTime = 0.f;
	bool bDrawGleamCued = false;
	bool bSwingIsFullCharge = false;
	float HeavyChargeMeter = 0.f;
	bool bHeavyChargeGleam = false;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HitFlashMaterial;

	/** A dodge that a hit lands on within this many seconds of starting is a perfect dodge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float PerfectDodgeWindow = 0.2f;

	/** Global slow motion on a perfect dodge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float PerfectDodgeSlowMo = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float PerfectDodgeSlowMoSeconds = 0.4f;
	/** Which champion from the catalog this is: stats, starting kit and training come from it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	FName ChampionId = TEXT("Brawn");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	FText ChampionName;

	/** 0 = player side, anything else is hostile to 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	int32 Team = 0;

	/** Final stats, copied from the build component whenever it changes. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Babel|Champion")
	FBabelStats Stats;

	/** Light attacks chain through these in order. Pause longer than ComboResetTime and it starts over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	TArray<FBabelAttack> LightCombo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	FBabelAttack HeavyAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float ComboResetTime = 0.6f;

	/** Wind-ups are multiplied by this. Enemies use > 1 so their attacks read clearly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat", meta = (ClampMin = "0.5"))
	float WindupMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float StaminaRegenPerSecond = 35.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float StaminaRegenDelay = 0.8f;

	/** Regen rate multiplier while guarding. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float BlockingRegenScale = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float PoiseRegenPerSecond = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float PoiseRegenDelay = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float StaggerDuration = 0.7f;

	/** Stagger the attacker suffers when parried. Long enough for one riposte. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float ParriedStaggerDuration = 1.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float GuardBreakDuration = 1.0f;

	/** Fraction of damage a frontal block removes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float BlockDamageReduction = 0.8f;

	/** Damage multiplier on a staggered target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float RiposteMultiplier = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float HitStopDuration = 0.07f;

	/** How fast we turn to face a lock target, degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	float LockTurnRate = 540.f;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> LightAttackAbility;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> HeavyAttackAbility;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> DodgeAbility;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> BlockAbility;

	UPROPERTY(EditAnywhere, Category = "Babel|Abilities")
	TSubclassOf<UGameplayAbility> WeaponArtAbility;

	/** Movesets by weapon family. The equipped weapon picks its set; DefaultAnimSet covers the rest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TMap<EBabelWeaponFamily, TObjectPtr<UBabelAnimSet>> AnimSets;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UBabelAnimSet> DefaultAnimSet;

	UPROPERTY(Transient, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UBabelAnimSet> ActiveAnimSet;

	/** Bleed burst: base + dice, physical, ignores defense. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	int32 BleedBurstBase = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Combat")
	int32 BleedBurstDice = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> BlockMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> HitReactMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> StaggerMontage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Babel|Animation")
	TObjectPtr<UAnimMontage> BlockImpactMontage;

	/** Used only when no mesh is set (e.g. before Blueprint children exist). Third Person template mannequin by default. */
	UPROPERTY(EditAnywhere, Category = "Babel|Animation")
	TSoftObjectPtr<USkeletalMesh> FallbackMesh;

	UPROPERTY(EditAnywhere, Category = "Babel|Animation")
	TSoftClassPtr<UAnimInstance> FallbackAnimClass;

	UPROPERTY(EditAnywhere, Category = "Babel|Debug")
	bool bDrawCombatDebug = true;

private:
	friend class UBabelIntrinsicComponent;

	/** Cancel every running ability of this class (or its children). True if any was running. */
	bool CancelAbilitiesOfClass(TSubclassOf<UGameplayAbility> AbilityClass);
	/** If a swing is running and may be cancelled into Into, cancel it (paying the tax). False if it can't be. */
	bool TryCancelAttackInto(EBabelCancelInto Into);
	/** Is an attack ability running right now? */
	bool IsAttackAbilityActive() const;
	/** Cut a dash or a connected swing if allowed, then activate the special-move ability for PendingMoveSlot. */
	bool StartPendingSpecialMove();
	void TickFlow(float DeltaSeconds);
	void TickCastPose();

	FBabelDashCharges DashCharges;
	int32 DashChainIndex = 0;
	float LastDodgeEndTime = -100.f;
	float DodgeTravelEndedAt = -100.f;
	bool bDodgeTravelDone = false;
	bool bDodgeRunning = false;
	bool bNextAttackIsDashStrike = false;
	bool bAttackHitLanded = false;
	bool bCurrentAttackHeavy = false;
	bool bCurrentDashStrike = false;
	/** The last hit that landed on us was a crit (the Foundations' dead stay down only for crits). */
	bool bLastHitCrit = false;
	FBabelKillContext LastKill;
	bool bReformed = false;
	/** The last special move cast, for the Hall of Scribes' repeat tax. */
	FName LastSpecialKey;
	ECollisionResponse SavedPawnResponse = ECR_Block;
	FBabelWeaponArt BorrowedMove;
	int32 BorrowedUses = 0;
	FText BorrowedFrom;
	float MoveBeganAt = -100.f;
	float CastWindup = 0.4f;
	float CastRecovery = 0.5f;
	EBabelCastStyle ActiveCastStyle = EBabelCastStyle::Auto;
	bool bCastFromMontage = false;

	// ---- Swing rig (light chain and heavy, without montages) ----
	/** The pose of the current swing, or neutral. */
	FBabelCastPose GetSwingPose() const;
	int32 SwingPoseStep = 0;       // chain step of the swing in flight, -1 for a heavy
	EBabelSwingArc SwingArc = EBabelSwingArc::SlashRight;
	bool bSwingPoseActive = false;
	bool bSwingHeavy = false;
	float SwingHitTime = -1.f;     // world time the swing connected (or whiffed)
	float SwingRecovery = 0.4f;

	TWeakObjectPtr<ABabelCharacter> LockTarget;
	FGameplayAbilitySpecHandle BlockSpecHandle;
	FVector PendingDodgeDirection = FVector::ZeroVector;
	FBabelDodgeShape PendingDodgeShape;
	bool bWantsSprint = false;
	float FootstepDistance = 0.f;
	float Wrath = 0.f;
	FBabelWeaponArt UltimateMove;
	float LandRecoveryUntil = -1.f;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> DodgeForwardMontage;
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> DodgeBackMontage;
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> DodgeLeftMontage;
	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> DodgeRightMontage;
	FVector LastMoveDirection = FVector::ZeroVector;
	FRandomStream DamageRng;
	FTimerHandle HitStopTimer;
	FTimerHandle FlashTimer;
	FBabelStatusSet StatusEffects;
	TWeakObjectPtr<ABabelCharacter> LastStatusSource;
	FBabelWeaponArt WeaponArt;
	float WeaponArtReadyTime = 0.f;
	TArray<FBabelWeaponArt> Skills;
	float SkillReadyTimes[BabelSkills::MaxSlots] = { 0.f, 0.f, 0.f, 0.f };
	/** MOBA verbs per skill slot (Combat/BabelAbilityKit). */
	FBabelCastCharges SkillCharges[BabelSkills::MaxSlots];
	FBabelRecast SkillRecasts[BabelSkills::MaxSlots];
	/** Arcane Formulas: the last few skills cast, in order. */
	FBabelFormulaTracker Formulas;
	float LastSpiteTime = -100.f;
	float ShieldHP = 0.f;
	float ShieldUntil = -1.f;
	int32 PendingMoveSlot = WeaponArtSlot;
	int32 PendingSpellPage = -1;
	EBabelSpellElement SpellResidue = EBabelSpellElement::None;
	float SpellResidueUntil = 0.f;
	/** Residue, reactions and their splash after a word lands (or kills). */
	void ApplySpellAftermath(ABabelCharacter* Attacker, const FBabelAttack& Attack, EBabelReaction Reaction, int32 Damage, bool bKilled);
	/** What an attacker's weapon imbues do to this body after the hit: residue, statuses, areas, arcs, resonance. */
	void ApplyImbueAftermath(ABabelCharacter* Attacker, const FBabelImbueProc& Proc, EBabelReaction Resonance, bool bKilled);
	FBabelWeaponArt ActiveMove;
	bool bMoveActive = false;
	TArray<FBabelActiveBuff> ActiveBuffs;
	/** Follow Through: light attacks left that add 1d6. */
	int32 FollowThroughCharges = 0;
	float BaseWalkSpeed = 0.f;
	FVector LastHitDirection = FVector::ForwardVector;
	FVector DodgeStartLocation = FVector::ZeroVector;
	float LastHitStrength = 0.f;
	float LastDodgeStartTime = -100.f;
	float LastPerfectDodgeTime = -100.f;
	float WindupStartTime = 0.f;
	bool bPerfectDodgeSpent = true;
	FTimerHandle StaggerTimer;
	float LastStaminaSpendTime = -100.f;
	float LastHitTakenTime = -100.f;
	float LastAttackEndTime = -100.f;
	float HitExpectedTime = 0.f;
	int32 ComboIndex = 0;
	int32 AttackSerial = 0;
	bool bTelegraphing = false;
	bool bIsDead = false;
	bool bAttackInProgress = false;
	bool bBuildApplied = false;
	bool bPerfectReadReady = false;
	bool bTowersFavorUsed = false;
	bool bDeathSaveUsed = false;
	/** World time the next draught can be drunk. */
	float NextDraughtTime = 0.f;
	int32 LightAttackCounter = 0;
	int32 LandedHitCounter = 0;
	float BuildStaminaRegenScale = 1.f;
	float BuildRiposteMultiplier = 1.5f;
};
