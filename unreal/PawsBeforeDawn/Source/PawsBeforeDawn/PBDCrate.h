// A wooden crate Daydream can push one tile at a time. Pushed into the brook, it sinks and
// becomes a little bridge. The host moves crates; their position is sent to the other computer.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PBDCrate.generated.h"

class UBoxComponent;

UCLASS()
class APBDCrate : public AActor
{
	GENERATED_BODY()

public:
	APBDCrate();
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;

	// on the host: try to push one tile; false if something is in the way
	bool Push(int32 DX, int32 DY);
	// on the host: back to where the crate started
	void SendHome();
	bool Moving() const { return MoveT < 1; }

	FIntPoint Tile, From, Home;

private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Body;
	float MoveT = 1;
	bool bSink = false, bBuilt = false;
};
