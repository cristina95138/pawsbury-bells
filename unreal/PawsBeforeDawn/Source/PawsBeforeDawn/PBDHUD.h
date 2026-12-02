// Draws each player's part of the screen: the title menu, the name of the area as a cat enters it,
// messages, and the host's address while waiting for a friend to join.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PBDHUD.generated.h"

class APBDGameState;
class APBDPlayerController;

UCLASS()
class APBDHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawTitle(const APBDPlayerController* PC, float S);
	void Centred(const FString& Text, float Y, float Scale, const FLinearColor& Col, bool bPanel);
	int32 LastZone = -1;
	double ZoneShownAt = -100;
	FString SaveInfo;
	bool bSaveChecked = false;
};
