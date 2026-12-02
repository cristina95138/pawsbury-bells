// Chapter 1's side challenges, run by the host. Follows the web version (index.html):
// the granary hoist (crankPress, hoistTick) and Pepper's rooftop race (startRace, raceTick).
#include "GameFramework/CharacterMovementComponent.h"
#include "PBDCat.h"
#include "PBDGameMode.h"
#include "PBDGameState.h"

namespace
{
	const TCHAR* RaceQuest = TEXT("Win the rooftop race");
	const TCHAR* LoftQuest = TEXT("Reach the granary loft");
	// how high a cat stands on a tile, in Unreal units (fence tops count)
	float StandHeight(const FPBDLevel& L, int32 X, int32 Y)
	{
		const TCHAR C = L.At(X, Y);
		return (C == TEXT('F') ? L.FenceH : L.SurfaceOf(C)) * PBD_TILE;
	}
}

float APBDGameState::Needle() const
{
	// swings back and forth across the gauge, the same on every computer
	return FMath::Abs(FMath::Fmod(GetServerWorldTimeSeconds() * 0.9f, 2.f) - 1.f);
}

bool APBDGameMode::TryCrank(APBDCat* C)
{
	APBDGameState* S = GS();
	const FPBDLevel& L = S->Level;
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
		{
			if (L.At(X, Y) != TEXT('j') || FVector::Dist2D(FPBDLevel::TileCentre(X, Y), C->GetActorLocation()) > 130 || C->FeetZ() > 30) continue;
			const float N = S->Needle();
			const bool bGood = N > L.NeedleGreen.X && N < L.NeedleGreen.Y;
			HoistV = FMath::Min(2.6f, FMath::Max(HoistV, 0.f) + (bGood ? 1.45f : 0.3f));
			S->CrankSpin += bGood ? 1 : 0.3f;
			if (!bGood) S->Toast(TEXT("The crank slipped! Press when the needle is in the green."));
			return true;
		}
	return false;
}

void APBDGameMode::ChallengeTick(float Dt)
{
	APBDGameState* S = GS();
	const FPBDLevel& L = S->Level;
	const float Now = S->GetServerWorldTimeSeconds();

	// the hoist rises with each good turn of the crank and sinks back down on its own
	HoistV -= 1.6f * Dt;
	S->HoistH += HoistV * Dt;
	if (S->HoistH <= 0) { S->HoistH = 0; HoistV = FMath::Max(0.f, HoistV); }
	if (S->HoistH >= L.HoistTop) { S->HoistH = L.HoistTop; HoistV = FMath::Min(0.f, HoistV); }
	if (!S->bLoftDone)
		for (APBDCat* C : Cats)
			if (L.At(C->Tile().X, C->Tile().Y) == TEXT('q') && C->GetCharacterMovement()->IsMovingOnGround() && C->FeetZ() > 200)
			{
				S->bLoftDone = true;
				S->Burst(C->GetActorLocation(), FLinearColor(1.f, 0.84f, 0.42f), 16);
				CompleteQuest(LoftQuest);
				break;
			}

	// the rooftop race: touch every ring in order; the first cat home wins a prize
	if (!S->bRaceOn) return;
	if (S->RaceWinner >= 0)
	{
		if (Now > S->RaceEndAt) S->bRaceOn = false;
		return;
	}
	if (Now < S->RaceGoAt) return;
	for (APBDCat* C : Cats)
	{
		int32& Prog = S->RaceProg[C->Id];
		if (!L.RaceRings.IsValidIndex(Prog)) continue;
		const FIntPoint R = L.RaceRings[Prog];
		const float H = StandHeight(L, R.X, R.Y);
		if (FVector::Dist2D(C->GetActorLocation(), FPBDLevel::TileCentre(R.X, R.Y)) > 60 || FMath::Abs(C->FeetZ() - H) > 50) continue;
		Prog++;
		S->Burst(FPBDLevel::TileCentre(R.X, R.Y, H + 50), C->Id ? FLinearColor(1.f, 0.7f, 0.62f) : FLinearColor(0.65f, 0.89f, 0.71f), 10);
		if (Prog == L.RaceRings.Num())
		{
			S->RaceWinner = C->Id;
			S->RaceEndAt = Now + 3;
			S->Toast(FString::Printf(TEXT("%s wins the rooftop race in %.1f seconds!"), *C->CatName(), Now - S->RaceGoAt));
			if (!S->bRaceDone)
			{
				S->bRaceDone = true;
				S->Fish++;
				CompleteQuest(RaceQuest);
			}
			break;
		}
	}
}

void APBDGameMode::StartRace()
{
	APBDGameState* S = GS();
	const FPBDLevel& L = S->Level;
	if (S->bRaceOn || L.RaceStart.Num() < 2 || L.RaceRings.IsEmpty()) return;
	for (int32 I = 0; I < 2; I++)
	{
		const FIntPoint T = L.RaceStart[I];
		Cats[I]->PlaceOn(T, StandHeight(L, T.X, T.Y));
		Cats[I]->SetActorRotation(FRotator::ZeroRotator);
	}
	S->RaceProg = { 0, 0 };
	S->RaceWinner = -1;
	S->RaceGoAt = S->GetServerWorldTimeSeconds() + 3;
	S->bRaceOn = true;
	S->Toast(TEXT("Along the fence, onto the barrel, up the woodshed, over the rooftops and back down. Touch every ring in order!"));
}
