// Sunshine (id 0: small, fits through cat-flaps) and Daydream (id 1: big and strong).
// Each cat has its own camera; with two local players the screen splits in two.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "PBDLevel.h"
#include "PBDCat.generated.h"

class UBoxComponent;
class UCameraComponent;
class USpringArmComponent;
class APBDWorld;

UCLASS()
class APBDCat : public ACharacter
{
	GENERATED_BODY()

public:
	APBDCat();
	// called right after spawning, before the cat is placed
	void Setup(int32 InId, const FPBDLevel& InLevel, APBDWorld* World);
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Landed(const FHitResult& Hit) override;

	// input, already turned into this cat's camera space by the controller
	void Drive(const FVector2D& Stick, float CamTurn, float CamZoom, float Dt);
	void PressJump();
	void PressUse();

	// 0 = Sunshine, 1 = Daydream; set by the host and sent to the other computer, which builds the cat from it
	UPROPERTY(Replicated) int32 Id = 0;
	float TestWalk = 0; // seconds left of walking forward on its own (test hook)
	float CamYaw = 0, CamPitch = -22, CamDist = 345;
	APBDCat* Partner = nullptr;
	const FPBDLevel* Level = nullptr;

	FIntPoint Tile() const { return FPBDLevel::TileOf(GetActorLocation()); }
	float FeetZ() const;
	FString CatName() const { return Level ? Level->Cats[Id].Name : FString(); }
	bool OnPartnersBack() const;
	// where the cat last stood safely (for saving), or where it is now
	FVector SafeSpot() const;
	// puts the cat on a tile, standing at height SurfaceZ (Unreal units)
	void PlaceOn(const FIntPoint& T, float SurfaceZ);

private:
	void BuildModel(APBDWorld* World);
	void TrackSafeSpot();
	bool TryPullUp();
	// on the friend's computer: build the cat once the level has loaded there
	void TrySetupFromGameState();
	UFUNCTION(Server, Reliable) void ServerUse();
	bool bSetUp = false;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Model;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Back;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> TailJoints;

	FIntPoint SafeTile = FIntPoint(-1, -1);
	float SafeZ = 0, Stick = 0, JumpBuffer = 0, TailT = 0, BaseWalkSpeed = 340;
};
