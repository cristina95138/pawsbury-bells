// Draws each player's half of the screen: the name of the area as a cat enters it, and messages.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PBDHUD.generated.h"

UCLASS()
class APBDHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void Centred(const FString& Text, float Y, float Scale, const FLinearColor& Col, bool bPanel);
	int32 LastZone = -1;
	double ZoneShownAt = -100;
};
