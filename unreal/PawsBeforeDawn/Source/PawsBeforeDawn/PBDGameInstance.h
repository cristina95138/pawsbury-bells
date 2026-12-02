// Lives for the whole session, across map loads: remembers why an online game ended, so the
// title screen can say so.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/EngineBaseTypes.h"
#include "PBDGameInstance.generated.h"

UCLASS()
class UPBDGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	FString Notice;

private:
	void OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error);
	void OnTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error);
};
