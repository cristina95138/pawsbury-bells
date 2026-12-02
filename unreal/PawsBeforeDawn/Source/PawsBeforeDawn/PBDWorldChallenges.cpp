// The look of chapter 1's side challenges: the granary hoist (a platform on ropes that rises
// with the crank) and the glowing rings of the rooftop race.
#include "Engine/CollisionProfile.h"
#include "PBDGameState.h"
#include "PBDWorld.h"

namespace
{
	constexpr float T = PBD_TILE;
	const FPBDPaint Plank(TEXT("#a07a4a"), 0.15f, 0.08f), Beam(TEXT("#5e3f24"), 0.1f, 0.08f), Rope(TEXT("#d8c39a"), 0.05f, 0.1f);
	const FPBDPaint RingPaint(TEXT("#ffd66a"), 0.f, 0.02f, 0.4f, 5.f);
}

void APBDWorld::BuildChallenges(const FPBDLevel& L)
{
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
		{
			if (L.At(X, Y) != TEXT('k')) continue;
			const FVector P = FPBDLevel::TileCentre(X, Y);
			// a frame over the hoist with ropes down to the platform
			for (const float S : { -46.f, 46.f }) Shape(Cube, P + FVector(0, S, 160), FVector(8, 8, 320), Beam, EPBDCollide::None);
			Shape(Cube, P + FVector(0, 0, 320), FVector(10, 100, 10), Beam, EPBDCollide::None);
			UStaticMeshComponent* Deck = NewObject<UStaticMeshComponent>(this);
			Deck->SetStaticMesh(Cube);
			Deck->SetMaterial(0, Paint(Plank));
			Deck->SetMobility(EComponentMobility::Movable);
			Deck->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Deck->CanCharacterStepUpOn = ECB_Yes;
			Deck->SetupAttachment(RootComponent);
			Deck->SetWorldScale3D(FVector(0.94f, 0.94f, 0.1f));
			Deck->RegisterComponent();
			const FVector Inv(1 / 0.94f, 1 / 0.94f, 1 / 0.1f);
			for (const float S : { -40.f, 40.f }) Part(this, Deck, Cylinder, FVector(0, S, 150) * Inv, FVector(2, 2, 300) * Inv, Rope);
			Hoist = { Deck, P, FRotator::ZeroRotator, 0 };
		}
	// the race rings: hoops of glowing beads, shown while the race is on
	for (int32 I = 0; I < L.RaceRings.Num(); I++)
	{
		const FIntPoint R = L.RaceRings[I];
		const TCHAR C = L.At(R.X, R.Y);
		const float H = (C == TEXT('F') ? L.FenceH : L.SurfaceOf(C)) * T;
		USceneComponent* Hoop = NewObject<USceneComponent>(this);
		Hoop->SetupAttachment(RootComponent);
		Hoop->SetWorldLocation(FPBDLevel::TileCentre(R.X, R.Y, H + 50));
		Hoop->RegisterComponent();
		for (int32 K = 0; K < 14; K++)
		{
			const float A = K * 2 * PI / 14;
			Part(this, Hoop, Sphere, FVector(0, FMath::Cos(A) * 42, FMath::Sin(A) * 42), FVector(9), RingPaint)->SetCastShadow(false);
		}
		Hoop->SetVisibility(false, true);
		RaceRings.Add({ Hoop, Hoop->GetComponentLocation(), FRotator::ZeroRotator, I });
	}
}

void APBDWorld::ChallengeTick(float Dt)
{
	if (Hoist.C) Hoist.C->SetWorldLocation(Hoist.Base + FVector(0, 0, GS->HoistH * T - 5));
	for (FMover& R : RaceRings)
	{
		R.C->SetVisibility(GS->bRaceOn, true);
		if (!GS->bRaceOn) continue;
		R.Rot.Yaw += Dt * 90;
		R.C->SetWorldRotation(R.Rot);
	}
}
