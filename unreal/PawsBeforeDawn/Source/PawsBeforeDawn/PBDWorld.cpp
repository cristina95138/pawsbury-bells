#include "PBDWorld.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// colours from the web version
	const FLinearColor Grass = FPBDLevel::Hex(TEXT("#7bab58"));
	const FLinearColor Meadow = FPBDLevel::Hex(TEXT("#6c9650"));
	const FLinearColor Cobble = FPBDLevel::Hex(TEXT("#c9b79c"));
	const FLinearColor Snow = FPBDLevel::Hex(TEXT("#eef3f8"));
	const FLinearColor Ice = FPBDLevel::Hex(TEXT("#cfe8f5"));
	const FLinearColor Water = FPBDLevel::Hex(TEXT("#5aa6d6"));
	const FLinearColor Stone[3] = { FPBDLevel::Hex(TEXT("#b9a98d")), FPBDLevel::Hex(TEXT("#ae9e82")), FPBDLevel::Hex(TEXT("#c2b398")) };
	const FLinearColor Tower = FPBDLevel::Hex(TEXT("#a89c8a"));
	const FLinearColor Ledge = FPBDLevel::Hex(TEXT("#9d9488"));
	const FLinearColor Wood = FPBDLevel::Hex(TEXT("#8b6a45"));
	const FLinearColor DarkWood = FPBDLevel::Hex(TEXT("#6e4a2a"));
	const FLinearColor Plaster = FPBDLevel::Hex(TEXT("#efe2c4"));
	const FLinearColor Roof = FPBDLevel::Hex(TEXT("#c8643c"));
	const FLinearColor Iron = FPBDLevel::Hex(TEXT("#55555e"));
	const FLinearColor Brass = FPBDLevel::Hex(TEXT("#d9a520"));
	const FLinearColor Brick = FPBDLevel::Hex(TEXT("#9a4a35"));
	const FLinearColor Moss = FPBDLevel::Hex(TEXT("#7d8c6a"));
	const FLinearColor Abyss = FPBDLevel::Hex(TEXT("#0e0b14"));
	const FLinearColor Leaves[4] = { FPBDLevel::Hex(TEXT("#4f8a45")), FPBDLevel::Hex(TEXT("#c98a3a")), FPBDLevel::Hex(TEXT("#62a052")), FPBDLevel::Hex(TEXT("#d9a145")) };
	const FLinearColor Pine[2] = { FPBDLevel::Hex(TEXT("#3f7a4a")), FPBDLevel::Hex(TEXT("#4a8a52")) };
	const FLinearColor Flowers[3] = { FPBDLevel::Hex(TEXT("#f7b2c4")), FPBDLevel::Hex(TEXT("#fff1a8")), FPBDLevel::Hex(TEXT("#c9b6f2")) };

	// the same tile hash as the web version, so trees and stones vary in the same places
	float Hash(int32 X, int32 Y)
	{
		uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return (float)(H ^ (H >> 16)) / 4294967295.f;
	}
	constexpr float T = PBD_TILE;
	constexpr float PitFloor = -260.f; // the alleys of Old Town, far below the rooftops
}

