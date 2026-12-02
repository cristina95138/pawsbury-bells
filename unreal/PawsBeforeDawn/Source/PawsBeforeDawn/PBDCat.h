// Sunshine (id 0: small, fits through cat-flaps) and Daydream (id 1: big and strong, pushes crates).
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
	void PressReset();
	// mouse look: turn, tilt and zoom the camera
	void Look(float DYaw, float DPitch, float DZoom);
	// launch the cat into the air (a seesaw): on the host, and on the computer of whoever plays it
	void Launch(const FVector& Velocity);

	// 0 = Sunshine, 1 = Daydream; set by the host and sent to the other computer, which builds the cat from it
	UPROPERTY(Replicated) int32 Id = 0;
	// what the cat is carrying: "", "key", "basket" or "gkey" (a giant key)
	UPROPERTY(Replicated) FString Carry;
	// running in a treadwheel (set by whoever controls the cat, sent to the host)
	UPROPERTY(Replicated) bool bOnWheel = false;
	bool bToldFull = false;
	float TestWalk = 0; // seconds left of walking forward on its own (test hook)
	float CamYaw = 0, CamPitch = -26, CamDist = 345;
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
	// the cat on high ground reaches down and pulls its partner up; false if it can't
	bool TryPullUp();
	// whether a pull-up would work right now: who is on top, who would be lifted, and onto which tile
	bool CanPullUp(const APBDCat*& OutUp, const APBDCat*& OutLow, FIntPoint& OutTile) const;

private:
	void BuildModel();
	void ShowCarry();
	void TrackSafeSpot();
	bool InDialog() const;
	bool InCine() const;
	// on the friend's computer: build the cat once the level has loaded there
	void TrySetupFromGameState();
	UFUNCTION(Server, Reliable) void ServerUse();
	UFUNCTION(Server, Reliable) void ServerReset();
	UFUNCTION(Server, Reliable) void ServerSetWheel(bool bOn);
	UFUNCTION(Client, Reliable) void ClientLaunch(FVector Velocity);
	double WheelSeenAt = -10;
	bool bSetUp = false;

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Model;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UBoxComponent> Back;
	UPROPERTY(VisibleAnywhere) TObjectPtr<USpringArmComponent> Arm;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TObjectPtr<APBDWorld> World;
	UPROPERTY() TObjectPtr<USceneComponent> CarryRoot;
	UPROPERTY() TObjectPtr<USceneComponent> Head;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> TailJoints;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Legs;

	FString ShownCarry;
	FIntPoint SafeTile = FIntPoint(-1, -1);
	float Spin = 0, SafeZ = 0, Stick = 0, JumpBuffer = 0, TailT = 0, WalkT = 0, BaseWalkSpeed = 340;
};
