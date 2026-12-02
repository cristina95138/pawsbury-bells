// Runs on the computer that hosts the game (or the only computer, in split screen).
// The map is always the engine's empty Entry map; options on its URL choose what happens:
//   (none)            the title screen
//   ?pbdmode=local    two players on this computer, split screen
//   ?pbdmode=host     host an online game (with ?listen); the friend joins as Daydream
//   ?pbdnew           start a new game instead of continuing the saved one
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "PBDGameState.h"
#include "PBDGameMode.generated.h"

class APBDCat;

UCLASS()
class APBDGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APBDGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	// the cats are already in the world, so players take one over instead of spawning a pawn
	virtual void RestartPlayer(AController* NewPlayer) override {}

	APBDCat* Cat(int32 I) const { return Cats.IsValidIndex(I) ? Cats[I].Get() : nullptr; }
	void SaveNow();

private:
	APBDGameState* GS() const { return GetGameState<APBDGameState>(); }
	void TakeCat(APlayerController* PC);
	void ShowTitleView(APlayerController* PC);
	void Restore(const FPBDProgress& P);
	void TestHooks();

	UPROPERTY() TArray<TObjectPtr<APBDCat>> Cats;
	UPROPERTY() TObjectPtr<AActor> TitleCamera;
	EPBDMode Mode = EPBDMode::Title;
	bool bNewGame = false;
	float PlaySeconds = 0;
	double StartedAt = 0;
	FTimerHandle AutosaveTimer;
};