APBDWorld::APBDWorld()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeF(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeF(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatF(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeF.Object;
	Sphere = SphereF.Object;
	Cone = ConeF.Object;
	Cylinder = CylinderF.Object;
	BaseMaterial = MatF.Object;
}

UMaterialInstanceDynamic* APBDWorld::Paint(const FLinearColor& Col)
{
	const uint32 Key = Col.ToFColor(false).DWColor();
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = Paints.Find(Key)) return *Found;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	M->SetVectorParameterValue(TEXT("Color"), Col);
	Paints.Add(Key, M);
	return M;
}

UInstancedStaticMeshComponent* APBDWorld::Batch(UStaticMesh* Mesh, const FLinearColor& Col, EPBDCollide C)
{
	const FString Key = FString::Printf(TEXT("%s_%08x_%d"), *Mesh->GetName(), Col.ToFColor(false).DWColor(), (int32)C);
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = Batches.Find(Key)) return *Found;
	UInstancedStaticMeshComponent* B = NewObject<UInstancedStaticMeshComponent>(this, *Key);
	B->SetStaticMesh(Mesh);
	B->SetMaterial(0, Paint(Col));
	B->SetMobility(EComponentMobility::Static);
	switch (C)
	{
	case EPBDCollide::None:
		B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		break;
	case EPBDCollide::Solid:
	case EPBDCollide::Hidden:
		B->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		B->SetHiddenInGame(C == EPBDCollide::Hidden);
		B->SetCastShadow(C == EPBDCollide::Solid);
		break;
	case EPBDCollide::BigCatOnly:
		B->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		B->SetCollisionObjectType(ECC_WorldStatic);
		B->SetCollisionResponseToAllChannels(ECR_Ignore);
		B->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
		break;
	}
	B->SetupAttachment(RootComponent);
	B->RegisterComponent();
	Batches.Add(Key, B);
	return B;
}

void APBDWorld::Shape(UStaticMesh* Mesh, const FVector& Centre, const FVector& Size, const FLinearColor& Col, EPBDCollide C, const FRotator& Rot)
{
	// the engine's basic shapes are 100 units across, centred on their pivot
	Batch(Mesh, Col, C)->AddInstance(FTransform(Rot, Centre, Size / 100.f), true);
}

void APBDWorld::Box(const FVector& Min, const FVector& Max, const FLinearColor& Col, EPBDCollide C)
{
	Shape(Cube, (Min + Max) / 2, Max - Min, Col, C);
}

void APBDWorld::TileBox(int32 X, int32 Y, float Z0, float Z1, const FLinearColor& Col, EPBDCollide C)
{
	Box(FVector(X * T - T / 2, Y * T - T / 2, Z0), FVector(X * T + T / 2, Y * T + T / 2, Z1), Col, C);
}

void APBDWorld::Tree(int32 X, int32 Y, bool bSnowy)
{
	const float H = Hash(X, Y), S = 0.85f + H * 0.35f;
	const FVector P(X * T + (H - 0.5f) * 20, Y * T + (Hash(Y, X) - 0.5f) * 20, 0);
	Shape(Cylinder, P + FVector(0, 0, 30 * S), FVector(18, 18, 60) * S, DarkWood);
	if (H < 0.5f)
	{
		Shape(Cone, P + FVector(0, 0, 105 * S), FVector(95, 95, 110) * S, Pine[H < 0.25f ? 0 : 1]);
		if (bSnowy) Shape(Cone, P + FVector(0, 0, 140 * S), FVector(55, 55, 50) * S, Snow);
	}
	else
	{
		Shape(Sphere, P + FVector(0, 0, 100 * S), FVector(100, 100, 90) * S, Leaves[FMath::Min(3, (int32)(Hash(X + 7, Y) * 4))]);
		if (bSnowy) Shape(Sphere, P + FVector(0, 0, 130 * S), FVector(70, 70, 40) * S, Snow);
	}
	TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
}

void APBDWorld::House(int32 X, int32 Y)
{
	TileBox(X, Y, 0, 170, Plaster);
	Box(FVector(X * T - 55, Y * T - 55, 170), FVector(X * T + 55, Y * T + 55, 190), Roof, EPBDCollide::None);
	Box(FVector(X * T - 40, Y * T - 40, 190), FVector(X * T + 40, Y * T + 40, 215), Roof, EPBDCollide::None);
	if (Hash(X, Y) > 0.4f) Box(FVector(X * T - 18, Y * T + 49, 60), FVector(X * T + 18, Y * T + 52, 110), FLinearColor(1.f, 0.8f, 0.35f), EPBDCollide::None);
}

