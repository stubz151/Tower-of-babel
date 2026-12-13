#pragma once

#include "CoreMinimal.h"
#include "Characters/BabelCharacter.h"
#include "BabelRivalCharacter.generated.h"

/** An AI rival champion. Same rules as the player, slower readable wind-ups. */
UCLASS()
class TOWEROFBABEL_API ABabelRivalCharacter : public ABabelCharacter
{
	GENERATED_BODY()

public:
	ABabelRivalCharacter();
};
