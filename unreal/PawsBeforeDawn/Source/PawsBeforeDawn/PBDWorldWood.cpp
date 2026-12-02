// The look of chapter 3 and the night sky: the windmill with turning sails, the treadwheels, the
// seesaws, the beacon's fire, the Moon Lantern, a moon and stars, fireflies in the wood, and the
// festival's fireworks and floating lanterns.
#include "Components/PointLightComponent.h"
#include "EngineUtils.h"
#include "PBDCat.h"
#include "PBDGameState.h"
#include "PBDWorld.h"

namespace
{
	constexpr float T = PBD_TILE;
	const FPBDPaint WoodW(TEXT("#8b6a45"), 0.12f, 0.08f), DarkW(TEXT("#5e3f24"), 0.1f, 0.08f), Sail(TEXT("#f3ead8"), 0.05f, 0.05f);
	const FPBDPaint RoofW = FPBDPaint(TEXT("#7a4a35"), 0.14f, 0.06f, 0.75f).Stones(0.4f, 0.05f);
	const FPBDPaint Flame(TEXT("#ffb347"), 0.f, 0.02f, 0.5f, 14.f), Moon(TEXT("#f6f1dc"), 0.02f, 0.01f, 1.f, 9.f), Star(TEXT("#fffbe8"), 0.f, 0.02f, 1.f, 30.f);
	const FPBDPaint Firefly(TEXT("#e8ff8a"), 0.f, 0.02f, 1.f, 22.f), PaperLantern(TEXT("#ffc46b"), 0.f, 0.02f, 0.6f, 8.f);
}