void APBDWorld::Build(const FPBDLevel& L)
{
	BuildSky(L);
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
			BuildTile(L, X, Y);

	// meadow all around the village, and a dark floor far below its pits
	const float M = 8000, X0 = -T / 2, X1 = L.W * T - T / 2, Y0 = -T / 2, Y1 = L.H * T - T / 2;
	Box(FVector(X0 - M, Y0 - M, -40), FVector(X1 + M, Y0, -20), Meadow);
	Box(FVector(X0 - M, Y1, -40), FVector(X1 + M, Y1 + M, -20), Meadow);
	Box(FVector(X0 - M, Y0, -40), FVector(X0, Y1, -20), Meadow);
	Box(FVector(X1, Y0, -40), FVector(X1 + M, Y1, -20), Meadow);
	Box(FVector(X0, Y0, -300), FVector(X1, Y1, -290), Abyss, EPBDCollide::None);
	// rolling hills on an oval ring, keeping the same gap from every edge of the map
	for (int32 I = 0; I < 18; I++)
	{
		const float A = I / 18.f * 2 * PI + Hash(I, 1) * 0.3f, R = Hash(I, 2) * 18;
		const FVector C((L.W / 2.f + FMath::Cos(A) * (L.W / 2.f + 10 + R)) * T, (L.H / 2.f + FMath::Sin(A) * (L.H / 2.f + 24 + R)) * T, -150);
		Shape(Sphere, C, FVector(28 + Hash(I, 3) * 16, 28 + Hash(I, 5) * 16, 8 + Hash(I, 4) * 10) * T, Meadow);
	}
}

