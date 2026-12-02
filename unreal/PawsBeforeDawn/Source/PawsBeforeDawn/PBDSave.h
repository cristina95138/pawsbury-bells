// Saved progress. Kept on each computer in Saved/SaveGames/PawsBeforeDawn.sav; in an online game
// both players keep a copy, so either can continue (or host) later.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PBDSave.generated.h"

USTRUCT()
struct FPBDProgress
{
	GENERATED_BODY()

	UPROPERTY() bool bValid = false;
	UPROPERTY() int32 Version = 1;
	// where each cat is standing, and which way its camera faces
	UPROPERTY() TArray<FVector> CatPos;
	UPROPERTY() TArray<float> CamYaw;
	UPROPERTY() float PlaySeconds = 0;
	UPROPERTY() FDateTime SavedAt;
	// chapter 1
	UPROPERTY() int32 Pieces = 0;
	UPROPERTY() int32 Fish = 0;
	UPROPERTY() TArray<uint8> TakenItems;
	UPROPERTY() TArray<FString> Quests;
	UPROPERTY() TArray<FString> QuestsDone;
	UPROPERTY() TArray<int32> Talked;
	UPROPERTY() bool bBasket = false;
	UPROPERTY() bool bLeversDone = false;
	UPROPERTY() bool bChapter1Done = false;
	UPROPERTY() TArray<FIntVector> TileChanges;
	UPROPERTY() TArray<FIntPoint> CrateTiles;
	UPROPERTY() TArray<FIntPoint> CrateHomes;
	UPROPERTY() TArray<FString> Carry;
	// chapter 2
	UPROPERTY() bool bNight = false;
	UPROPERTY() bool bChapter2Done = false;
	// chapter 3
	UPROPERTY() bool bChapter3Started = false;
	UPROPERTY() bool bMillDone = false;
	UPROPERTY() uint8 LanternState = 0;
	UPROPERTY() bool bChapter3Done = false;
	// chapter 1's side challenges
	UPROPERTY() bool bRaceDone = false;
	UPROPERTY() bool bLoftDone = false;
};

UCLASS()
class UPBDSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() FPBDProgress Progress;
};

namespace PBDSave
{
	bool Exists();
	bool Read(FPBDProgress& Out);
	void Write(const FPBDProgress& P);
	// e.g. "saved 5 minutes ago, 12 minutes played"
	FString Describe();
}