void APBDWorld::BuildWood(const FPBDLevel& L)
{
	// the windmill: a cap roof on the tower, and four sails on its south face
	FVector Lo(1e9), Hi(-1e9);
	int32 N = 0;
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
			if (L.At(X, Y) == TEXT('M')) { Lo = Lo.ComponentMin(FVector(X, Y, 0)); Hi = Hi.ComponentMax(FVector(X, Y, 0)); N++; }
	if (N)
	{
		const FVector C = (Lo + Hi) / 2 * T, Size = (Hi - Lo + FVector(1, 1, 0)) * T;
		Shape(Cone, C + FVector(0, 0, 490), FVector(Size.X * 1.15f, Size.Y * 1.15f, 150), RoofW);
		Shape(Cylinder, C + FVector(0, 0, 422), FVector(Size.X * 1.08f, Size.Y * 1.08f, 10), DarkW);
		USceneComponent* Hub = NewObject<USceneComponent>(this);
		Hub->SetupAttachment(RootComponent);
		Hub->SetWorldLocation(C + FVector(0, Size.Y / 2 + 16, 330));
		Hub->RegisterComponent();
		Part(this, Hub, Cylinder, FVector::ZeroVector, FVector(40, 40, 26), DarkW, FRotator(0, 0, 90));
		for (int32 I = 0; I < 4; I++)
		{
			USceneComponent* Arm = NewObject<USceneComponent>(this);
			Arm->SetupAttachment(Hub);
			Arm->SetRelativeRotation(FRotator(I * 90.f, 0, 0));
			Arm->RegisterComponent();
			Part(this, Arm, Cube, FVector(0, 6, 140), FVector(8, 6, 280), DarkW);
			Part(this, Arm, Cube, FVector(28, 8, 175), FVector(52, 3, 190), Sail);
			for (int32 K = 0; K < 4; K++) Part(this, Arm, Cube, FVector(28, 10, 95 + K * 50), FVector(54, 2, 3), DarkW);
		}
		Sails = { Hub, Hub->GetComponentLocation(), FRotator::ZeroRotator, 0 };
	}
	// treadwheels: two wooden rims with spokes that turn while a cat runs inside
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
		{
			if (L.At(X, Y) != TEXT('w')) continue;
			USceneComponent* Wheel = NewObject<USceneComponent>(this);
			Wheel->SetupAttachment(RootComponent);
			Wheel->SetWorldLocation(FPBDLevel::TileCentre(X, Y, 62));
			Wheel->RegisterComponent();
			for (const float Side : { -34.f, 34.f })
			{
				for (int32 K = 0; K < 12; K++)
				{
					const float A = K * 30.f;
					Part(this, Wheel, Cube, FVector(FMath::Cos(FMath::DegreesToRadians(A)) * 58, Side, FMath::Sin(FMath::DegreesToRadians(A)) * 58), FVector(32, 6, 6), WoodW, FRotator(-A - 90, 0, 0));
				}
				for (int32 K = 0; K < 3; K++) Part(this, Wheel, Cube, FVector(0, Side, 0), FVector(114, 4, 4), DarkW, FRotator(K * 60.f, 0, 0));
			}
			for (int32 K = 0; K < 8; K++)
			{
				const float A = FMath::DegreesToRadians(K * 45.f);
				Part(this, Wheel, Cube, FVector(FMath::Cos(A) * 58, 0, FMath::Sin(A) * 58), FVector(5, 72, 4), DarkW);
			}
			Wheels.Add({ Wheel, Wheel->GetComponentLocation(), FRotator::ZeroRotator, Wheels.Num() });
			WheelTiles.Add(FIntPoint(X, Y));
		}
	// seesaws: a plank across the pair of tiles on a little pivot
	for (int32 I = 0; I < L.Seesaws.Num(); I++)
	{
		const FIntPoint A = L.Seesaws[I].Key, B = L.Seesaws[I].Value;
		const FVector Mid = (FPBDLevel::TileCentre(A.X, A.Y) + FPBDLevel::TileCentre(B.X, B.Y)) / 2;
		Shape(Cone, Mid + FVector(0, 0, 10), FVector(30, 30, 20), DarkW);
		USceneComponent* Pivot = NewObject<USceneComponent>(this);
		Pivot->SetupAttachment(RootComponent);
		Pivot->SetWorldLocation(Mid + FVector(0, 0, 16));
		Pivot->SetWorldRotation(FRotator(0, A.X != B.X ? 0 : 90, 0));
		Pivot->RegisterComponent();
		Part(this, Pivot, Cube, FVector::ZeroVector, FVector(196, 44, 6), WoodW);
		Seesaws.Add({ Pivot, Pivot->GetComponentLocation(), Pivot->GetComponentRotation(), I });
	}
	// the beacon's fire, and the Moon Lantern waiting on the gallery
	{
		const FVector B = FPBDLevel::TileCentre(L.Beacon.X, L.Beacon.Y, 150);
		BeaconFire = Part(this, RootComponent, Sphere, FVector::ZeroVector, FVector(30), Flame);
		BeaconFire->SetAbsolute(true, true, true);
		BeaconFire->SetWorldLocation(B);
		BeaconLight = NewObject<UPointLightComponent>(this);
		BeaconLight->SetMobility(EComponentMobility::Movable);
		BeaconLight->SetIntensityUnits(ELightUnits::Lumens);
		BeaconLight->SetIntensity(0);
		BeaconLight->SetAttenuationRadius(1600);
		BeaconLight->SetLightColor(FLinearColor(1.f, 0.7f, 0.35f));
		BeaconLight->SetCastShadows(false);
		BeaconLight->SetupAttachment(RootComponent);
		BeaconLight->SetWorldLocation(B + FVector(0, 0, 40));
		BeaconLight->RegisterComponent();
		USceneComponent* Lan = NewObject<USceneComponent>(this);
		Lan->SetupAttachment(RootComponent);
		Lan->SetWorldLocation(FPBDLevel::TileCentre(L.LanternSpot.X, L.LanternSpot.Y, L.SurfaceOf(L.At(L.LanternSpot.X, L.LanternSpot.Y)) * T + 34));
		Lan->RegisterComponent();
		ItemModel(this, Lan, TEXT("lantern"));
		GalleryLantern = { Lan, Lan->GetComponentLocation(), FRotator::ZeroRotator, 0 };
	}
	// the night sky: a big moon and a scattering of stars, far beyond the hills
	const FVector Sky((L.W / 2.f) * T, (L.H / 2.f) * T, 0);
	MoonPart = Part(this, RootComponent, Sphere, FVector::ZeroVector, FVector(9000), Moon);
	MoonPart->SetAbsolute(true, true, true);
	MoonPart->SetWorldLocation(Sky + FVector(-60000, -90000, 52000));
	MoonPart->SetCastShadow(false);
	for (int32 I = 0; I < 160; I++)
	{
		const float Az = FMath::FRandRange(0.f, 2 * PI), El = FMath::FRandRange(0.25f, 1.35f), R = 140000;
		UStaticMeshComponent* St = Part(this, RootComponent, Sphere, FVector::ZeroVector, FVector(FMath::FRandRange(180.f, 520.f)), Star);
		St->SetAbsolute(true, true, true);
		St->SetWorldLocation(Sky + FVector(FMath::Cos(Az) * FMath::Cos(El), FMath::Sin(Az) * FMath::Cos(El), FMath::Sin(El)) * R);
		St->SetCastShadow(false);
		Stars.Add(St);
	}
}

