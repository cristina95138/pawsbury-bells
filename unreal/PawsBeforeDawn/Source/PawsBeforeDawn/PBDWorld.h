// Builds the village from the shared tile map: instanced meshes for everything that never changes,
// single components for tiles the story changes (doors, gates, the brook), and the things that move:
// collectibles, villagers, levers, the bell and sparkles. Also the sky, sun, clouds and fog.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PBDLevel.h"
#include "PBDWorld.generated.h"

class APBDGameState;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class UStaticMesh;
class UDirectionalLightComponent;
class USkyLightComponent;
class UExponentialHeightFogComponent;
class UPointLightComponent;
class USpotLightComponent;

UENUM()
enum class EPBDCollide : uint8
{
	None,       // decoration only
	Solid,      // blocks both cats; cats can stand on top
	Hidden,     // invisible but solid (the space around a tree trunk, the edge of the water)
	BigCatOnly, // blocks Daydream but lets little Sunshine through (cat-flaps)
};

// how a surface looks: colour, plus how much it varies, how glossy it is and whether it glows
struct FPBDPaint
{
	FLinearColor Col = FLinearColor::White;
	float Variation = 0.08f, NoiseScale = 0.02f, Roughness = 0.85f, Emissive = 0.f, Pattern = 0.f, PatternScale = 0.03f;
	// the same paint with stones showing: Amount 0 to 1, Scale bigger for smaller stones
	FPBDPaint Stones(float Amount, float Scale) const { FPBDPaint P = *this; P.Pattern = Amount; P.PatternScale = Scale; return P; }
	FPBDPaint() {}
	FPBDPaint(const FLinearColor& C, float Var = 0.08f, float Scale = 0.02f, float Rough = 0.85f, float Glow = 0.f)
		: Col(C), Variation(Var), NoiseScale(Scale), Roughness(Rough), Emissive(Glow) {}
	FPBDPaint(const TCHAR* Hex, float Var = 0.08f, float Scale = 0.02f, float Rough = 0.85f, float Glow = 0.f)
		: Col(FPBDLevel::Hex(Hex)), Variation(Var), NoiseScale(Scale), Roughness(Rough), Emissive(Glow) {}
};

UCLASS()
class APBDWorld : public AActor
{
	GENERATED_BODY()

public:
	APBDWorld();
	virtual void Tick(float Dt) override;
	void Build(const FPBDLevel& L, APBDGameState* InGS);
	// rebuilds one tile after the story changed it (a door opened, a crate filled the brook)
	void RebuildTile(const FPBDLevel& L, int32 X, int32 Y);
	// a puff of sparkles
	void Burst(const FVector& At, const FLinearColor& Col, int32 Count);

	UMaterialInstanceDynamic* Paint(const FPBDPaint& P);
	UStaticMesh* CubeMesh() const { return Cube; }
	UStaticMesh* SphereMesh() const { return Sphere; }
	UStaticMesh* ConeMesh() const { return Cone; }
	UStaticMesh* CylinderMesh() const { return Cylinder; }
	// a single mesh part on Parent (used for cats, villagers, crates and carried items)
	UStaticMeshComponent* Part(AActor* InOwner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& At, const FVector& Size, const FPBDPaint& P, const FRotator& Rot = FRotator::ZeroRotator);
	// the model of a collectible (bell piece, fish, key, basket), about 30 units across, on Parent
	void ItemModel(AActor* InOwner, USceneComponent* Parent, const FString& Kind);

private:
	void BuildSky(const FPBDLevel& L);
	void BuildTile(const FPBDLevel& L, int32 X, int32 Y);
	void BuildNpc(const FPBDLevel& L, int32 Index);
	void BuildNight(const FPBDLevel& L);
	void NightTick(float Dt);
	void BuildWood(const FPBDLevel& L);
	void WoodTick(float Dt);
	void BuildChallenges(const FPBDLevel& L);
	void ChallengeTick(float Dt);
	void Box(const FVector& Min, const FVector& Max, const FPBDPaint& P, EPBDCollide C = EPBDCollide::Solid);
	void TileBox(int32 X, int32 Y, float Z0, float Z1, const FPBDPaint& P, EPBDCollide C = EPBDCollide::Solid);
	void Shape(UStaticMesh* Mesh, const FVector& Centre, const FVector& Size, const FPBDPaint& P, EPBDCollide C = EPBDCollide::None, const FRotator& Rot = FRotator::ZeroRotator);
	UInstancedStaticMeshComponent* Batch(UStaticMesh* Mesh, const FPBDPaint& P, EPBDCollide C);
	static void SetCollision(UPrimitiveComponent* Comp, EPBDCollide C);
	void Tree(const FPBDLevel& L, int32 X, int32 Y, bool bSnowy);
	void House(const FPBDLevel& L, int32 X, int32 Y);
	void Fence(const FPBDLevel& L, int32 X, int32 Y);

	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Batches;
	UPROPERTY() TMap<FString, TObjectPtr<UMaterialInstanceDynamic>> Paints;
	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UStaticMesh> Cone;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
	UPROPERTY() TObjectPtr<APBDGameState> GS;

	// tiles the story can change are built from single components, so they can be rebuilt
	FIntPoint DynTile = FIntPoint(-1, -1);
	TMap<FIntPoint, TArray<TObjectPtr<UPrimitiveComponent>>> DynParts;

	struct FMover { TObjectPtr<USceneComponent> C; FVector Base; FRotator Rot; int32 Index = 0; };
	TArray<FMover> GateParts;   // Index: gate letter (0 = A)
	TArray<FMover> LeverHandles; // Index: lever number
	TArray<FMover> ItemRoots;    // Index: item number
	TArray<FMover> NpcRoots;     // Index: villager number
	FMover Bell;
	TArray<FMover> GuardRoots;  // the night watch
	TArray<TObjectPtr<USpotLightComponent>> GuardLights;
	TArray<FMover> Rafts;       // Index: raft number
	UPROPERTY() TObjectPtr<UDirectionalLightComponent> Sun;
	UPROPERTY() TObjectPtr<USkyLightComponent> SkyLight;
	UPROPERTY() TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY() TObjectPtr<class UPostProcessComponent> Post;
	float ShownNight = -1;
	// chapter 3 and the night sky (PBDWorldWood.cpp)
	FMover Sails, GalleryLantern, Hoist;
	TArray<FMover> RaceRings;
	TArray<FMover> Wheels, Seesaws;
	TArray<FIntPoint> WheelTiles;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BeaconFire;
	UPROPERTY() TObjectPtr<UPointLightComponent> BeaconLight;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> MoonPart;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Stars;
	TArray<FIntPoint> Levers;
	float GateAnim[4] = { 0, 0, 0, 0 };

	struct FSpark { TObjectPtr<UStaticMeshComponent> C; FVector Vel; float Life = 0, Max = 1, Size = 1; };
	TArray<FSpark> Sparks, Fireflies, SkyLanterns;
	double Clock = 0;
};
