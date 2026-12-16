#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Movement/BabelMovementComponent.h"
#include "Progression/BabelCrossroads.h"
#include "BabelIntrinsics.generated.h"

class ABabelCharacter;
struct FBabelAttack;
struct FBabelRollContext;
struct FBabelWeaponArt;

/**
 * Every champion's innate trait: the thing their kit is built around, that every pick on the climb can feed.
 * Original designs, each pushing a different way to move and fight.
 */
UENUM(BlueprintType)
enum class EBabelIntrinsic : uint8
{
	None,
	FullHouse,     // Bard: rotate different moves to draw a winning hand
	ThroughTheGap, // Silhouette: dash through enemies to mark them; dash strikes cash marks in; kills reset dashes
	Momentum,      // Brawn: dashes and hits build momentum; skills grant a free dash; full momentum hits like a wall
	WildGrowth,    // Aurene: afflictions spread from the dead; skills heal per enemy caught
	TongueThief,   // Prong: steals from parries and ripostes, borrowed moves twice as long and stronger
	Overcharge,    // Fizz: weave skills back to back for free, empowered casts; three weaves turn the dodge into a blink
	ColdBlood      // Lizard: dashes body-check; below 40% health the blood runs cold (lifesteal, poise)
};

USTRUCT(BlueprintType)
struct FBabelIntrinsicDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Intrinsic") EBabelIntrinsic Id = EBabelIntrinsic::None;
	UPROPERTY(BlueprintReadOnly, Category = "Intrinsic") FText Name;
	UPROPERTY(BlueprintReadOnly, Category = "Intrinsic") FText Description;
	/** One line on what to look for on the climb to feed it. */
	UPROPERTY(BlueprintReadOnly, Category = "Intrinsic") FText Synergy;
};

/** Bard: a hand of up to three different moves. Repeating a move throws the hand in. Plain struct, unit tested. */
struct TOWEROFBABEL_API FBabelHand
{
	static constexpr int32 Size = 3;
	TArray<FName, TInlineAllocator<Size>> Cards;
	bool bReady = false;
	/** Different moves a hand needs (Crossroads: 2 to 4). */
	int32 Need = Size;
	/** Repeats don't throw the hand in, they just don't count. */
	bool bForgiving = false;

	/** Play a move. True when this completes a full hand (the next hit cashes it). */
	bool Play(FName Move);
	void Clear() { Cards.Reset(); bReady = false; }
};

/** Brawn: stacks that build and fall off. */
struct TOWEROFBABEL_API FBabelMomentum
{
	static constexpr int32 Max = 5;
	static constexpr float DecayDelay = 2.5f;
	int32 Stacks = 0;
	float SinceGain = 0.f;
	float DecayTimer = 0.f;
	/** Tuned by Crossroads. */
	int32 Cap = Max;
	float Delay = DecayDelay;
	float StepSeconds = 1.f;

	void Gain(int32 N = 1) { Stacks = FMath::Min(Cap, Stacks + N); SinceGain = 0.f; DecayTimer = 0.f; }
	/** One stack falls per second once DecayDelay passes without a gain. */
	void Tick(float DeltaSeconds);
	bool IsFull() const { return Stacks >= Cap; }
	int32 Spend() { const int32 Had = Stacks; Stacks = 0; return Had; }
};

/** Fizz: casts close together are weaves. */
struct TOWEROFBABEL_API FBabelWeave
{
	static constexpr float Window = 2.5f;
	static constexpr int32 BlinkAt = 3;
	float LastCastTime = -100.f;
	int32 Chain = 0;
	bool bBlinkReady = false;
	/** Tuned by Crossroads. */
	float WindowSeconds = Window;
	int32 BlinkNeed = BlinkAt;

	/** A cast at Now. True if it weaves off the last one. */
	bool Cast(float Now);
	void Reset() { LastCastTime = -100.f; Chain = 0; bBlinkReady = false; }
};

namespace BabelIntrinsics
{
	TOWEROFBABEL_API const FBabelIntrinsicDef& Get(EBabelIntrinsic Id);
	TOWEROFBABEL_API EBabelIntrinsic ForChampion(FName ChampionId);

	/** Cold Blood's threshold. */
	constexpr float ColdBloodHealth = 0.4f;
}