void APBDWorld::WoodTick(float Dt)
{
	const FPBDLevel& L = GS->Level;
	const float Now = GS->GetServerWorldTimeSeconds();
	const float Night = GS->NightAmount();
	// moon and stars only after dark
	const bool bSky = Night > 0.3f;
	if (MoonPart) MoonPart->SetVisibility(bSky);
	for (UStaticMeshComponent* St : Stars) if (St) St->SetVisibility(bSky);

	// the sails creep while the wheels turn, and spin freely once the mill is going
	const float Mill = GS->MillP;
	if (Sails.C) Sails.C->AddLocalRotation(FQuat(FVector::YAxisVector, Dt * (Mill >= 1 ? 1.4f : 0.6f * Mill + 0.03f)));
	// each wheel turns while a cat runs in it
	for (FMover& W : Wheels)
	{
		bool bTurning = false;
		for (TActorIterator<APBDCat> It(GetWorld()); It; ++It) if (It->bOnWheel && It->Tile() == WheelTiles[W.Index]) bTurning = true;
		W.Rot.Pitch = FMath::Fmod(W.Rot.Pitch + Dt * (bTurning ? 220.f : 0.f), 360.f);
		W.C->SetWorldRotation(FQuat(FVector::YAxisVector, FMath::DegreesToRadians(W.Rot.Pitch)));
	}
	// seesaws tip towards the end a cat just landed on
	for (FMover& S : Seesaws)
	{
		const float Since = GS->SeesawKickAt.IsValidIndex(S.Index) ? Now - GS->SeesawKickAt[S.Index] : 99.f;
		const float Tilt = Since < 0.5f ? FMath::Sin(Since / 0.5f * PI) * 14 : 0;
		S.C->SetWorldRotation(S.Rot + FRotator(Tilt, 0, 0));
	}
	// the beacon burns brighter once the lantern is there
	const bool bLit = GS->LanternState >= 3;
	if (BeaconFire)
	{
		const float Size = bLit ? 70 + FMath::Sin(Clock * 9) * 8 : 22 + FMath::Sin(Clock * 5) * 2;
		BeaconFire->SetWorldScale3D(FVector(Size, Size, Size * 1.3f) / 100.f);
		BeaconLight->SetIntensity(bLit ? 4500.f + FMath::Sin(Clock * 11) * 500 : 400.f * Night);
	}
	if (GalleryLantern.C)
	{
		GalleryLantern.C->SetVisibility(GS->LanternState == 1, true);
		GalleryLantern.Rot.Yaw += Dt * 60;
		GalleryLantern.C->SetWorldLocationAndRotation(GalleryLantern.Base + FVector(0, 0, FMath::Sin(Clock * 2) * 5), GalleryLantern.Rot);
	}

	// fireflies drift around the cats in the wood and on the hill at night
	if (Night > 0.5f)
		for (TActorIterator<APBDCat> It(GetWorld()); It; ++It)
		{
			const int32 Zone = L.ZoneAt(It->Tile().X, It->Tile().Y);
			if ((Zone == 8 || Zone == 9) && FMath::FRand() < Dt * 6 && Fireflies.Num() < 60)
			{
				FSpark F;
				F.C = Part(this, RootComponent, Sphere, FVector::ZeroVector, FVector(4), Firefly);
				F.C->SetAbsolute(true, true, true);
				F.C->SetCastShadow(false);
				F.C->SetWorldLocation(It->GetActorLocation() + FVector(FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(-600.f, 600.f), FMath::FRandRange(20.f, 160.f)));
				F.Vel = FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-5.f, 10.f));
				F.Max = F.Life = FMath::FRandRange(3.f, 6.f);
				F.Size = FMath::FRandRange(3.f, 5.f);
				Fireflies.Add(F);
			}
		}
	for (int32 I = Fireflies.Num() - 1; I >= 0; I--)
	{
		FSpark& F = Fireflies[I];
		F.Life -= Dt;
		if (F.Life <= 0 || !IsValid(F.C)) { if (IsValid(F.C)) F.C->DestroyComponent(); Fireflies.RemoveAtSwap(I); continue; }
		F.Vel += FVector(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(-20.f, 20.f)) * Dt;
		F.C->SetWorldLocation(F.C->GetComponentLocation() + F.Vel * Dt);
		const float Blink = FMath::Max(0.f, FMath::Sin((F.Max - F.Life) / F.Max * PI)) * (0.6f + 0.4f * FMath::Sin(Clock * 7 + I));
		F.C->SetWorldScale3D(FVector(F.Size * Blink / 100.f));
	}

	// the festival: fireworks over the hill and paper lanterns floating up into the sky
	const float Fest = Now - GS->FestivalAt;
	if (Fest >= 0 && Fest < 14)
	{
		const FVector B = FPBDLevel::TileCentre(L.Beacon.X, L.Beacon.Y);
		if (Fest < 9 && FMath::FRand() < Dt * 4)
		{
			static const FLinearColor Cols[5] = { FLinearColor(1.f, 0.84f, 0.42f), FLinearColor(0.97f, 0.7f, 0.77f), FLinearColor(0.62f, 0.84f, 1.f), FLinearColor(0.7f, 0.6f, 0.94f), FLinearColor(0.65f, 0.89f, 0.71f) };
			Burst(B + FVector(FMath::FRandRange(-700.f, 700.f), FMath::FRandRange(-600.f, 300.f), FMath::FRandRange(600.f, 1000.f)), Cols[FMath::RandRange(0, 4)], 26);
		}
		if (FMath::FRand() < Dt * 6 && SkyLanterns.Num() < 50)
		{
			FSpark P;
			P.C = Part(this, RootComponent, Cube, FVector::ZeroVector, FVector(16, 16, 22), PaperLantern);
			P.C->SetAbsolute(true, true, true);
			P.C->SetCastShadow(false);
			P.C->SetWorldLocation(B + FVector(FMath::FRandRange(-900.f, 900.f), FMath::FRandRange(-900.f, 900.f), 60));
			P.Vel = FVector(FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(-15.f, 15.f), FMath::FRandRange(55.f, 90.f));
			P.Max = P.Life = 16;
			SkyLanterns.Add(P);
		}
	}
	for (int32 I = SkyLanterns.Num() - 1; I >= 0; I--)
	{
		FSpark& P = SkyLanterns[I];
		P.Life -= Dt;
		if (P.Life <= 0 || !IsValid(P.C)) { if (IsValid(P.C)) P.C->DestroyComponent(); SkyLanterns.RemoveAtSwap(I); continue; }
		P.C->SetWorldLocation(P.C->GetComponentLocation() + (P.Vel + FVector(FMath::Sin(Clock + I) * 12, 0, 0)) * Dt);
	}
}
