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
	// more is added here as chapters are ported: bell pieces, fish, quests, opened gates...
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