void APBDWorld::BuildTile(const FPBDLevel& L, int32 X, int32 Y)
{
	const TCHAR C = L.At(X, Y);
	const int32 Zone = L.ZoneAt(X, Y);
	const bool bSnowy = Zone == 11;
	const float H = Hash(X, Y);
	const FVector P(X * T, Y * T, 0);
	const float SurfH = L.SurfaceOf(C) * T;
	const bool bPit = C == TEXT('x') || C == TEXT('e');
	const bool bBeam = C == TEXT('-') || C == TEXT(':');
	const bool bRoof = C >= TEXT('3') && C <= TEXT('7');

	// the ground
	if (!bPit && !bBeam && !bRoof && C != TEXT('~'))
	{
		const bool bCobble = C == TEXT(',') || Y <= 13 || FString(TEXT("oYZ+/ABCabc>^")).Contains(FString(1, &C));
		TileBox(X, Y, -20, 0, bSnowy ? (C == TEXT('z') ? Ice : Snow) : bCobble ? Cobble : Grass);
	}
	if (bPit && Zone == 12) TileBox(X, Y, PitFloor - 20, PitFloor, Cobble);

	switch (C)
	{
	// --- things to stand on ---
	case TEXT('^'): TileBox(X, Y, 0, SurfH, Ledge); break;
	case TEXT('i'): TileBox(X, Y, 0, SurfH, Moss); Shape(Sphere, P + FVector(20, -15, SurfH), FVector(50, 40, 20), Pine[1]); break;
	case TEXT('n'): Shape(Cylinder, P + FVector(0, 0, SurfH / 2), FVector(80, 80, SurfH), Wood, EPBDCollide::Solid);
		Shape(Cylinder, P + FVector(0, 0, SurfH * 0.75f), FVector(84, 84, 5), Iron); break;
	case TEXT('m'): TileBox(X, Y, 0, SurfH, Wood); break;
	case TEXT('p'): TileBox(X, Y, 0, SurfH - 20, Plaster); TileBox(X, Y, SurfH - 20, SurfH, Roof); break;
	case TEXT('q'): case TEXT('l'): TileBox(X, Y, 0, SurfH, Wood); break;
	case TEXT('s'): case TEXT('w'): case TEXT('u'): case TEXT('k'): TileBox(X, Y, 0, FMath::Max(SurfH, 8.f), Wood); break;
	case TEXT('>'): TileBox(X, Y, 0, 16, Brass); break;
	case TEXT('F'): Box(P + FVector(-50, -50, 0), P + FVector(50, 50, L.FenceH * T), Wood); break;
	case TEXT('3'): case TEXT('4'): case TEXT('5'): case TEXT('6'): case TEXT('7'):
		TileBox(X, Y, PitFloor, SurfH - 15, H > 0.5f ? Plaster : Stone[2]);
		TileBox(X, Y, SurfH - 15, SurfH, Roof);
		break;
	case TEXT('-'): case TEXT(':'):
		Box(P + FVector(-50, -20, SurfH - 12), P + FVector(50, 20, SurfH), Wood);
		break;

	// --- walls and buildings ---
	case TEXT('#'):
		TileBox(X, Y, 0, L.WallH * T, Stone[FMath::Min(2, (int32)(H * 3))]);
		Shape(Cube, P + FVector(-33, -33, L.WallH * T + 14), FVector(32, 32, 28), Stone[0], EPBDCollide::None);
		Shape(Cube, P + FVector(33, 33, L.WallH * T + 14), FVector(32, 32, 28), Stone[0], EPBDCollide::None);
		break;
	case TEXT('R'): TileBox(X, Y, 0, 320, Tower); break;
	case TEXT('E'): TileBox(X, Y, 0, 320, Brick); break;
	case TEXT('H'): House(X, Y); break;
	case TEXT('T'): Tree(X, Y, bSnowy); break;
	case TEXT('o'): // cat-flap: Sunshine fits under the wall, Daydream does not
		TileBox(X, Y, 45, L.WallH * T, Stone[1]);
		Box(P + FVector(-8, -40, 0), P + FVector(8, 40, 45), DarkWood, EPBDCollide::BigCatOnly);
		break;
	case TEXT('&'): // chimney on a roof: build the roof under it, then the chimney
	{
		float Roofh = 0;
		for (const FIntPoint D : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
			Roofh = FMath::Max(Roofh, L.SurfaceOf(L.At(X + D.X, Y + D.Y)) * T);
		TileBox(X, Y, PitFloor, Roofh, Plaster);
		Box(P + FVector(-30, -30, Roofh), P + FVector(30, 30, Roofh + 70), Brick);
		break;
	}
	case TEXT('S'): // market stall
		Box(P + FVector(-45, -35, 0), P + FVector(45, 35, 70), Wood);
		Box(P + FVector(-50, -45, 120), P + FVector(50, 45, 130), H > 0.5f ? Flowers[0] : Water, EPBDCollide::None);
		TileBox(X, Y, 0, 130, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('L'): // lamp post
		Shape(Cylinder, P + FVector(0, 0, 90), FVector(10, 10, 180), Iron);
		Shape(Sphere, P + FVector(0, 0, 185), FVector(24, 24, 28), FLinearColor(1.f, 0.85f, 0.45f));
		TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('W'): // well
		Shape(Cylinder, P + FVector(0, 0, 30), FVector(90, 90, 60), Stone[1], EPBDCollide::Solid);
		Shape(Cone, P + FVector(0, 0, 150), FVector(100, 100, 50), Roof);
		TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('P'): // maypole
		Shape(Cylinder, P + FVector(0, 0, 150), FVector(12, 12, 300), Plaster);
		Shape(Sphere, P + FVector(0, 0, 300), FVector(22, 22, 22), Brass);
		TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('~'):
		TileBox(X, Y, -60, -15, Water, EPBDCollide::None);
		TileBox(X, Y, -15, 200, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('v'): Shape(Sphere, P + FVector(0, 0, 30), FVector(100, 95, 90), Snow, EPBDCollide::Solid); TileBox(X, Y, 0, 120, Grass, EPBDCollide::Hidden); break;
	case TEXT('M'): TileBox(X, Y, 0, 420, Plaster); break; // windmill tower
	case TEXT('K'): Shape(Cylinder, P + FVector(0, 0, 60), FVector(70, 70, 120), Stone[0], EPBDCollide::Solid); Shape(Sphere, P + FVector(0, 0, 135), FVector(40, 40, 40), Brass); break;
	case TEXT('J'): TileBox(X, Y, 0, 320, Brick); Shape(Cylinder, P + FVector(0, 0, 160), FVector(90, 90, 104), Brass, EPBDCollide::None, FRotator(90, 0, 0)); break;
	case TEXT('Q'): Box(P + FVector(-40, -30, 0), P + FVector(40, 30, 50), DarkWood); Shape(Cylinder, P + FVector(0, 0, 65), FVector(30, 30, 90), Iron, EPBDCollide::None, FRotator(0, 0, 90)); break;
	case TEXT('G'): Box(P + FVector(-45, -20, 0), P + FVector(45, 20, 110), Brass); break; // the magpie's padlock
	case TEXT('y'): case TEXT('j'): case TEXT('h'): case TEXT('r'): // levers and cranks
		Box(P + FVector(-12, -12, 0), P + FVector(12, 12, 70), Iron);
		Shape(Sphere, P + FVector(0, 0, 80), FVector(20, 20, 20), C == TEXT('y') ? Flowers[0] : Brass);
		break;
	case TEXT('Y'): // portcullis, closed until both levers are pulled
		for (int32 I = -2; I <= 2; I++) Box(P + FVector(-5, I * 20 - 3, 0), P + FVector(5, I * 20 + 3, L.WallH * T), Iron, EPBDCollide::None);
		TileBox(X, Y, 0, L.WallH * T, Iron, EPBDCollide::Hidden);
		break;
	case TEXT('+'): case TEXT('X'): case TEXT('V'): case TEXT('O'): case TEXT('N'): case TEXT('I'): case TEXT('D'):
	case TEXT('A'): case TEXT('B'): case TEXT('C'):
		// doors and gates: the story that opens them is still to be ported, so for now they stand open
		Box(P + FVector(-50, -50, 0), P + FVector(-38, 50, 150), DarkWood, EPBDCollide::Solid);
		break;

	// --- flat things on the ground ---
	case TEXT('a'): case TEXT('b'): case TEXT('c'): case TEXT('d'):
	{
		const FLinearColor* PC = L.PlateColours.Find(C);
		Shape(Cylinder, P + FVector(0, 0, 3), FVector(80, 80, 6), PC ? *PC : Brass);
		break;
	}
	case TEXT('f'): Shape(Cylinder, P + FVector(0, 0, 3), FVector(80, 80, 6), Brass); break;
	case TEXT('g'): // tall grass to hide in
		for (int32 I = 0; I < 6; I++)
			Shape(Cone, P + FVector(-35 + Hash(I, Y) * 70, -35 + Hash(X, I) * 70, 25), FVector(14, 14, 50 + I * 4), Pine[I % 2]);
		break;
	case TEXT('*'):
		for (int32 I = 0; I < 4; I++)
			Shape(Sphere, P + FVector(-30 + Hash(X + I, Y) * 60, -30 + Hash(X, Y + I) * 60, 8), FVector(12, 12, 12), Flowers[I % 3]);
		break;
	default: break;
	}
}

void APBDWorld::BuildSky(const FPBDLevel& L)
{
	auto Add = [this](USceneComponent* Comp)
	{
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetupAttachment(RootComponent);
		Comp->RegisterComponent();
	};
	UDirectionalLightComponent* Sun = NewObject<UDirectionalLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(7.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.88f, 0.72f));
	Sun->SetAtmosphereSunLight(true);
	Sun->SetWorldRotation(FRotator(-38, 35, 0));
	Add(Sun);

	USkyAtmosphereComponent* Atmosphere = NewObject<USkyAtmosphereComponent>(this, TEXT("Atmosphere"));
	Add(Atmosphere);

	USkyLightComponent* SkyLight = NewObject<USkyLightComponent>(this, TEXT("SkyLight"));
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.2f);
	Add(SkyLight);

	UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this, TEXT("Fog"));
	Fog->SetFogDensity(0.012f);
	Fog->SetFogHeightFalloff(0.15f);
	Fog->SetFogInscatteringColor(FLinearColor(0.95f, 0.75f, 0.6f));
	Fog->SetStartDistance(1500.f);
	Add(Fog);
	SkyLight->RecaptureSky();
}
