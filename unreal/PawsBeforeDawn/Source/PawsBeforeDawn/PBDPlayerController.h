// Reads the keyboard and gamepads. Both cats share one keyboard, which only reaches the first
// player's controller, so that controller drives both cats from the keyboard; each controller
// also drives its own cat from its own gamepad.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "PBDPlayerController.generated.h"

class APBDCat;

UCLASS()
class APBDPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void PlayerTick(float Dt) override;
	APBDCat* MyCat() const;

	int32 CatIndex = 0;

private:
	struct FKeySet { FKey Up, Down, Left, Right, TurnL, TurnR; TArray<FKey> Jump, Use; };
	void ReadKeys(const FKeySet& K, APBDCat* Cat, float Dt);
	void ReadPad(APBDCat* Cat, float Dt);
};
