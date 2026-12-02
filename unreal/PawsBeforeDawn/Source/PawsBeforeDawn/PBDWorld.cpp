#include "PBDWorld.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "PBDCat.h"
#include "PBDGameState.h"

namespace
{
	// colours from the web version, with a little texture each
	const FPBDPaint Grass(TEXT("#7bab58"), 0.16f, 0.012f);
	const FPBDPaint Meadow(TEXT("#6c9650"), 0.18f, 0.004f);
	const FPBDPaint Cobble = FPBDPaint(TEXT("#c9b79c"), 0.14f, 0.05f, 0.9f).Stones(1.f, 0.034f);
	const FPBDPaint Snow(TEXT("#eef3f8"), 0.05f, 0.01f, 0.6f);
	const FPBDPaint Ice(TEXT("#cfe8f5"), 0.05f, 0.02f, 0.12f, 0.1f);
	const FPBDPaint Water(TEXT("#4f9fd4"), 0.08f, 0.03f, 0.06f, 0.12f);
	const FPBDPaint Stone[3] = { FPBDPaint(TEXT("#b9a98d"), 0.14f, 0.05f).Stones(0.8f, 0.022f), FPBDPaint(TEXT("#ae9e82"), 0.14f, 0.05f).Stones(0.8f, 0.022f), FPBDPaint(TEXT("#c2b398"), 0.14f, 0.05f).Stones(0.8f, 0.022f) };
	const FPBDPaint Tower = FPBDPaint(TEXT("#a89c8a"), 0.14f, 0.04f).Stones(0.8f, 0.018f);
	const FPBDPaint Ledge = FPBDPaint(TEXT("#9d9488"), 0.16f, 0.05f).Stones(0.7f, 0.028f);
	const FPBDPaint Wood(TEXT("#8b6a45"), 0.12f, 0.08f);
	const FPBDPaint DarkWood(TEXT("#5e3f24"), 0.1f, 0.08f);
	const FPBDPaint Plaster(TEXT("#efe2c4"), 0.06f, 0.03f);
	const FPBDPaint Roof = FPBDPaint(TEXT("#c25a37"), 0.14f, 0.06f, 0.75f).Stones(0.5f, 0.06f);
	const FPBDPaint Iron(TEXT("#4a4a54"), 0.05f, 0.05f, 0.45f);
	const FPBDPaint Brass(TEXT("#d9a520"), 0.05f, 0.05f, 0.3f, 0.05f);
	const FPBDPaint Gold(TEXT("#f4c542"), 0.05f, 0.05f, 0.25f, 0.35f);
	const FPBDPaint Brick = FPBDPaint(TEXT("#9a4a35"), 0.18f, 0.06f).Stones(0.8f, 0.04f);
	const FPBDPaint Moss(TEXT("#7d8c6a"), 0.2f, 0.04f);
	const FPBDPaint Abyss(TEXT("#0e0b14"), 0.f);
	const FPBDPaint Window(TEXT("#ffcf6e"), 0.f, 0.02f, 0.4f, 2.5f);
	const FPBDPaint Lantern(TEXT("#ffd98a"), 0.f, 0.02f, 0.4f, 6.f);
	const FPBDPaint Leaves[4] = { FPBDPaint(TEXT("#4f8a45"), 0.15f, 0.03f), FPBDPaint(TEXT("#c98a3a"), 0.15f, 0.03f), FPBDPaint(TEXT("#62a052"), 0.15f, 0.03f), FPBDPaint(TEXT("#d9a145"), 0.15f, 0.03f) };
	const FPBDPaint Pine[2] = { FPBDPaint(TEXT("#3f7a4a"), 0.12f, 0.03f), FPBDPaint(TEXT("#4a8a52"), 0.12f, 0.03f) };
	const FPBDPaint Flowers[3] = { FPBDPaint(TEXT("#f7b2c4"), 0.f), FPBDPaint(TEXT("#fff1a8"), 0.f), FPBDPaint(TEXT("#c9b6f2"), 0.f) };
	const FPBDPaint Stem(TEXT("#5f9147"), 0.1f);

	// the same tile hash as the web version, so trees and stones vary in the same places
	float Hash(int32 X, int32 Y)
	{
		uint32 H = (uint32)X * 374761393u + (uint32)Y * 668265263u;
		H = (H ^ (H >> 13)) * 1274126177u;
		return (float)(H ^ (H >> 16)) / 4294967295.f;
	}
	constexpr float T = PBD_TILE;
	constexpr float PitFloor = -260.f; // the alleys of Old Town, far below the rooftops
	// tiles the story can change, built so they can be rebuilt
	bool IsDynamic(TCHAR C) { int32 I; return FString(TEXT("+/YZ~_ABCDXGUV")).FindChar(C, I); }
	bool Is(TCHAR C, const TCHAR* Set) { int32 I; return FString(Set).FindChar(C, I); }
}

