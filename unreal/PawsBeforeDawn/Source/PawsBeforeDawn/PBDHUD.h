// Draws each player's part of the screen in one clean style: crisp Roboto text with a soft shadow,
// on dark cards with a gold accent.
//   top left      bell pieces and fish          top centre    the area's name, quest pop-ups
//   centre        messages, chapter endings     bottom left   the next goal
//   bottom right  the cat's name and what it carries
//   bottom        the conversation card (hides the rest while a villager talks)
// Plus the title menu, villagers' name tags, a marker over the next goal and the watch's "!".
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "PBDHUD.generated.h"

class APBDCat;
class APBDGameState;
class APBDPlayerController;
class UFont;

UCLASS()
class APBDHUD : public AHUD
{
	GENERATED_BODY()

public:
	APBDHUD();
	virtual void DrawHUD() override;

private:
	enum class EAlign : uint8 { Left, Centre, Right };
	// text at a size in points (already scaled for the screen)
	void Txt(const FString& Text, float X, float Y, float Size, const FLinearColor& Col, bool bBold = false, EAlign Align = EAlign::Left);
	FVector2D Measure(const FString& Text, float Size, bool bBold = false) const;
	TArray<FString> Wrap(const FString& Text, float Width, float Size, bool bBold = false) const;
	// a dark card with a soft shadow and, optionally, a gold bar down its left edge
	void Card(float X, float Y, float W, float H, float Alpha = 0.78f, bool bAccent = true);

	void DrawTitle(const APBDPlayerController* PC);
	void DrawDialog(const APBDGameState* GS);
	void DrawWorldLabels(const APBDGameState* GS, const APBDCat* Cat);
	void DrawEnding(const FString& Head, const FString& Line, float Since);

	UPROPERTY() TObjectPtr<UFont> Roboto;
	float S = 1; // screen scale: 1 at 720 pixels tall
	int32 LastZone = -1;
	double ZoneShownAt = -100;
	FString SaveInfo;
	bool bSaveChecked = false;
};
