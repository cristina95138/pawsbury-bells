#include "PBDCrate.h"
#include "Components/BoxComponent.h"
#include "EngineUtils.h"
#include "PBDCat.h"
#include "PBDGameState.h"
#include "PBDWorld.h"

namespace
{
	constexpr float Half = 42; // a crate is 0.84 tiles tall, as in the web version
	constexpr float MoveTime = 0.17f;
}

APBDCrate::APBDCrate()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(true);
	Body = CreateDefaultSubobject<UBoxComponent>(TEXT("Body"));
	Body->SetBoxExtent(FVector(Half));
	Body->SetCollisionProfileName(TEXT("BlockAll"));
	Body->CanCharacterStepUpOn = ECB_Yes;
	RootComponent = Body;
}

void APBDCrate::BeginPlay()
{
	Super::BeginPlay();
	SetActorTickEnabled(true);
}

void APBDCrate::Tick(float Dt)
{
	Super::Tick(Dt);
	// build the look once the village (and its paints) exists on this computer
	if (!bBuilt)
	{
		const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
		if (GS && GS->World)
		{
			APBDWorld* W = GS->World;
			const FPBDPaint Wood(TEXT("#a07a4a"), 0.15f, 0.1f), Dark(TEXT("#6e4a2a"), 0.1f, 0.1f);
			W->Part(this, Body, W->CubeMesh(), FVector::ZeroVector, FVector(Half * 2), Wood);
			for (const float Z : { -Half + 6, Half - 6 })
				for (const FVector D : { FVector(1, 0, 0), FVector(0, 1, 0) })
				{
					W->Part(this, Body, W->CubeMesh(), D * (Half + 1) + FVector(0, 0, Z), FVector(D.Y * Half * 2 + 3, D.X * Half * 2 + 3, 9), Dark);
					W->Part(this, Body, W->CubeMesh(), -D * (Half + 1) + FVector(0, 0, Z), FVector(D.Y * Half * 2 + 3, D.X * Half * 2 + 3, 9), Dark);
				}
			W->Part(this, Body, W->CubeMesh(), FVector(0, Half + 1, 0), FVector(Half * 2.6f, 3, 8), Dark, FRotator(0, 0, 45));
			bBuilt = true;
		}
	}
	if (!HasAuthority() || MoveT >= 1) return;
	MoveT = FMath::Min(1.f, MoveT + Dt / MoveTime);
	const FVector A = FPBDLevel::TileCentre(From.X, From.Y, Half), B = FPBDLevel::TileCentre(Tile.X, Tile.Y, Half);
	const float Sink = bSink ? FMath::Max(0.f, (MoveT - 0.6f) / 0.4f) * 45 : 0;
	SetActorLocation(FMath::Lerp(A, B, MoveT) - FVector(0, 0, Sink));
	if (MoveT >= 1 && bSink)
	{
		// splash: the crate becomes part of the brook's bed
		if (APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>())
		{
			GS->ChangeTile(Tile.X, Tile.Y, TEXT('_'));
			GS->Burst(GetActorLocation() + FVector(0, 0, 30), FLinearColor(0.75f, 0.9f, 1.f), 18);
			GS->Toast(TEXT("Splash! The crate makes a bridge."));
		}
		Destroy();
	}
}

bool APBDCrate::Push(int32 DX, int32 DY)
{
	APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
	if (!GS || Moving()) return false;
	const FPBDLevel& L = GS->Level;
	const FIntPoint To = Tile + FIntPoint(DX, DY);
	const TCHAR C = L.At(To.X, To.Y);
	// open ground, a stone, or the brook (to sink in); not walls, gates, ledges or cat-flaps
	bool bFree = C == TEXT('~') || (!L.IsBlock(C) && !FString(TEXT("o^F")).Contains(FString(1, &C), ESearchCase::CaseSensitive) && !(C >= TEXT('A') && C <= TEXT('D') && !((GS->GatesOpen >> (C - TEXT('A'))) & 1)) && L.SurfaceOf(C) == 0);
	for (const FPBDNpc& N : L.Npcs) if (N.X == To.X && N.Y == To.Y) bFree = false;
	for (TActorIterator<APBDCrate> It(GetWorld()); It && bFree; ++It) if (*It != this && It->Tile == To) bFree = false;
	for (TActorIterator<APBDCat> It(GetWorld()); It && bFree; ++It)
	{
		const FVector P = It->GetActorLocation(), Ctr = FPBDLevel::TileCentre(To.X, To.Y);
		if (FMath::Abs(P.X - Ctr.X) < 50 + 20 && FMath::Abs(P.Y - Ctr.Y) < 50 + 20 && It->FeetZ() < Half * 2) bFree = false;
	}
	for (int32 I = 0; I < L.Items.Num() && bFree; I++) if (GS->ItemInPlay(I) && !GS->Taken(I) && L.Items[I].X == To.X && L.Items[I].Y == To.Y) bFree = false;
	if (!bFree) return false;
	From = Tile;
	Tile = To;
	MoveT = 0;
	bSink = C == TEXT('~');
	return true;
}

void APBDCrate::SendHome()
{
	From = Tile = Home;
	MoveT = 1;
	SetActorLocation(FPBDLevel::TileCentre(Home.X, Home.Y, Half));
}
