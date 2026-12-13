#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BabelGameMode.generated.h"

class ABabelCharacter;
class ABabelArena;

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

/** Duel rules: Brawn vs one AI rival. Spawns the rival if the level has none, restarts after a death. */
UCLASS()
class TOWEROFBABEL_API ABabelGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABabelGameMode();

	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	void ReportHit(const FVector& WorldLocation, const FString& Headline, const FString& Breakdown, const FLinearColor& Color);
	const TArray<FBabelHitPopup>& GetHitPopups() const { return HitPopups; }

	/** Shown top-right, like "Floor 2: The Kilns". */
	const FString& GetFloorTitle() const { return FloorTitle; }

	void ReportCombat(const FString& Line);
	void OnChampionDied(ABabelCharacter* Victim, ABabelCharacter* Killer);

	const TArray<FBabelCombatLogLine>& GetCombatLog() const { return CombatLog; }
	const FString& GetBanner() const { return Banner; }

protected:
	UPROPERTY(EditAnywhere, Category = "Babel")
	TSubclassOf<ABabelCharacter> RivalClass;

	UPROPERTY(EditAnywhere, Category = "Babel")
	float RivalSpawnDistance = 700.f;

	/** Spawn the greybox Kilns arena when the level has no ABabelArena. Turn off once real levels exist. */
	UPROPERTY(EditAnywhere, Category = "Babel")
	bool bSpawnArenaIfMissing = true;

	UPROPERTY(EditAnywhere, Category = "Babel")
	TSubclassOf<ABabelArena> ArenaClass;

	UPROPERTY(EditAnywhere, Category = "Babel")
	FString FloorTitle = TEXT("FLOOR 2: THE KILNS");

	UPROPERTY(EditAnywhere, Category = "Babel")
	float PopupLifetime = 1.4f;

	UPROPERTY(EditAnywhere, Category = "Babel")
	float RestartDelay = 4.f;

	UPROPERTY(EditAnywhere, Category = "Babel")
	int32 MaxLogLines = 6;

private:
	void SpawnRivalIfMissing();
	void RestartDuel();

	TArray<FBabelCombatLogLine> CombatLog;
	TArray<FBabelHitPopup> HitPopups;
	FString Banner;
	FTimerHandle RestartTimer;
};