/**
 * Runs a champion's intrinsic. The character calls the hooks; this decides what they do.
 */
UCLASS(ClassGroup = (Babel), meta = (BlueprintSpawnableComponent))
class TOWEROFBABEL_API UBabelIntrinsicComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBabelIntrinsicComponent();

	void SetIntrinsic(EBabelIntrinsic InId);

	/** The roads this champion took at its Crossroads. Applies the tuning at once; safe mid-fight. */
	void SetCrossroads(const TArray<FName>& Taken);
	const FBabelCrossroadTuning& GetTuning() const { return Tuning; }
	EBabelIntrinsic GetIntrinsic() const { return Id; }
	const FBabelIntrinsicDef& GetDef() const { return BabelIntrinsics::Get(Id); }

	/** Short live readout for the HUD ("Momentum 3/5", "Hand 2/3"). Empty when there's nothing to show. */
	FString GetStatusText() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ---- Hooks ----
	int32 GetBonusDashCharges() const;
	/** May alter the dash about to happen (Overcharge blink). */
	void ModifyDash(FBabelDodgeShape& Shape);
	/** True if this dash should cost no stamina (Brawn after a skill). Consumes the perk. */
	bool ConsumeFreeDash();
	bool HasFreeDash() const { return bFreeDash; }
	void OnDashStarted();
	void OnDashEnded();
	/** We dashed through this enemy. */
	void OnPassedThrough(ABabelCharacter* Enemy);
	/** Dashes that shove whoever they run into. */
	bool BodyChecksOnDash() const { return Id == EBabelIntrinsic::ColdBlood; }

	/** Change a freshly built skill, art or ultimate (Aurene: heal per enemy caught). */
	void ModifyBuiltMove(FBabelWeaponArt& Move) const;
	/**
	 * A special move is being cast (a copy the caller will use). Returns the stamina scale. MoveKey names the
	 * move for rotation-based traits.
	 */
	float OnMoveCast(FBabelWeaponArt& Move, FName MoveKey);
	/** Light, heavy and dash strikes count as moves for the Bard's hand. */
	void OnAttackStarted(FName AttackKey, bool bHeavy);

	/** Outgoing hit about to roll against Victim: add dice and flat damage. */
	void ModifyOutgoing(ABabelCharacter* Victim, const FBabelAttack& Attack, bool bDashStrike, FBabelRollContext& Ctx);
	void OnHitLanded(ABabelCharacter* Victim, const FBabelAttack& Attack, int32 Damage);
	void OnKill(ABabelCharacter* Victim);

	/** Prong steals on a parry too, and borrowed moves last two casts. */
	bool StealsOnParry() const { return Id == EBabelIntrinsic::TongueThief; }
	int32 BorrowedUses() const { return Id == EBabelIntrinsic::TongueThief ? FMath::Max(1, Tuning.BorrowedUses) : 1; }
	void EmpowerBorrowed(FBabelWeaponArt& Move) const;
	void OnBorrowedCast();

	float GetLifestealBonus() const;
	float GetPoiseScale() const;
	bool IsColdBloodActive() const;

	/** Floors and duels start clean. */
	void ResetForFight();

	bool IsMarked(const ABabelCharacter* Enemy) const;

private:
	ABabelCharacter* GetChampion() const;

	/** Push the tuning into the plain state structs. */
	void ApplyTuning();
	void Cash(ABabelCharacter* Victim, int32 Die, const TCHAR* Label, FBabelRollContext& Ctx) const;

	EBabelIntrinsic Id = EBabelIntrinsic::None;
	FBabelCrossroadTuning Tuning;
	/** Blink Strike: the next hit before this time adds 1d12. */
	float BlinkStrikeUntil = -1.f;
	/** Last Word: the next special hit before this time rolls max. */
	float LastWordUntil = -1.f;
	FBabelHand Hand;
	FBabelMomentum Momentum;
	FBabelWeave Weave;
	bool bFreeDash = false;
	float FreeDashUntil = 0.f;
	TMap<TWeakObjectPtr<ABabelCharacter>, float> Marks;
	TSet<TWeakObjectPtr<ABabelCharacter>> CheckedThisDash;
	bool bInDash = false;
};
