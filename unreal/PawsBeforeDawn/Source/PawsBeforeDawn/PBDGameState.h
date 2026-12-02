// Shared by every computer in a game. Each computer loads the level and builds the village itself
// (the same map file is on both), so only the cats and the game's progress travel over the network.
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

	// a message on everyone's screen (call on the host)
	void Toast(const FString& Msg);

	FPBDLevel Level;
	FString LoadError, ToastMsg;
	double ToastUntil = 0;

	UPROPERTY() TObjectPtr<APBDWorld> World;
	UPROPERTY(Replicated) EPBDMode Mode = EPBDMode::Title;
	// the host's address, shown on the host's screen while waiting for a friend
	UPROPERTY() FString HostAddress;
	// the latest progress; the host sends it to the friend's computer, which keeps its own copy
	UPROPERTY(ReplicatedUsing = OnRep_Progress) FPBDProgress Progress;

private:
	UFUNCTION() void OnRep_Progress();
	UFUNCTION(NetMulticast, Reliable) void MulticastToast(const FString& Msg);
	bool bBuilt = false, bTried = false;
};