APBDWorld::APBDWorld()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeF(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereF(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeF(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderF(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	// the village's own material (made by tools/make-materials.py), or the engine's plain one if it is missing
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatF(TEXT("/Game/Materials/M_PBD.M_PBD"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> PlainF(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeF.Object;
	Sphere = SphereF.Object;
	Cone = ConeF.Object;
	Cylinder = CylinderF.Object;
	BaseMaterial = MatF.Succeeded() ? MatF.Object : PlainF.Object;
}

UMaterialInstanceDynamic* APBDWorld::Paint(const FPBDPaint& P)
{
	const FString Key = FString::Printf(TEXT("%08x_%.2f_%.3f_%.2f_%.2f_%.2f_%.3f"), P.Col.ToFColor(false).DWColor(), P.Variation, P.NoiseScale, P.Roughness, P.Emissive, P.Pattern, P.PatternScale);
	if (TObjectPtr<UMaterialInstanceDynamic>* Found = Paints.Find(Key)) return *Found;
	UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	M->SetVectorParameterValue(TEXT("Color"), P.Col);
	M->SetScalarParameterValue(TEXT("Variation"), P.Variation);
	M->SetScalarParameterValue(TEXT("NoiseScale"), P.NoiseScale);
	M->SetScalarParameterValue(TEXT("Roughness"), P.Roughness);
	M->SetScalarParameterValue(TEXT("Emissive"), P.Emissive);
	M->SetScalarParameterValue(TEXT("Pattern"), P.Pattern);
	M->SetScalarParameterValue(TEXT("PatternScale"), P.PatternScale);
	Paints.Add(Key, M);
	return M;
}

void APBDWorld::SetCollision(UPrimitiveComponent* B, EPBDCollide C)
{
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
}

UInstancedStaticMeshComponent* APBDWorld::Batch(UStaticMesh* Mesh, const FPBDPaint& P, EPBDCollide C)
{
	const FString Key = FString::Printf(TEXT("%s_%08x_%.2f_%.3f_%.2f_%.2f_%.2f_%.3f_%d"), *Mesh->GetName(), P.Col.ToFColor(false).DWColor(), P.Variation, P.NoiseScale, P.Roughness, P.Emissive, P.Pattern, P.PatternScale, (int32)C);
	if (TObjectPtr<UInstancedStaticMeshComponent>* Found = Batches.Find(Key)) return *Found;
	UInstancedStaticMeshComponent* B = NewObject<UInstancedStaticMeshComponent>(this);
	B->SetStaticMesh(Mesh);
	B->SetMaterial(0, Paint(P));
	B->SetMobility(EComponentMobility::Static);
	SetCollision(B, C);
	B->SetupAttachment(RootComponent);
	B->RegisterComponent();
	Batches.Add(Key, B);
	return B;
}

UStaticMeshComponent* APBDWorld::Part(AActor* InOwner, USceneComponent* Parent, UStaticMesh* Mesh, const FVector& At, const FVector& Size, const FPBDPaint& P, const FRotator& Rot)
{
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(InOwner);
	M->SetStaticMesh(Mesh);
	M->SetMaterial(0, Paint(P));
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetupAttachment(Parent);
	M->SetRelativeLocation(At);
	M->SetRelativeRotation(Rot);
	M->SetRelativeScale3D(Size / 100.f);
	M->RegisterComponent();
	return M;
}

void APBDWorld::Shape(UStaticMesh* Mesh, const FVector& Centre, const FVector& Size, const FPBDPaint& P, EPBDCollide C, const FRotator& Rot)
{
	// the engine's basic shapes are 100 units across, centred on their pivot
	if (DynTile.X < 0)
	{
		Batch(Mesh, P, C)->AddInstance(FTransform(Rot, Centre, Size / 100.f), true);
		return;
	}
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetStaticMesh(Mesh);
	M->SetMaterial(0, Paint(P));
	SetCollision(M, C);
	M->SetupAttachment(RootComponent);
	M->SetWorldTransform(FTransform(Rot, Centre, Size / 100.f));
	M->RegisterComponent();
	DynParts.FindOrAdd(DynTile).Add(M);
}

void APBDWorld::Box(const FVector& Min, const FVector& Max, const FPBDPaint& P, EPBDCollide C)
{
	Shape(Cube, (Min + Max) / 2, Max - Min, P, C);
}

void APBDWorld::TileBox(int32 X, int32 Y, float Z0, float Z1, const FPBDPaint& P, EPBDCollide C)
{
	Box(FVector(X * T - T / 2, Y * T - T / 2, Z0), FVector(X * T + T / 2, Y * T + T / 2, Z1), P, C);
}

void APBDWorld::Tree(const FPBDLevel& L, int32 X, int32 Y, bool bSnowy)
{
	const float H = Hash(X, Y), S = 0.85f + H * 0.35f;
	const FVector P(X * T + (H - 0.5f) * 20, Y * T + (Hash(Y, X) - 0.5f) * 20, 0);
	Shape(Cylinder, P + FVector(0, 0, 30 * S), FVector(16, 16, 60) * S, DarkWood);
	if (H < 0.5f)
	{
		// a pine: three tiers
		const FPBDPaint& Needles = Pine[H < 0.25f ? 0 : 1];
		for (int32 I = 0; I < 3; I++)
		{
			const float W = (100 - I * 24) * S;
			Shape(Cone, P + FVector(0, 0, (78 + I * 34) * S), FVector(W, W, 62 * S), Needles);
			if (bSnowy) Shape(Cone, P + FVector(0, 0, (92 + I * 34) * S), FVector(W * 0.62f, W * 0.62f, 34 * S), Snow);
		}
	}
	else
	{
		// a round tree: a few overlapping blobs of leaves
		const FPBDPaint& Col = Leaves[FMath::Min(3, (int32)(Hash(X + 7, Y) * 4))];
		Shape(Sphere, P + FVector(0, 0, 100 * S), FVector(88, 88, 78) * S, Col);
		Shape(Sphere, P + FVector(22, 14, 122 * S), FVector(56, 56, 50) * S, Col);
		Shape(Sphere, P + FVector(-20, -10, 118 * S), FVector(58, 58, 52) * S, Col);
		if (bSnowy) Shape(Sphere, P + FVector(0, 0, 132 * S), FVector(64, 64, 34) * S, Snow);
	}
	TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
}

void APBDWorld::House(const FPBDLevel& L, int32 X, int32 Y)
{
	const FVector P(X * T, Y * T, 0);
	const float Wall = 170, H = Hash(X, Y);
	TileBox(X, Y, 0, Wall, Plaster);
	// timber frame on the faces that look outwards, with a lit window on some of them
	const FIntPoint Dirs[4] = { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) };
	for (int32 I = 0; I < 4; I++)
	{
		const FIntPoint D = Dirs[I];
		if (L.At(X + D.X, Y + D.Y) == TEXT('H')) continue;
		const FVector N(D.X, D.Y, 0), Side(-D.Y, D.X, 0), Face = P + N * 51;
		auto Beam = [&](const FVector& C, float Along, float Up) { Shape(Cube, C, FVector(FMath::Abs(Side.X) * Along + FMath::Abs(N.X) * 4 + 0.1f, FMath::Abs(Side.Y) * Along + FMath::Abs(N.Y) * 4 + 0.1f, Up), DarkWood); };
		Beam(Face + FVector(0, 0, 4), 100, 8);
		Beam(Face + FVector(0, 0, 118), 100, 7);
		Beam(Face + FVector(0, 0, Wall - 4), 100, 8);
		Beam(Face + Side * 46 + FVector(0, 0, Wall / 2), 8, Wall);
		Beam(Face + Side * -46 + FVector(0, 0, Wall / 2), 8, Wall);
		if (Hash(X * 3 + I, Y) > 0.35f)
		{
			Beam(Face + N * 1 + FVector(0, 0, 78), 34, 38);
			Shape(Cube, Face + N * 3 + FVector(0, 0, 78), FVector(FMath::Abs(Side.X) * 24 + FMath::Abs(N.X) * 2 + 0.1f, FMath::Abs(Side.Y) * 24 + FMath::Abs(N.Y) * 2 + 0.1f, 28), Window);
		}
		else if (I == 2 && Hash(X, Y * 5) > 0.3f) // a front door, facing south
			Shape(Cube, Face + N * 2 + FVector(0, 0, 50), FVector(FMath::Abs(Side.X) * 34 + FMath::Abs(N.X) * 3 + 0.1f, FMath::Abs(Side.Y) * 34 + FMath::Abs(N.Y) * 3 + 0.1f, 100), DarkWood);
	}
	// a pitched roof whose ridge follows the row of houses
	const bool bRidgeX = L.At(X - 1, Y) == TEXT('H') || L.At(X + 1, Y) == TEXT('H');
	const float Pitch = 32, Half = 62, Rise = FMath::Sin(FMath::DegreesToRadians(Pitch)) * Half / 2;
	for (const float S : { -1.f, 1.f })
	{
		const float Off = FMath::Cos(FMath::DegreesToRadians(Pitch)) * Half / 2;
		const FVector C = P + (bRidgeX ? FVector(0, S * Off, 0) : FVector(S * Off, 0, 0)) + FVector(0, 0, Wall + Rise + 2);
		const FRotator R = bRidgeX ? FRotator(0, 0, S * Pitch) : FRotator(-S * Pitch, 0, 0);
		Shape(Cube, C, bRidgeX ? FVector(104, Half, 7) : FVector(Half, 104, 7), Roof, EPBDCollide::None, R);
	}
	// the gable: a plaster prism tucked under the roof
	Shape(Cube, P + FVector(0, 0, Wall), bRidgeX ? FVector(99, 52, 52) : FVector(52, 99, 52), Plaster, EPBDCollide::None, bRidgeX ? FRotator(0, 0, 45) : FRotator(45, 0, 0));
	if (H > 0.7f) Box(P + FVector(18, 12, Wall), P + FVector(36, 30, Wall + 70), Brick, EPBDCollide::None);
}

void APBDWorld::Fence(const FPBDLevel& L, int32 X, int32 Y)
{
	const FVector P(X * T, Y * T, 0);
	const float Top = L.FenceH * T;
	Shape(Cube, P + FVector(0, 0, Top / 2), FVector(10, 10, Top + 6), Wood);
	const bool bX = L.At(X - 1, Y) == TEXT('F') || L.At(X + 1, Y) == TEXT('F'), bY = L.At(X, Y - 1) == TEXT('F') || L.At(X, Y + 1) == TEXT('F');
	for (const float Z : { Top * 0.45f, Top - 3.f })
	{
		if (bX || !bY) Shape(Cube, P + FVector(0, 0, Z), FVector(100, 6, 6), Wood);
		if (bY) Shape(Cube, P + FVector(0, 0, Z), FVector(6, 100, 6), Wood);
	}
	// the top is walkable, so the whole tile is solid up to the rail
	TileBox(X, Y, 0, Top, Grass, EPBDCollide::Hidden);
}

void APBDWorld::Build(const FPBDLevel& L, APBDGameState* InGS)
{
	GS = InGS;
	BuildSky(L);
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
		{
			if (L.At(X, Y) == TEXT('y')) Levers.Add(FIntPoint(X, Y));
			const bool bDyn = IsDynamic(L.At(X, Y));
			if (bDyn) DynTile = FIntPoint(X, Y);
			BuildTile(L, X, Y);
			DynTile = FIntPoint(-1, -1);
		}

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

	// the bell, high in the tower above the dais
	FVector Dais(0, 0, 0);
	int32 N = 0;
	for (int32 Y = 0; Y < L.H; Y++) for (int32 X = 0; X < L.W; X++) if (L.At(X, Y) == TEXT('>')) { Dais += FVector(X * T, Y * T, 0); N++; }
	if (N)
	{
		Dais /= N;
		Shape(Cube, Dais + FVector(0, 0, 330), FVector(220, 14, 14), DarkWood);
		USceneComponent* Root = NewObject<USceneComponent>(this);
		Root->SetupAttachment(RootComponent);
		Root->SetWorldLocation(Dais + FVector(0, 0, 322));
		Root->RegisterComponent();
		Part(this, Root, Cone, FVector(0, 0, -45), FVector(95, 95, 80), Gold);
		Part(this, Root, Sphere, FVector(0, 0, -10), FVector(52, 52, 40), Gold);
		Part(this, Root, Cylinder, FVector(0, 0, -86), FVector(100, 100, 6), Gold);
		Part(this, Root, Sphere, FVector(0, 0, -92), FVector(18, 18, 18), Iron);
		Bell = { Root, Root->GetComponentLocation(), FRotator::ZeroRotator, 0 };
	}

	// collectibles, villagers
	if (GS)
		for (int32 I = 0; I < L.Items.Num(); I++)
		{
			if (!GS->ItemInPlay(I)) continue;
			const FPBDItem& It = L.Items[I];
			USceneComponent* Root = NewObject<USceneComponent>(this);
			Root->SetupAttachment(RootComponent);
			Root->SetWorldLocation(FPBDLevel::TileCentre(It.X, It.Y, L.SurfaceOf(L.At(It.X, It.Y)) * T + 32));
			Root->RegisterComponent();
			ItemModel(this, Root, It.Kind);
			ItemRoots.Add({ Root, Root->GetComponentLocation(), FRotator::ZeroRotator, I });
		}
	for (int32 I = 0; I < L.Npcs.Num(); I++) BuildNpc(L, I);
	BuildNight(L);
	BuildWood(L);
	BuildChallenges(L);
}

void APBDWorld::ItemModel(AActor* InOwner, USceneComponent* Parent, const FString& Kind)
{
	if (Kind == TEXT("piece")) // a golden piece of the bell
	{
		Part(InOwner, Parent, Cone, FVector(0, 0, 0), FVector(30, 30, 26), Gold);
		Part(InOwner, Parent, Sphere, FVector(0, 0, 14), FVector(12, 12, 12), Gold);
	}
	else if (Kind == TEXT("fish"))
	{
		const FPBDPaint Blue(TEXT("#6fb7e8"), 0.05f, 0.05f, 0.3f, 0.25f);
		Part(InOwner, Parent, Sphere, FVector(0, 0, 0), FVector(34, 13, 18), Blue);
		Part(InOwner, Parent, Cone, FVector(-20, 0, 0), FVector(16, 6, 18), Blue, FRotator(90, 0, 0));
		Part(InOwner, Parent, Sphere, FVector(10, -5, 3), FVector(4, 3, 4), FPBDPaint(TEXT("#1d1a22"), 0.f));
	}
	else if (Kind == TEXT("gkey")) // a giant golden key with a blue gem
	{
		Part(InOwner, Parent, Cylinder, FVector(0, 0, 0), FVector(8, 8, 48), Gold, FRotator(90, 0, 0));
		Part(InOwner, Parent, Cylinder, FVector(-30, 0, 0), FVector(26, 26, 6), Gold, FRotator(0, 0, 90));
		Part(InOwner, Parent, Sphere, FVector(-30, 0, 0), FVector(10, 10, 10), FPBDPaint(TEXT("#5fa8ff"), 0.f, 0.02f, 0.1f, 1.5f));
		Part(InOwner, Parent, Cube, FVector(18, 0, -8), FVector(6, 4, 14), Gold);
		Part(InOwner, Parent, Cube, FVector(9, 0, -6), FVector(6, 4, 10), Gold);
	}
	else if (Kind == TEXT("lantern")) // the Moon Lantern: a glowing lamp in an iron frame
	{
		Part(InOwner, Parent, Cube, FVector(0, 0, 0), FVector(20, 20, 24), FPBDPaint(TEXT("#ffe7a0"), 0.f, 0.02f, 0.4f, 10.f));
		for (const float Z : { -13.f, 13.f }) Part(InOwner, Parent, Cube, FVector(0, 0, Z), FVector(26, 26, 4), Iron);
		for (const FVector2D K : { FVector2D(-11, -11), FVector2D(-11, 11), FVector2D(11, -11), FVector2D(11, 11) }) Part(InOwner, Parent, Cube, FVector(K.X, K.Y, 0), FVector(3, 3, 26), Iron);
		Part(InOwner, Parent, Cylinder, FVector(0, 0, 21), FVector(14, 14, 3), Iron, FRotator(0, 0, 90));
	}
	else if (Kind == TEXT("key"))
	{
		Part(InOwner, Parent, Cylinder, FVector(0, 0, 0), FVector(5, 5, 30), Gold, FRotator(90, 0, 0));
		Part(InOwner, Parent, Cylinder, FVector(-19, 0, 0), FVector(16, 16, 4), Gold, FRotator(0, 0, 90));
		Part(InOwner, Parent, Cube, FVector(11, 0, -5), FVector(4, 3, 9), Gold);
		Part(InOwner, Parent, Cube, FVector(5, 0, -4), FVector(4, 3, 7), Gold);
	}
	else if (Kind == TEXT("basket"))
	{
		const FPBDPaint Wicker(TEXT("#a8773f"), 0.25f, 0.3f);
		Part(InOwner, Parent, Cylinder, FVector(0, 0, -4), FVector(30, 30, 16), Wicker);
		Part(InOwner, Parent, Cylinder, FVector(0, 0, 10), FVector(26, 26, 3), Wicker, FRotator(0, 0, 90));
		for (int32 I = 0; I < 3; I++) Part(InOwner, Parent, Sphere, FVector(-6 + I * 6, (I - 1) * 4.f, 5), FVector(9, 9, 11), FPBDPaint(TEXT("#fbf3e4"), 0.f));
	}
	else Part(InOwner, Parent, Sphere, FVector::ZeroVector, FVector(20, 20, 20), Gold);
}

void APBDWorld::BuildNpc(const FPBDLevel& L, int32 Index)
{
	const FPBDNpc& N = L.Npcs[Index];
	// villagers stand on their tile and block it, as in the web version
	TileBox(N.X, N.Y, 0, 120, Grass, EPBDCollide::Hidden);
	USceneComponent* Root = NewObject<USceneComponent>(this);
	Root->SetupAttachment(RootComponent);
	Root->SetWorldLocation(FPBDLevel::TileCentre(N.X, N.Y, L.SurfaceOf(L.At(N.X, N.Y)) * T));
	Root->RegisterComponent();
	NpcRoots.Add({ Root, Root->GetComponentLocation(), FRotator::ZeroRotator, Index });

	struct FLook { const TCHAR *Body, *Light, *Dark; int32 Shape; };
	// Shape: 0 four-legged, 1 sits upright, 2 bird
	static const TMap<FString, FLook> Looks = {
		{ TEXT("dog"), { TEXT("#f1ece2"), TEXT("#ffffff"), TEXT("#3b3838"), 0 } },
		{ TEXT("badger"), { TEXT("#8c8c90"), TEXT("#f3f1ea"), TEXT("#2c2c30"), 0 } },
		{ TEXT("fox"), { TEXT("#d9772e"), TEXT("#fbf3e4"), TEXT("#3b2a20"), 0 } },
		{ TEXT("squirrel"), { TEXT("#c06a2b"), TEXT("#f2d4a8"), TEXT("#7a3f16"), 1 } },
		{ TEXT("hedgehog"), { TEXT("#8a6a4a"), TEXT("#e8d3b0"), TEXT("#4a3626"), 0 } },
		{ TEXT("tortoise"), { TEXT("#8aa05a"), TEXT("#c9b37a"), TEXT("#5a6a3a"), 0 } },
		{ TEXT("rabbit"), { TEXT("#e9dcc6"), TEXT("#ffffff"), TEXT("#c9a98a"), 1 } },
		{ TEXT("hare"), { TEXT("#a8794a"), TEXT("#efe0c8"), TEXT("#6a4a2a"), 1 } },
		{ TEXT("owl"), { TEXT("#8a6a4a"), TEXT("#e8d3b0"), TEXT("#4a3626"), 1 } },
		{ TEXT("goose"), { TEXT("#f4f2ea"), TEXT("#ffffff"), TEXT("#f08a2a"), 2 } },
		{ TEXT("hen"), { TEXT("#b5652e"), TEXT("#e8b27a"), TEXT("#d63a2a"), 2 } },
		{ TEXT("magpie"), { TEXT("#25252c"), TEXT("#f4f4f4"), TEXT("#3a5ab0"), 2 } },
		{ TEXT("mamaduck"), { TEXT("#9a7a52"), TEXT("#d9c4a0"), TEXT("#2f7a4a"), 2 } },
	};
	const FLook* Lk = Looks.Find(N.Kind);
	const FLook Fallback{ TEXT("#c9a98a"), TEXT("#ffffff"), TEXT("#5a4a3a"), 1 };
	if (!Lk) Lk = &Fallback;
	const FPBDPaint Body(Lk->Body, 0.08f, 0.08f), Light(Lk->Light, 0.05f), Dark(Lk->Dark, 0.06f), Eye(TEXT("#1d1a22"), 0.f, 0.02f, 0.2f);
	auto P = [&](UStaticMesh* M, FVector At, FVector Size, const FPBDPaint& Pt, FRotator R = FRotator::ZeroRotator) { Part(this, Root, M, At, Size, Pt, R); };

	if (Lk->Shape == 0) // four legs, head forward (+X)
	{
		const float S = N.Kind == TEXT("hedgehog") ? 0.7f : N.Kind == TEXT("tortoise") ? 0.8f : 1.1f;
		P(Sphere, FVector(0, 0, 32) * S, FVector(62, 40, 38) * S, Body);
		P(Sphere, FVector(32, 0, 46) * S, FVector(32, 30, 28) * S, Body);
		P(Sphere, FVector(45, 0, 40) * S, FVector(16, 18, 14) * S, Light);
		P(Sphere, FVector(52, 0, 42) * S, FVector(6, 6, 6) * S, Eye);
		P(Sphere, FVector(43, -8, 50) * S, FVector(6, 6, 7) * S, Eye);
		P(Sphere, FVector(43, 8, 50) * S, FVector(6, 6, 7) * S, Eye);
		for (const FVector2D Lg : { FVector2D(18, -12), FVector2D(18, 12), FVector2D(-18, -12), FVector2D(-18, 12) })
			P(Cylinder, FVector(Lg.X, Lg.Y, 9) * S, FVector(10, 10, 18) * S, Dark);
		if (N.Kind == TEXT("dog")) // floppy ears and a dark patch
		{
			P(Sphere, FVector(30, -14, 48) * S, FVector(10, 6, 22) * S, Dark, FRotator(0, 0, -20));
			P(Sphere, FVector(30, 14, 48) * S, FVector(10, 6, 22) * S, Dark, FRotator(0, 0, 20));
			P(Sphere, FVector(-8, 6, 46) * S, FVector(30, 26, 14) * S, Dark);
			P(Cylinder, FVector(-34, 0, 44) * S, FVector(9, 9, 24) * S, Body, FRotator(-50, 0, 0));
		}
		else if (N.Kind == TEXT("badger")) // the white stripe
		{
			P(Cube, FVector(34, 0, 58) * S, FVector(22, 7, 4) * S, Light);
			P(Cone, FVector(28, -10, 60) * S, FVector(8, 8, 8) * S, Dark);
			P(Cone, FVector(28, 10, 60) * S, FVector(8, 8, 8) * S, Dark);
		}
		else if (N.Kind == TEXT("fox"))
		{
			P(Cone, FVector(28, -9, 64) * S, FVector(10, 10, 16) * S, Body);
			P(Cone, FVector(28, 9, 64) * S, FVector(10, 10, 16) * S, Body);
			P(Sphere, FVector(-40, 0, 40) * S, FVector(40, 18, 18) * S, Body, FRotator(-25, 0, 0));
			P(Sphere, FVector(-58, 0, 50) * S, FVector(14, 12, 12) * S, Light);
		}
		else if (N.Kind == TEXT("hedgehog")) // prickles
			for (int32 I = 0; I < 14; I++)
				P(Cone, FVector(-14 + (I % 5) * 7, -14 + (I / 5) * 12, 46) * S, FVector(9, 9, 22) * S, Dark, FRotator(-30 + (I % 5) * 8, 0, -20 + (I / 5) * 20));
		else if (N.Kind == TEXT("tortoise"))
			P(Sphere, FVector(0, 0, 40) * S, FVector(66, 52, 44) * S, Dark);
	}
	else if (Lk->Shape == 1) // sits upright
	{
		const float S = N.Kind == TEXT("squirrel") ? 0.75f : 1.f;
		P(Sphere, FVector(0, 0, 32) * S, FVector(44, 40, 58) * S, Body);
		P(Sphere, FVector(6, 0, 30) * S, FVector(32, 30, 40) * S, Light);
		P(Sphere, FVector(4, 0, 72) * S, FVector(36, 34, 32) * S, Body);
		P(Sphere, FVector(19, -8, 76) * S, FVector(7, 7, 8) * S, Eye);
		P(Sphere, FVector(19, 8, 76) * S, FVector(7, 7, 8) * S, Eye);
		P(Sphere, FVector(21, 0, 69) * S, FVector(6, 7, 5) * S, Dark);
		if (N.Kind == TEXT("rabbit") || N.Kind == TEXT("hare"))
		{
			P(Sphere, FVector(0, -8, 104) * S, FVector(10, 8, 42) * S, Body, FRotator(0, 0, -10));
			P(Sphere, FVector(0, 8, 104) * S, FVector(10, 8, 42) * S, Body, FRotator(0, 0, 10));
			P(Sphere, FVector(-22, 0, 16) * S, FVector(16, 16, 16) * S, Light);
		}
		else if (N.Kind == TEXT("owl"))
		{
			P(Sphere, FVector(18, -9, 76) * S, FVector(14, 14, 14) * S, Light);
			P(Sphere, FVector(18, 9, 76) * S, FVector(14, 14, 14) * S, Light);
			P(Sphere, FVector(23, -9, 76) * S, FVector(7, 7, 7) * S, Eye);
			P(Sphere, FVector(23, 9, 76) * S, FVector(7, 7, 7) * S, Eye);
			P(Cone, FVector(22, 0, 68) * S, FVector(6, 6, 9) * S, FPBDPaint(TEXT("#e0a040"), 0.f), FRotator(180, 0, 0));
			P(Cone, FVector(0, -12, 92) * S, FVector(9, 9, 14) * S, Dark);
			P(Cone, FVector(0, 12, 92) * S, FVector(9, 9, 14) * S, Dark);
		}
		else if (N.Kind == TEXT("squirrel"))
		{
			P(Cone, FVector(2, -10, 94) * S, FVector(9, 9, 14) * S, Body);
			P(Cone, FVector(2, 10, 94) * S, FVector(9, 9, 14) * S, Body);
			P(Sphere, FVector(-30, 0, 58) * S, FVector(30, 26, 76) * S, Dark, FRotator(-15, 0, 0));
		}
	}
	else // a bird
	{
		const float S = N.Kind == TEXT("goose") ? 1.15f : N.Kind == TEXT("magpie") ? 0.8f : 0.95f;
		P(Sphere, FVector(0, 0, 34) * S, FVector(54, 40, 40) * S, Body);
		P(Sphere, FVector(-6, -18, 36) * S, FVector(36, 8, 24) * S, N.Kind == TEXT("magpie") ? Light : Body);
		P(Sphere, FVector(-6, 18, 36) * S, FVector(36, 8, 24) * S, N.Kind == TEXT("magpie") ? Light : Body);
		const float Neck = N.Kind == TEXT("goose") ? 42.f : 18.f;
		P(Cylinder, FVector(18, 0, 44 + Neck / 2) * S, FVector(14, 14, Neck + 10) * S, N.Kind == TEXT("mamaduck") ? Dark : Body);
		P(Sphere, FVector(20, 0, 58 + Neck) * S, FVector(24, 22, 22) * S, N.Kind == TEXT("mamaduck") ? Dark : Body);
		P(Cone, FVector(36, 0, 55 + Neck) * S, FVector(9, 9, 16) * S, FPBDPaint(N.Kind == TEXT("magpie") ? TEXT("#2a2a2a") : TEXT("#f2a33a"), 0.f), FRotator(-90, 0, 0));
		P(Sphere, FVector(27, -8, 62 + Neck) * S, FVector(5, 5, 6) * S, Eye);
		P(Sphere, FVector(27, 8, 62 + Neck) * S, FVector(5, 5, 6) * S, Eye);
		P(Cone, FVector(-30, 0, 40) * S, FVector(20, 22, 18) * S, N.Kind == TEXT("magpie") ? Dark : Body, FRotator(80, 0, 0));
		if (N.Kind == TEXT("hen")) P(Sphere, FVector(20, 0, 82) * S, FVector(8, 4, 10) * S, Dark);
		for (const float Y : { -8.f, 8.f }) P(Cylinder, FVector(0, Y, 8) * S, FVector(4, 4, 16) * S, FPBDPaint(TEXT("#f2a33a"), 0.f));
	}
}

void APBDWorld::RebuildTile(const FPBDLevel& L, int32 X, int32 Y)
{
	const FIntPoint Key(X, Y);
	if (TArray<TObjectPtr<UPrimitiveComponent>>* Old = DynParts.Find(Key))
	{
		for (UPrimitiveComponent* C : *Old) if (C) C->DestroyComponent();
		DynParts.Remove(Key);
	}
	GateParts.RemoveAll([](const FMover& M) { return !IsValid(M.C); });
	DynTile = Key;
	BuildTile(L, X, Y);
	DynTile = FIntPoint(-1, -1);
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
	if (!bPit && !bBeam && !bRoof && C != TEXT('~') && C != TEXT('_'))
	{
		const bool bCobble = C == TEXT(',') || Y <= 13 || Is(C, TEXT("oYZ+/ABCabc>^"));
		TileBox(X, Y, -20, 0, bSnowy ? (C == TEXT('z') ? Ice : Snow) : bCobble ? Cobble : Grass);
		// tufts of grass
		if (!bCobble && !bSnowy && Is(C, TEXT(".*")) && H > 0.3f)
		{
			for (int32 I = 0; I < 5; I++)
				Shape(Cone, P + FVector(-38 + Hash(X + I, Y) * 76, -38 + Hash(X, Y + I) * 76, 6), FVector(5, 5, 11 + (I % 3) * 3), I % 3 ? Pine[1] : Leaves[2]);
			if (H > 0.85f)
				for (int32 I = 0; I < 2; I++)
				{
					const FVector F = P + FVector(-25 + Hash(X * 7 + I, Y) * 50, -25 + Hash(X, Y * 7 + I) * 50, 0);
					Shape(Cylinder, F + FVector(0, 0, 5), FVector(1.5f, 1.5f, 10), Stem);
					Shape(Sphere, F + FVector(0, 0, 11), FVector(7, 7, 3), FPBDPaint(TEXT("#fbf6ea"), 0.f));
					Shape(Sphere, F + FVector(0, 0, 12), FVector(3, 3, 2), Flowers[1]);
				}
		}
	}
	if (bPit && Zone == 12) TileBox(X, Y, PitFloor - 20, PitFloor, Cobble);
	// the magpie's hoard: thimbles, spoons, buttons and brooches on the treasure room floor
	if (Zone == 7 && Y >= 25 && C == TEXT(',') && H > 0.35f)
		for (int32 I = 0; I < 3; I++)
		{
			const FVector At = P + FVector(-30 + Hash(X + I, Y * 3) * 60, -30 + Hash(X * 3, Y + I) * 60, 4);
			if (I == 0) Shape(Cylinder, At, FVector(14, 14, 4), Gold);
			else if (I == 1) Shape(Sphere, At + FVector(0, 0, 3), FVector(9, 9, 9), FPBDPaint(H > 0.7f ? TEXT("#e85a7a") : TEXT("#5fa8ff"), 0.f, 0.02f, 0.15f, 1.2f));
			else Shape(Cube, At, FVector(22, 5, 3), FPBDPaint(TEXT("#d8d8e0"), 0.f, 0.02f, 0.2f), EPBDCollide::None, FRotator(0, Hash(X, Y) * 180, 0));
		}

	switch (C)
	{
	// --- things to stand on ---
	case TEXT('^'): TileBox(X, Y, 0, SurfH, Ledge); Shape(Cube, P + FVector(0, 0, SurfH - 3), FVector(102, 102, 6), Stone[2]); break;
	case TEXT('i'): TileBox(X, Y, 0, SurfH, Moss); Shape(Sphere, P + FVector(20, -15, SurfH), FVector(50, 40, 20), Pine[1]); break;
	case TEXT('n'): // rain barrel
		Shape(Cylinder, P + FVector(0, 0, SurfH / 2), FVector(80, 80, SurfH), Wood, EPBDCollide::Solid);
		Shape(Cylinder, P + FVector(0, 0, SurfH * 0.25f), FVector(84, 84, 5), Iron);
		Shape(Cylinder, P + FVector(0, 0, SurfH * 0.75f), FVector(84, 84, 5), Iron);
		Shape(Cylinder, P + FVector(0, 0, SurfH - 1), FVector(70, 70, 2), Water);
		break;
	case TEXT('m'): TileBox(X, Y, 0, SurfH - 8, Wood); TileBox(X, Y, SurfH - 8, SurfH, DarkWood); break;
	case TEXT('p'): TileBox(X, Y, 0, SurfH - 20, Plaster); TileBox(X, Y, SurfH - 20, SurfH, Roof); break;
	case TEXT('q'): case TEXT('l'): TileBox(X, Y, 0, SurfH, Wood); break;
	case TEXT('s'): case TEXT('w'): case TEXT('u'): TileBox(X, Y, 0, FMath::Max(SurfH, 8.f), Wood); break;
	case TEXT('>'): TileBox(X, Y, 0, 16, Brass); break;
	case TEXT('F'): Fence(L, X, Y); break;
	case TEXT('3'): case TEXT('4'): case TEXT('5'): case TEXT('6'): case TEXT('7'):
		TileBox(X, Y, PitFloor, SurfH - 15, H > 0.5f ? Plaster : Stone[2]);
		TileBox(X, Y, SurfH - 15, SurfH, Roof);
		if (H > 0.6f) Box(P + FVector(-14, 49, SurfH - 90), P + FVector(14, 52, SurfH - 55), Window, EPBDCollide::None);
		break;
	case TEXT('-'): case TEXT(':'):
		Box(P + FVector(-50, -20, SurfH - 12), P + FVector(50, 20, SurfH), Wood);
		break;

	// --- walls and buildings ---
	case TEXT('#'):
		TileBox(X, Y, 0, L.WallH * T, Stone[FMath::Min(2, (int32)(H * 3))]);
		Shape(Cube, P + FVector(-28, -28, L.WallH * T + 14), FVector(36, 36, 28), Stone[0], EPBDCollide::None);
		Shape(Cube, P + FVector(28, 28, L.WallH * T + 14), FVector(36, 36, 28), Stone[0], EPBDCollide::None);
		if (H < 0.15f) for (int32 I = 0; I < 4; I++) Shape(Sphere, P + FVector(-30 + I * 18, 51, 30 + I * 25), FVector(22, 8, 24), Pine[I % 2]); // ivy
		break;
	case TEXT('R'): TileBox(X, Y, 0, 320, Tower); Shape(Cube, P + FVector(0, 0, 330), FVector(104, 104, 20), Stone[0]); break;
	case TEXT('E'): TileBox(X, Y, 0, 320, Brick); break;
	case TEXT('H'): House(L, X, Y); break;
	case TEXT('T'): Tree(L, X, Y, bSnowy); break;
	case TEXT('o'): // cat-flap: Sunshine fits under the wall, Daydream does not
		TileBox(X, Y, 45, L.WallH * T, Stone[1]);
		Box(P + FVector(-6, -30, 2), P + FVector(6, 30, 43), DarkWood, EPBDCollide::BigCatOnly);
		Box(P + FVector(-8, -34, 0), P + FVector(8, -30, 45), Wood, EPBDCollide::None);
		Box(P + FVector(-8, 30, 0), P + FVector(8, 34, 45), Wood, EPBDCollide::None);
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
	case TEXT('S'): // market stall with a striped awning
		Box(P + FVector(-45, -35, 0), P + FVector(45, 35, 70), Wood);
		for (int32 I = 0; I < 5; I++)
			Box(P + FVector(-50 + I * 20, -45, 122), P + FVector(-30 + I * 20, 45, 130), I % 2 ? FPBDPaint(TEXT("#fbf3e4"), 0.03f) : (H > 0.5f ? Flowers[0] : FPBDPaint(TEXT("#6fb7e8"), 0.03f)), EPBDCollide::None);
		for (const float Sx : { -44.f, 44.f }) Shape(Cylinder, P + FVector(Sx, 40, 62), FVector(5, 5, 124), DarkWood);
		for (int32 I = 0; I < 3; I++) Shape(Sphere, P + FVector(-25 + I * 25, 0, 78), FVector(16, 16, 14), I == 1 ? Flowers[1] : FPBDPaint(TEXT("#e8743a"), 0.05f));
		TileBox(X, Y, 0, 130, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('L'): // lamp post with a warm light
	{
		Shape(Cylinder, P + FVector(0, 0, 90), FVector(8, 8, 180), Iron);
		Shape(Cube, P + FVector(0, 0, 184), FVector(22, 22, 26), Lantern);
		Shape(Cone, P + FVector(0, 0, 205), FVector(30, 30, 16), Iron);
		TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
		UPointLightComponent* Glow = NewObject<UPointLightComponent>(this);
		Glow->SetMobility(EComponentMobility::Movable);
		Glow->SetIntensityUnits(ELightUnits::Lumens);
		Glow->SetIntensity(450);
		Glow->SetAttenuationRadius(520);
		Glow->SetLightColor(FLinearColor(1.f, 0.78f, 0.45f));
		Glow->SetCastShadows(false);
		Glow->SetupAttachment(RootComponent);
		Glow->SetWorldLocation(P + FVector(0, 0, 175));
		Glow->RegisterComponent();
		Lamps.Add(Glow);
		break;
	}
	case TEXT('W'): // well
		Shape(Cylinder, P + FVector(0, 0, 30), FVector(90, 90, 60), Stone[1], EPBDCollide::Solid);
		Shape(Cylinder, P + FVector(0, 0, 58), FVector(72, 72, 4), Water);
		for (const float Sx : { -38.f, 38.f }) Shape(Cylinder, P + FVector(Sx, 0, 95), FVector(7, 7, 80), DarkWood);
		Shape(Cone, P + FVector(0, 0, 150), FVector(110, 110, 50), Roof);
		TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('P'): // maypole with ribbons
		Shape(Cylinder, P + FVector(0, 0, 150), FVector(12, 12, 300), Plaster);
		Shape(Sphere, P + FVector(0, 0, 300), FVector(22, 22, 22), Gold);
		for (int32 I = 0; I < 6; I++)
			Shape(Cube, P + FVector(FMath::Cos(I * PI / 3) * 30, FMath::Sin(I * PI / 3) * 30, 240), FVector(3, 3, 120), Flowers[I % 3], EPBDCollide::None, FRotator(0, I * 60.f, 18));
		TileBox(X, Y, 0, 200, Grass, EPBDCollide::Hidden);
		break;
	case TEXT('~'):
		TileBox(X, Y, -60, -10, Water, EPBDCollide::None);
		// the flooded cellar is crossed by raft: falling in puts a cat back on the nearest stones
		if (Zone != 7) TileBox(X, Y, -15, 200, Grass, EPBDCollide::Hidden);
		else TileBox(X, Y, -80, -60, Abyss, EPBDCollide::None);
		break;
	case TEXT('_'): // a crate sunk into the water: a little bridge
		TileBox(X, Y, -60, -10, Water, EPBDCollide::None);
		Box(P + FVector(-48, -48, -14), P + FVector(48, 48, 0), Wood);
		for (int32 I = 0; I < 3; I++) Box(P + FVector(-48, -40 + I * 38, -1), P + FVector(48, -36 + I * 38, 1), DarkWood, EPBDCollide::None);
		break;
	case TEXT('v'): Shape(Sphere, P + FVector(0, 0, 30), FVector(100, 95, 90), Snow, EPBDCollide::Solid); TileBox(X, Y, 0, 120, Grass, EPBDCollide::Hidden); break;
	case TEXT('M'): TileBox(X, Y, 0, 420, Plaster); break; // windmill tower
	case TEXT('K'): Shape(Cylinder, P + FVector(0, 0, 60), FVector(70, 70, 120), Stone[0], EPBDCollide::Solid); Shape(Sphere, P + FVector(0, 0, 135), FVector(40, 40, 40), Brass); break;
	case TEXT('J'): TileBox(X, Y, 0, 320, Brick); Shape(Cylinder, P + FVector(0, 0, 160), FVector(90, 90, 104), Brass, EPBDCollide::None, FRotator(90, 0, 0)); break;
	case TEXT('Q'): Box(P + FVector(-40, -30, 0), P + FVector(40, 30, 50), DarkWood); Shape(Cylinder, P + FVector(0, 0, 65), FVector(30, 30, 90), Iron, EPBDCollide::None, FRotator(0, 0, 90)); break;
	case TEXT('y'): // a lever: a post and a handle that swings
	{
		Box(P + FVector(-14, -14, 0), P + FVector(14, 14, 60), Iron);
		USceneComponent* Pivot = NewObject<USceneComponent>(this);
		Pivot->SetupAttachment(RootComponent);
		Pivot->SetWorldLocation(P + FVector(0, 0, 58));
		Pivot->RegisterComponent();
		Part(this, Pivot, Cylinder, FVector(0, 0, 28), FVector(6, 6, 56), DarkWood);
		Part(this, Pivot, Sphere, FVector(0, 0, 58), FVector(16, 16, 16), FPBDPaint(TEXT("#d63a2a"), 0.f, 0.02f, 0.4f));
		LeverHandles.Add({ Pivot, Pivot->GetComponentLocation(), FRotator::ZeroRotator, Levers.Num() - 1 });
		break;
	}
	case TEXT('j'): case TEXT('h'): case TEXT('r'): // cranks
		Box(P + FVector(-12, -12, 0), P + FVector(12, 12, 70), Iron);
		Shape(Sphere, P + FVector(0, 0, 80), FVector(20, 20, 20), Brass);
		break;
	case TEXT('Y'): // portcullis, down until both levers are pulled
		for (int32 I = -2; I <= 2; I++) Box(P + FVector(-5, I * 20 - 3, 0), P + FVector(5, I * 20 + 3, L.WallH * T), Iron, EPBDCollide::None);
		for (const float Z : { 40.f, 100.f }) Box(P + FVector(-5, -50, Z), P + FVector(5, 50, Z + 6), Iron, EPBDCollide::None);
		TileBox(X, Y, 0, L.WallH * T, Iron, EPBDCollide::Hidden);
		break;
	case TEXT('Z'): // portcullis, raised
		for (int32 I = -2; I <= 2; I++) Box(P + FVector(-5, I * 20 - 3, L.WallH * T - 30), P + FVector(5, I * 20 + 3, L.WallH * T + 60), Iron, EPBDCollide::None);
		break;
	case TEXT('+'): // the locked tower door
		Box(P + FVector(-12, -48, 0), P + FVector(12, 48, 150), DarkWood);
		for (int32 I = 0; I < 3; I++) Box(P + FVector(-14, -48, 25 + I * 45), P + FVector(14, 48, 31 + I * 45), Iron, EPBDCollide::None);
		Shape(Sphere, P + FVector(-14, 30, 75), FVector(10, 10, 10), Brass);
		break;
	case TEXT('/'): // the tower door, open
		Box(P + FVector(-48, 40, 0), P + FVector(48, 48, 150), DarkWood, EPBDCollide::None);
		break;
	case TEXT('A'): case TEXT('B'): case TEXT('C'): case TEXT('D'): // garden gates, open while their stones are held down
	{
		const FLinearColor* PC = L.PlateColours.Find(FChar::ToLower(C));
		const FPBDPaint Bars(PC ? *PC : Brass.Col, 0.05f, 0.05f, 0.4f, 0.15f);
		const bool bAlongY = Is(L.At(X, Y - 1), TEXT("#RHT")) || Is(L.At(X, Y + 1), TEXT("#RHT"));
		const int32 First = DynParts.FindOrAdd(DynTile).Num();
		for (int32 I = -2; I <= 2; I++)
			Shape(Cube, P + (bAlongY ? FVector(0, I * 20, 70) : FVector(I * 20, 0, 70)), bAlongY ? FVector(8, 7, 140) : FVector(7, 8, 140), Bars);
		Shape(Cube, P + FVector(0, 0, 132), bAlongY ? FVector(8, 100, 10) : FVector(100, 8, 10), Bars);
		TileBox(X, Y, 0, L.WallH * T, Iron, EPBDCollide::Hidden);
		if (TArray<TObjectPtr<UPrimitiveComponent>>* Made = DynParts.Find(DynTile))
			for (int32 I = First; I < Made->Num(); I++)
				GateParts.Add({ (*Made)[I], (*Made)[I]->GetComponentLocation(), FRotator::ZeroRotator, C - TEXT('A') });
		break;
	}
	case TEXT('X'): // the keep gate: shut until nightfall
	case TEXT('V'): // the south gate into the Whispering Wood: shut until chapter 3
		for (int32 I = -2; I <= 2; I++) Box(P + FVector(-6, I * 20 - 4, 0), P + FVector(6, I * 20 + 4, L.WallH * T + 20), Iron, EPBDCollide::None);
		for (const float Z : { 30.f, 90.f }) Box(P + FVector(-6, -50, Z), P + FVector(6, 50, Z + 8), Iron, EPBDCollide::None);
		TileBox(X, Y, 0, L.WallH * T, Iron, EPBDCollide::Hidden);
		break;
	case TEXT('G'): // the magpie's giant golden padlock, with two keyholes
		Box(P + FVector(-48, -22, 0), P + FVector(48, 22, 95), Brass);
		Shape(Cylinder, P + FVector(0, 0, 120), FVector(70, 70, 14), Brass, EPBDCollide::None, FRotator(0, 0, 90));
		for (const float S : { -1.f, 1.f }) Shape(Cylinder, P + FVector(S * 24, -23, 50), FVector(12, 12, 4), Iron, EPBDCollide::None, FRotator(0, 0, 90));
		TileBox(X, Y, 0, L.WallH * T, Brass, EPBDCollide::Hidden);
		break;
	case TEXT('U'): // the padlock, fallen open
		Box(P + FVector(-48, -10, 0), P + FVector(48, 34, 40), Brass, EPBDCollide::None);
		Shape(Cylinder, P + FVector(-30, -30, 8), FVector(70, 70, 14), Brass, EPBDCollide::None, FRotator(0, 70, 0));
		break;
	case TEXT('O'): case TEXT('N'): case TEXT('I'):
		// gates to later chapters: open in this version until those chapters are ported
		Box(P + FVector(-50, -50, 0), P + FVector(-38, 50, 150), DarkWood, EPBDCollide::Solid);
		break;

	// --- flat things on the ground ---
	case TEXT('a'): case TEXT('b'): case TEXT('c'): case TEXT('d'):
	{
		const FLinearColor* PC = L.PlateColours.Find(C);
		Shape(Cylinder, P + FVector(0, 0, 3), FVector(84, 84, 6), FPBDPaint(PC ? *PC : Brass.Col, 0.05f, 0.05f, 0.4f, 0.3f));
		Shape(Cylinder, P + FVector(0, 0, 1), FVector(92, 92, 3), Stone[0]);
		break;
	}
	case TEXT('f'): Shape(Cylinder, P + FVector(0, 0, 3), FVector(80, 80, 6), Brass); break;
	case TEXT('g'): // tall grass to hide in
		for (int32 I = 0; I < 9; I++)
			Shape(Cone, P + FVector(-38 + Hash(I, Y) * 76, -38 + Hash(X, I) * 76, 21), FVector(10, 10, 42 + (I % 3) * 6), Pine[I % 2]);
		break;
	case TEXT('*'): // flowers on stems
		for (int32 I = 0; I < 5; I++)
		{
			const FVector F = P + FVector(-32 + Hash(X + I, Y) * 64, -32 + Hash(X, Y + I) * 64, 0);
			Shape(Cylinder, F + FVector(0, 0, 8), FVector(2, 2, 16), Stem);
			Shape(Sphere, F + FVector(0, 0, 17), FVector(11, 11, 7), Flowers[I % 3]);
		}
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
	Sun = NewObject<UDirectionalLightComponent>(this, TEXT("Sun"));
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetIntensity(9.f);
	Sun->SetLightColor(FLinearColor(1.f, 0.86f, 0.68f));
	Sun->SetAtmosphereSunLight(true);
	Sun->ContactShadowLength = 0.04f;
	Sun->SetWorldRotation(FRotator(-34, 40, 0));
	Add(Sun);

	Add(NewObject<USkyAtmosphereComponent>(this, TEXT("Atmosphere")));

	UVolumetricCloudComponent* Clouds = NewObject<UVolumetricCloudComponent>(this, TEXT("Clouds"));
	if (UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst")))
	{
		Clouds->SetMaterial(CloudMat);
		Add(Clouds);
	}

	SkyLight = NewObject<USkyLightComponent>(this, TEXT("SkyLight"));
	SkyLight->bRealTimeCapture = true;
	SkyLight->SetIntensity(1.7f);
	Add(SkyLight);

	Fog = NewObject<UExponentialHeightFogComponent>(this, TEXT("Fog"));
	Fog->SetFogDensity(0.006f);
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetFogInscatteringColor(FLinearColor(0.98f, 0.8f, 0.66f));
	Fog->SetStartDistance(2500.f);
	Add(Fog);

	// a soft, warm finish: gentle bloom, shading in corners, a touch more colour, a light vignette
	Post = NewObject<UPostProcessComponent>(this, TEXT("Post"));
	Post->bUnbound = true;
	FPostProcessSettings& S = Post->Settings;
	S.bOverride_BloomIntensity = true; S.BloomIntensity = 0.45f;
	S.bOverride_AutoExposureBias = true; S.AutoExposureBias = 0.6f;
	S.bOverride_AmbientOcclusionIntensity = true; S.AmbientOcclusionIntensity = 0.75f;
	S.bOverride_AmbientOcclusionRadius = true; S.AmbientOcclusionRadius = 120.f;
	S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.35f;
	S.bOverride_WhiteTemp = true; S.WhiteTemp = 6100.f;
	S.bOverride_ColorSaturation = true; S.ColorSaturation = FVector4(1.08f, 1.08f, 1.08f, 1.f);
	S.bOverride_ColorContrast = true; S.ColorContrast = FVector4(1.04f, 1.04f, 1.04f, 1.f);
	S.bOverride_FilmGrainIntensity = true; S.FilmGrainIntensity = 0.f;
	S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.f;
	Post->SetupAttachment(RootComponent);
	Post->RegisterComponent();
	SkyLight->RecaptureSky();
}

void APBDWorld::Burst(const FVector& At, const FLinearColor& Col, int32 Count)
{
	const FPBDPaint Glow(Col, 0.f, 0.02f, 0.5f, 3.f);
	for (int32 I = 0; I < Count && Sparks.Num() < 300; I++)
	{
		FSpark S;
		S.C = Part(this, RootComponent, Sphere, FVector::ZeroVector, FVector(6), Glow);
		S.C->SetAbsolute(true, true, true);
		S.C->SetWorldLocation(At);
		S.C->SetCastShadow(false);
		const float A = FMath::FRand() * 2 * PI, Sp = 80 + FMath::FRand() * 220;
		S.Vel = FVector(FMath::Cos(A) * Sp, FMath::Sin(A) * Sp, 150 + FMath::FRand() * 250);
		S.Max = S.Life = 0.8f + FMath::FRand() * 0.6f;
		S.Size = 4 + FMath::FRand() * 6;
		Sparks.Add(S);
	}
}

void APBDWorld::Tick(float Dt)
{
	Super::Tick(Dt);
	Clock += Dt;
	if (!GS) return;
	const float Now = GS->GetServerWorldTimeSeconds();

	NightTick(Dt);
	WoodTick(Dt);
	ChallengeTick(Dt);
	// gates slide down into the ground while their stones are held
	for (int32 I = 0; I < 4; I++) GateAnim[I] = FMath::FInterpTo(GateAnim[I], (GS->GatesOpen >> I) & 1 ? 1.f : 0.f, Dt, 8.f);
	for (FMover& M : GateParts)
	{
		if (!IsValid(M.C)) continue;
		const float A = GateAnim[FMath::Clamp(M.Index, 0, 3)];
		M.C->SetWorldLocation(M.Base - FVector(0, 0, A * 145));
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(M.C.Get()))
			Prim->SetCollisionEnabled(A > 0.4f ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	}
	// levers swing over while pulled, and stay over once the portcullis is up
	for (FMover& M : LeverHandles)
	{
		const bool bPulled = GS->bLeversDone || (GS->LeverPulledAt.IsValidIndex(M.Index) && Now - GS->LeverPulledAt[M.Index] < 1.5f);
		M.Rot.Roll = FMath::FInterpTo(M.Rot.Roll, bPulled ? 55.f : -35.f, Dt, 10.f);
		M.C->SetWorldRotation(M.Rot);
	}
	// collectibles bob and spin until someone picks them up
	for (FMover& M : ItemRoots)
	{
		const bool bTaken = GS->Taken(M.Index);
		M.C->SetVisibility(!bTaken, true);
		if (bTaken) continue;
		M.Rot.Yaw += Dt * 90;
		M.C->SetWorldLocationAndRotation(M.Base + FVector(0, 0, FMath::Sin(Clock * 2.5 + M.Index) * 6), M.Rot);
	}
	// villagers turn to look at the nearest cat
	for (FMover& M : NpcRoots)
	{
		float Best = 450;
		const APBDCat* Near = nullptr;
		for (TActorIterator<APBDCat> It(GetWorld()); It; ++It)
		{
			const float D = FVector::Dist2D(It->GetActorLocation(), M.Base);
			if (D < Best) { Best = D; Near = *It; }
		}
		const bool bTalking = GS->DialogNpc == M.Index;
		if (Near)
		{
			const float Want = (Near->GetActorLocation() - M.Base).Rotation().Yaw;
			M.Rot.Yaw = FMath::FixedTurn(M.Rot.Yaw, Want, Dt * 240);
		}
		const float Bob = bTalking ? FMath::Abs(FMath::Sin(Clock * 8)) * 4 : FMath::Sin(Clock * 1.6 + M.Index) * 1.5f;
		M.C->SetWorldLocationAndRotation(M.Base + FVector(0, 0, Bob), M.Rot);
	}
	// the bell swings after it rings
	if (Bell.C)
	{
		const float Since = Now - GS->BellRungAt;
		const float Swing = Since >= 0 && Since < 12 ? FMath::Sin(Since * 5) * 28 * FMath::Exp(-Since / 4) : 0;
		Bell.C->SetWorldRotation(FRotator(0, 0, Swing));
	}
	// sparkles fly up, fall and fade
	for (int32 I = Sparks.Num() - 1; I >= 0; I--)
	{
		FSpark& S = Sparks[I];
		S.Life -= Dt;
		if (S.Life <= 0 || !IsValid(S.C))
		{
			if (IsValid(S.C)) S.C->DestroyComponent();
			Sparks.RemoveAtSwap(I);
			continue;
		}
		S.Vel.Z -= 600 * Dt;
		S.C->SetWorldLocation(S.C->GetComponentLocation() + S.Vel * Dt);
		S.C->SetWorldScale3D(FVector(S.Size * (S.Life / S.Max) / 100.f));
	}
}

void APBDWorld::BuildNight(const FPBDLevel& L)
{
	// the night watch: big hounds in blue coats, each with a lantern that lights the way it looks
	const FPBDPaint Fur(TEXT("#8a6a4a"), 0.1f, 0.1f), Coat(TEXT("#3f6fa3"), 0.08f, 0.08f), Tan(TEXT("#a88a64"), 0.05f), Ears(TEXT("#5e4330"), 0.05f);
	const FPBDPaint Eye(TEXT("#2b2230"), 0.f, 0.02f, 0.2f), Cap(TEXT("#7d8088"), 0.05f, 0.05f, 0.5f);
	for (int32 I = 0; I < L.Guards.Num(); I++)
	{
		USceneComponent* Root = NewObject<USceneComponent>(this);
		Root->SetupAttachment(RootComponent);
		Root->RegisterComponent();
		auto P = [&](UStaticMesh* M, FVector At, FVector Size, const FPBDPaint& Pt, FRotator R = FRotator::ZeroRotator) { Part(this, Root, M, At, Size, Pt, R); };
		P(Sphere, FVector(0, 0, 42), FVector(84, 60, 60), Fur);
		P(Sphere, FVector(-4, 0, 50), FVector(62, 66, 46), Coat);
		P(Sphere, FVector(30, 0, 82), FVector(44, 44, 42), Fur);
		P(Sphere, FVector(48, 0, 76), FVector(26, 24, 20), Tan);
		P(Sphere, FVector(61, 0, 79), FVector(8, 9, 7), Eye);
		P(Sphere, FVector(26, 0, 101), FVector(40, 40, 20), Cap);
		for (const float S : { -1.f, 1.f })
		{
			P(Sphere, FVector(26, S * 21, 76), FVector(20, 14, 34), Ears, FRotator(0, 0, S * 12));
			P(Sphere, FVector(47, S * 8, 88), FVector(6, 6, 6), Eye);
			P(Cylinder, FVector(20, S * 14, 15), FVector(12, 12, 30), Ears);
			P(Cylinder, FVector(-22, S * 14, 15), FVector(12, 12, 30), Ears);
		}
		P(Cylinder, FVector(34, 30, 72), FVector(4, 4, 40), Iron);
		P(Cube, FVector(42, 30, 50), FVector(14, 14, 18), Lantern);
		USpotLightComponent* Beam = NewObject<USpotLightComponent>(this);
		Beam->SetMobility(EComponentMobility::Movable);
		Beam->SetupAttachment(Root);
		Beam->SetRelativeLocation(FVector(40, 0, 70));
		Beam->SetRelativeRotation(FRotator(-28, 0, 0));
		Beam->SetIntensityUnits(ELightUnits::Lumens);
		Beam->SetIntensity(450);
		Beam->SetAttenuationRadius(L.ViewLen * T + 80);
		Beam->SetOuterConeAngle(FMath::RadiansToDegrees(L.ViewAng));
		Beam->SetInnerConeAngle(FMath::RadiansToDegrees(L.ViewAng) * 0.7f);
		Beam->SetLightColor(FLinearColor(1.f, 0.82f, 0.5f));
		Beam->SetCastShadows(false);
		Beam->RegisterComponent();
		Root->SetVisibility(false, true);
		GuardRoots.Add({ Root, FVector::ZeroVector, FRotator::ZeroRotator, I });
		GuardLights.Add(Beam);
	}
	// rafts over the flooded cellar (the others in the list belong to the clocktower, a later chapter)
	for (int32 I = 0; I < L.Rafts.Num(); I++)
	{
		if (L.ZoneAt(L.Rafts[I].X, FMath::RoundToInt(L.Rafts[I].Z0)) != 7) continue;
		UStaticMeshComponent* Deck = NewObject<UStaticMeshComponent>(this);
		Deck->SetStaticMesh(Cube);
		Deck->SetMaterial(0, Paint(FPBDPaint(TEXT("#8b5a2b"), 0.15f, 0.08f)));
		Deck->SetMobility(EComponentMobility::Movable);
		Deck->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Deck->CanCharacterStepUpOn = ECB_Yes;
		Deck->SetupAttachment(RootComponent);
		Deck->SetWorldScale3D(FVector(0.96f, 0.96f, 0.14f));
		Deck->RegisterComponent();
		// the deck is scaled, so its parts are placed in the deck's own (scaled) units
		const FVector Inv(1 / 0.96f, 1 / 0.96f, 1 / 0.14f);
		for (const float X : { -32.f, 0.f, 32.f }) Part(this, Deck, Cube, FVector(X, 0, 7.5f) * Inv, FVector(4, 96, 2) * Inv, DarkWood);
		Part(this, Deck, Cylinder, FVector(40, 40, 37) * Inv, FVector(2.5f, 2.5f, 60) * Inv, Iron);
		Part(this, Deck, Cube, FVector(40, 40, 67) * Inv, FVector(10, 10, 13) * Inv, Lantern);
		Rafts.Add({ Deck, FVector::ZeroVector, FRotator::ZeroRotator, I });
	}
}

void APBDWorld::NightTick(float Dt)
{
	const FPBDLevel& L = GS->Level;
	// the light fades from a warm afternoon to moonlight, and the lamps and windows glow brighter
	const float N = GS->NightAmount();
	if (FMath::Abs(N - ShownNight) > 0.005f)
	{
		ShownNight = N;
		if (Sun)
		{
			Sun->SetIntensity(FMath::Lerp(9.f, 1.2f, N));
			Sun->SetLightColor(FMath::Lerp(FLinearColor(1.f, 0.86f, 0.68f), FLinearColor(0.55f, 0.66f, 1.f), N));
		}
		if (SkyLight) SkyLight->SetIntensity(FMath::Lerp(1.7f, 0.6f, N));
		if (Fog)
		{
			Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(0.98f, 0.8f, 0.66f), FLinearColor(0.08f, 0.1f, 0.22f), N));
			Fog->SetFogDensity(FMath::Lerp(0.006f, 0.014f, N));
		}
		for (UPointLightComponent* Lamp : Lamps) if (Lamp) Lamp->SetIntensity(FMath::Lerp(450.f, 1500.f, N));
		Paint(Window)->SetScalarParameterValue(TEXT("Emissive"), FMath::Lerp(2.5f, 6.f, N));
		if (Post)
		{
			// darker at night (the camera adapts to the dark, so this keeps the night looking like night)
			Post->Settings.AutoExposureBias = FMath::Lerp(0.6f, -1.2f, N);
			Post->Settings.bOverride_ColorSaturation = true;
			Post->Settings.ColorSaturation = FVector4(FMath::Lerp(1.08f, 0.9f, N), FMath::Lerp(1.08f, 0.95f, N), FMath::Lerp(1.08f, 1.1f, N), 1.f);
		}
	}
	// the watch walks its rounds after nightfall; a lantern turns red when it spots a cat
	const bool bWatch = GS->NightStartAt >= 0;
	const float Time = GS->NightTime();
	for (FMover& M : GuardRoots)
	{
		M.C->SetVisibility(bWatch, true);
		if (!bWatch) continue;
		float Yaw = 0;
		const FVector2D P = L.GuardPos(M.Index, Time, Yaw);
		M.Rot.Yaw = FMath::FixedTurn(M.Rot.Yaw, Yaw, Dt * 360);
		M.C->SetWorldLocationAndRotation(FVector(P.X * T, P.Y * T, FMath::Abs(FMath::Sin(Clock * 6 + M.Index)) * 3), M.Rot);
		const bool bSeeing = (GS->GuardsSeeing >> M.Index) & 1;
		GuardLights[M.Index]->SetLightColor(bSeeing ? FLinearColor(1.f, 0.25f, 0.15f) : FLinearColor(1.f, 0.82f, 0.5f));
	}
	for (FMover& M : Rafts)
	{
		const FVector2D P = L.RaftPos(M.Index, Time);
		M.C->SetWorldLocationAndRotation(FVector(P.X * T, P.Y * T, L.RaftH * T - 7), FRotator(0, 0, FMath::Sin(Clock * 1.1 + M.Index) * 1.5f));
	}
}
