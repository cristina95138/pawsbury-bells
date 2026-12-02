// Shared by every computer in a game. Each computer loads the level and builds the village itself
// (the same map file is on both), so only the cats, the crates and the story's progress travel
// over the network. The host changes the story; everyone else just shows it.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "PBDLevel.h"
#include "PBDSave.h"
#include "PBDGameState.generated.h"

class APBDWorld;

UENUM()
enum class EPBDMode : uint8
{
	Title,  // the title screen
	Local,  // two players on this computer, split screen
	Online, // one player here, one on another computer
};

UCLASS()
class APBDGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// loads level.json and builds the village, once; false if the level could not be loaded
	bool EnsureLevel();
	bool LevelReady() const { return bBuilt; }

	// --- called on the host; everyone sees the result ---
	void Toast(const FString& Msg);
	void QuestPopup(const FString& Head, const FString& Text);
	void Burst(const FVector& At, const FLinearColor& Col, int32 Count);
	void ChangeTile(int32 X, int32 Y, TCHAR C);

	// --- the story so far (chapter 1) ---
	bool Taken(int32 Item) const { return TakenItems.IsValidIndex(Item) && TakenItems[Item] != 0; }
	bool HasQuest(const FString& Q) const { return Quests.Contains(Q) || QuestsDone.Contains(Q); }
	bool TowerDoorOpen() const;
	bool InDialog() const { return DialogNpc >= 0; }
	const TArray<FString>& DialogLines() const;
	// the next goal, and where it is (in tiles)
	FString Objective(FVector2D& Where) const;
	// fish there are to find in the chapters ported so far
	int32 FishTotal() const;
	// items that belong to the chapters ported so far
	bool ItemInPlay(int32 Item) const;

	// --- chapter 2, the night at the Old Keep ---
	// 0 by day, 1 at night (fading in while the bell's magic plays)
	float NightAmount() const;
	// the bell's magic: the cats float up while night falls (everyone stands still)
	bool InCine() const { return bChapter1Done && NightStartAt < 0; }
	// seconds since night fell, which sets where the watchdogs and rafts are
	float NightTime() const { return NightStartAt >= 0 ? GetServerWorldTimeSeconds() - NightStartAt : 0.f; }
	bool PadlockOpen() const;

	// --- chapter 1's side challenges ---
	float Needle() const; // the crank gauge's needle, 0 to 1
	UPROPERTY(Replicated) float HoistH = 0;        // the hoist platform's height, in tiles
	UPROPERTY(Replicated) float CrankSpin = 0;
	UPROPERTY(Replicated) bool bLoftDone = false;
	UPROPERTY(Replicated) bool bRaceOn = false;
	UPROPERTY(Replicated) bool bRaceDone = false;
	UPROPERTY(Replicated) float RaceGoAt = -100;   // server time the race starts (after the countdown)
	UPROPERTY(Replicated) float RaceEndAt = -100;
	UPROPERTY(Replicated) int32 RaceWinner = -1;
	UPROPERTY(Replicated) TArray<int32> RaceProg;  // rings each cat has touched
	bool InRaceCountdown() const { return bRaceOn && GetServerWorldTimeSeconds() < RaceGoAt; }

	// --- chapter 3, the Moonlight Festival ---
	UPROPERTY(Replicated) bool bChapter3Started = false;
	UPROPERTY(Replicated) float MillP = 0;              // the windmill: 0 still, 1 turning
	UPROPERTY(Replicated) uint8 LanternState = 0;       // 0 locked in the mill, 1 on the gallery, 2 carried, 3 on the beacon
	UPROPERTY(Replicated) float FestivalAt = -100;      // server time the festival began
	UPROPERTY(Replicated) bool bChapter3Done = false;
	UPROPERTY(Replicated) TArray<float> SeesawKickAt;  // server time each seesaw was last landed on

	UPROPERTY(Replicated) int32 Pieces = 0;
	UPROPERTY(Replicated) int32 Fish = 0;
	UPROPERTY(Replicated) TArray<uint8> TakenItems;
	UPROPERTY(Replicated) TArray<FString> Quests;
	UPROPERTY(Replicated) TArray<FString> QuestsDone;
	UPROPERTY(Replicated) TArray<int32> Talked;
	UPROPERTY(Replicated) bool bBasket = false;
	UPROPERTY(Replicated) bool bLeversDone = false;
	UPROPERTY(Replicated) bool bChapter1Done = false;
	UPROPERTY(Replicated) TArray<float> LeverPulledAt;   // server time each lever was last pulled
	UPROPERTY(Replicated) uint8 GatesOpen = 0;           // bit per gate colour: A, B, C, D
	UPROPERTY(Replicated) int32 DialogNpc = -1;
	UPROPERTY(Replicated) int32 DialogVariant = 0;
	UPROPERTY(Replicated) int32 DialogLine = 0;
	UPROPERTY(Replicated) float BellRungAt = -100;       // server time the bell rang (chapter 1's ending)
	UPROPERTY(Replicated) float NightStartAt = -1;       // server time night fell (chapter 2 begins)
	UPROPERTY(Replicated) uint8 GuardsSeeing = 0;        // bit per watchdog that can see a cat
	UPROPERTY(Replicated) bool bChapter2Done = false;
	UPROPERTY(Replicated) float Chapter2DoneAt = -100;
	// every tile the story has changed (opened doors, bridges), as (x, y, new tile)
	UPROPERTY(ReplicatedUsing = OnRep_Tiles) TArray<FIntVector> TileChanges;

	FPBDLevel Level;
	FString LoadError, ToastMsg, PopupHead, PopupText;
	double ToastUntil = 0, PopupUntil = 0;

	UPROPERTY() TObjectPtr<APBDWorld> World;
	UPROPERTY(Replicated) EPBDMode Mode = EPBDMode::Title;
	// the host's address, shown on the host's screen while waiting for a friend
	UPROPERTY() FString HostAddress;
	// the latest progress; the host sends it to the friend's computer, which keeps its own copy
	UPROPERTY(ReplicatedUsing = OnRep_Progress) FPBDProgress Progress;

private:
	UFUNCTION() void OnRep_Progress();
	UFUNCTION() void OnRep_Tiles();
	void ApplyTiles();
	UFUNCTION(NetMulticast, Reliable) void MulticastToast(const FString& Msg);
	UFUNCTION(NetMulticast, Reliable) void MulticastPopup(const FString& Head, const FString& Text);
	UFUNCTION(NetMulticast, Unreliable) void MulticastBurst(FVector At, FLinearColor Col, int32 Count);
	bool bBuilt = false, bTried = false;
	int32 TilesApplied = 0;
};
