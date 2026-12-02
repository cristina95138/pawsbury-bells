// Loads the shared level, builds the village, spawns Sunshine and Daydream and adds the
// second local player, so the screen splits in two.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PBDLevel.h"
#include "PBDGameMode.generated.h"

class APBDCat;
class APBDWorld;

UCLASS()
class APBDGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APBDGameMode();
	virtual void BeginPlay() override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	// the cats are already in the world, so players take one over instead of spawning a pawn
	virtual void RestartPlayer(AController* NewPlayer) override {}

	void Toast(const FString& Msg);
	APBDCat* Cat(int32 I) const { return Cats.IsValidIndex(I) ? Cats[I].Get() : nullptr; }

	FPBDLevel Level;
	FString LoadError, ToastMsg;
	double ToastUntil = 0;

private:
	void TakeCat(APlayerController* PC);
	void TestHooks();

	UPROPERTY() TArray<TObjectPtr<APBDCat>> Cats;
	UPROPERTY() TObjectPtr<APBDWorld> World;
	int32 NextPlayer = 0;
};
