// Builds the village from the shared tile map: one instanced mesh batch per shape and colour,
// plus the sky, sun and fog.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PBDLevel.h"
#include "PBDWorld.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UMaterialInterface;

UENUM()
enum class EPBDCollide : uint8
{
	None,       // decoration only
	Solid,      // blocks both cats; cats can stand on top
	Hidden,     // invisible but solid (the space around a tree trunk, the edge of the water)
	BigCatOnly, // blocks Daydream but lets little Sunshine through (cat-flaps)
};

UCLASS()
class APBDWorld : public AActor
{
	GENERATED_BODY()

public:
	APBDWorld();
	void Build(const FPBDLevel& L);

	// a material instance in a flat colour, shared by everything of that colour
	UMaterialInstanceDynamic* Paint(const FLinearColor& Col);
	UStaticMesh* CubeMesh() const { return Cube; }
	UStaticMesh* SphereMesh() const { return Sphere; }
	UStaticMesh* ConeMesh() const { return Cone; }
	UStaticMesh* CylinderMesh() const { return Cylinder; }

private:
	void BuildSky(const FPBDLevel& L);
	void BuildTile(const FPBDLevel& L, int32 X, int32 Y);
	// an axis-aligned box from Min to Max, in Unreal units
	void Box(const FVector& Min, const FVector& Max, const FLinearColor& Col, EPBDCollide C = EPBDCollide::Solid);
	// a box covering a whole tile from height Z0 to Z1 (Unreal units)
	void TileBox(int32 X, int32 Y, float Z0, float Z1, const FLinearColor& Col, EPBDCollide C = EPBDCollide::Solid);
	// any basic shape: Size is its full size in Unreal units
	void Shape(UStaticMesh* Mesh, const FVector& Centre, const FVector& Size, const FLinearColor& Col, EPBDCollide C = EPBDCollide::None, const FRotator& Rot = FRotator::ZeroRotator);
	UInstancedStaticMeshComponent* Batch(UStaticMesh* Mesh, const FLinearColor& Col, EPBDCollide C);
	void Tree(int32 X, int32 Y, bool bSnowy);
	void House(int32 X, int32 Y);

	UPROPERTY() TMap<FString, TObjectPtr<UInstancedStaticMeshComponent>> Batches;
	UPROPERTY() TMap<uint32, TObjectPtr<UMaterialInstanceDynamic>> Paints;
	UPROPERTY() TObjectPtr<UStaticMesh> Cube;
	UPROPERTY() TObjectPtr<UStaticMesh> Sphere;
	UPROPERTY() TObjectPtr<UStaticMesh> Cone;
	UPROPERTY() TObjectPtr<UStaticMesh> Cylinder;
	UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
};
