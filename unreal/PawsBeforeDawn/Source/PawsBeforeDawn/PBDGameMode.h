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

// the autopilot's plan for one cat (PBDAutopilot.cpp)
struct FAutoCat
{
	TArray<FVector2D> Path, Full;
	FVector2D HoldAt = FVector2D::ZeroVector;
	FVector LastPos = FVector::ZeroVector;
	float Best = 1e9f, ProgressAt = 0, LeapAt = 0; // LeapAt: jump when this close to the end (tiles), for a run-up
	bool bHold = false, bRetry = false;
};
struct FAutopilot
{
	TArray<FString> Lines;
	int32 Step = 0, Caught = 0;
	float StepStart = 0, LastPress = 0, CaughtAt = -10;
	bool bOn = false, bPressed = false, bLogged = false;
	bool Pressed = false;
	FAutoCat Cat[2];
};

UCLASS()
class APBDGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	APBDGameMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	// the cats are already in the world, so players take one over instead of spawning a pawn
	virtual void RestartPlayer(AController* NewPlayer) override {}

	APBDCat* Cat(int32 I) const { return Cats.IsValidIndex(I) ? Cats[I].Get() : nullptr; }
	void SaveNow();

	// the story (PBDStory.cpp)
	void Interact(APBDCat* C);
	void ResetCrates(APBDCat* C);
	// a cat landed (on the host): seesaws launch the other cat (PBDWood.cpp)
	void OnCatLanded(APBDCat* C, float FallSpeed);

private:
	APBDGameState* GS() const { return GetGameState<APBDGameState>(); }
	void TakeCat(APlayerController* PC);
	void ShowTitleView(APlayerController* PC);
	void Restore(const FPBDProgress& P);
	void TestHooks();
	void SpawnCrates(const TArray<FIntPoint>& Tiles, const TArray<FIntPoint>& Homes);
	void StoryTick(float Dt);
	void PickUp(APBDCat* C, int32 Item);
	void CompleteQuest(const FString& Quest);
	bool QuestDone(const FString& Kind) const;
	bool IsQuestPorted(const FString& Quest) const;
	TArray<FIntPoint> LeverTiles() const;
	void PullLever(int32 Index);
	bool WhenTrue(const FString& When, const TMap<FString, int32>& State) const;
	void OpenDialog(int32 Index, APBDCat* C);
	void AdvanceDialog();
	// chapter 2 (PBDNight.cpp)
	void NightTick(float Dt);
	bool CanSee(const FVector2D& Guard, float Yaw, const APBDCat* C) const;
	bool TryPadlock(APBDCat* C);
	void FinishChapter2();
	// chapter 3 (PBDWood.cpp)
	void StartChapter3();
	// chapter 1's side challenges (PBDChallenges.cpp)
	bool TryCrank(APBDCat* C);
	void ChallengeTick(float Dt);
	void StartRace();
	// the autopilot (PBDAutopilot.cpp)
	void LoadAutopilot(const FString& File);
	void AutoTick(float Dt);
	float AutoValue(const FString& Name) const;
	bool AutoCond(const FString& Cond) const;
	void AutoFinish(bool bPass, const FString& Why);
	FAutopilot Auto;
	void WoodTick(float Dt);

	UPROPERTY() TArray<TObjectPtr<APBDCat>> Cats;
	UPROPERTY() TObjectPtr<AActor> TitleCamera;
	EPBDMode Mode = EPBDMode::Title;
	bool bNewGame = false;
	float PlaySeconds = 0;
	double StartedAt = 0;
	FTimerHandle AutosaveTimer;
	TMap<int32, float> PushTime, BumpTime, HintUntil;
	bool bDaisWarned = false;
	float CaughtT = 0, TimerT = 0, HoistV = 0;
	bool bToldWheel = false;
	TSet<int32> ToldLaunch, ToldSeesaw;
	float LockTurnedAt[2] = { -99, -99 };
};
