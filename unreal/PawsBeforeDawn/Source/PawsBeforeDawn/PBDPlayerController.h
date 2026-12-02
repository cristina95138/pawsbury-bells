// Reads the keyboard and gamepads, and runs the title menu.
// Split screen: the keyboard only reaches the first player's controller, so that controller drives
// both cats from the keyboard; each controller also drives its own cat from its own gamepad.
// Online: each player drives their own cat with either set of keys.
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

	// title menu state, drawn by the HUD
	bool bTyping = false;      // typing a friend's address
	FString Address;
	int32 NewGamePresses = 0;  // N twice starts a new game instead of continuing

private:
	struct FKeySet { FKey Up, Down, Left, Right, TurnL, TurnR; TArray<FKey> Jump, Use; };
	void MenuInput();
	// a map URL with options ("/Engine/Maps/Entry?listen?pbdmode=host") or a friend's address
	void Go(const FString& Url);
public:
	// the title menu's choices (also used by the -pbdplay, -pbdhost and -pbdjoin= test switches)
	void PlayHere(bool bNew);
	void Host(bool bNew);
	void Join(const FString& To) { Go(To); }
private:
	void ReadKeys(const FKeySet& K, APBDCat* Cat, float Dt);
	void ReadPad(APBDCat* Cat, float Dt);
};
