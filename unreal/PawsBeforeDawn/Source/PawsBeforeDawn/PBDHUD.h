// Draws each player's part of the screen: the title menu; in the game the area names, bell pieces
// and fish, what the cat carries, the next goal (with a star over it), villagers' names, the
// conversation box, quest pop-ups and messages; and the host's address while waiting for a friend.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PBDHUD.generated.h"

class APBDCat;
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
	void DrawDialog(const APBDGameState* GS, float S);
	void DrawWorldLabels(const APBDGameState* GS, const APBDCat* Cat, float S);
	void Centred(const FString& Text, float Y, float Scale, const FLinearColor& Col, bool bPanel);
	void Panel(float X, float Y, float W, float H, float Alpha = 0.6f);
	// wraps Text into lines no wider than Width
	TArray<FString> Wrap(const FString& Text, float Width, float Scale) const;
	int32 LastZone = -1;
	double ZoneShownAt = -100;
	FString SaveInfo;
	bool bSaveChecked = false;
};
