// Chapter 3, the Moonlight Festival, run by the host. Follows the web version (index.html):
// startChapter3, timerTick (the hedge gate), seesawLand, millTick (the treadwheels), the Moon
// Lantern on the windmill gallery, and festivalTick (lighting the beacon on the hilltop).
#include "GameFramework/CharacterMovementComponent.h"
#include "PBDCat.h"
#include "PBDGameMode.h"
#include "PBDGameState.h"

namespace
{
	const TCHAR* LanternQuest = TEXT("Light the Moon Lantern");
}

void APBDGameMode::StartChapter3()
{
	APBDGameState* S = GS();
	if (S->bChapter3Started) return;
	S->bChapter3Started = true;
	const FIntPoint G = S->Level.SouthGate;
	if (S->Level.At(G.X, G.Y) == TEXT('V')) S->ChangeTile(G.X, G.Y, TEXT(','));
	S->Quests.AddUnique(LanternQuest);
	S->QuestPopup(TEXT("New quest"), LanternQuest);
	S->Toast(TEXT("The south gate in Cottage Lane creaks open. To the Whispering Wood!"));
	SaveNow();
}

void APBDGameMode::WoodTick(float Dt)
{
	APBDGameState* S = GS();
	const FPBDLevel& L = S->Level;
	const float Now = S->GetServerWorldTimeSeconds();
	// chapter 3 begins a few moments after the magpie's treasures come home
	if (S->bChapter2Done && !S->bChapter3Started && Now - S->Chapter2DoneAt > 6) StartChapter3();
	if (!S->bChapter3Started) return;

	// the timer stone holds the hedge gate open for a moment after a cat steps off
	for (APBDCat* C : Cats)
		if (L.At(C->Tile().X, C->Tile().Y) == TEXT('d') && C->GetCharacterMovement()->IsMovingOnGround() && C->FeetZ() < 40) TimerT = L.TimerTime;
	TimerT = FMath::Max(0.f, TimerT - Dt);

	// the treadwheels: both cats running at once turn the windmill's sails
	if (S->MillP < 1)
	{
		int32 Spinning = 0;
		for (APBDCat* C : Cats) if (C->bOnWheel) Spinning++;
		S->MillP = FMath::Clamp(S->MillP + (Spinning == 2 ? Dt / L.MillTime : -Dt / 8), 0.f, 1.f);
		if (Spinning == 1 && !bToldWheel)
		{
			bToldWheel = true;
			S->Toast(TEXT("One wheel alone will not budge the sails. Both of you, run together!"));
		}
		if (S->MillP >= 1)
		{
			S->LanternState = 1;
			S->Burst(FPBDLevel::TileCentre(L.LanternSpot.X, L.LanternSpot.Y, 220), FLinearColor(1.f, 0.84f, 0.42f), 24);
			S->Toast(TEXT("The sails turn! The Moon Lantern swings out onto the gallery."));
			SaveNow();
		}
	}

	// the Moon Lantern, out on the windmill's high gallery
	if (S->LanternState == 1)
		for (APBDCat* C : Cats)
		{
			const float Gallery = L.SurfaceOf(L.At(L.LanternSpot.X, L.LanternSpot.Y)) * PBD_TILE;
			if (C->Carry.IsEmpty() && FVector::Dist2D(C->GetActorLocation(), FPBDLevel::TileCentre(L.LanternSpot.X, L.LanternSpot.Y)) < 60 && FMath::Abs(C->FeetZ() - Gallery) < 40)
			{
				C->Carry = TEXT("lantern");
				S->LanternState = 2;
				S->Toast(FString::Printf(TEXT("%s has the Moon Lantern! Carry it to the hilltop beacon, together."), *C->CatName()));
				break;
			}
		}

	// both cats at the beacon with the lantern: the festival begins, and chapter 3 is done
	if (S->LanternState == 2)
	{
		APBDCat* Carrier = Cats[0]->Carry == TEXT("lantern") ? Cats[0].Get() : Cats[1]->Carry == TEXT("lantern") ? Cats[1].Get() : nullptr;
		const FVector Beacon = FPBDLevel::TileCentre(L.Beacon.X, L.Beacon.Y);
		if (Carrier && FVector::Dist2D(Cats[0]->GetActorLocation(), Beacon) < 190 && FVector::Dist2D(Cats[1]->GetActorLocation(), Beacon) < 190)
		{
			Carrier->Carry.Reset();
			S->LanternState = 3;
			S->FestivalAt = Now;
			S->bChapter3Done = true;
			CompleteQuest(LanternQuest);
			S->Toast(TEXT("The Moon Lantern blazes on the hilltop. The festival begins!"));
			SaveNow();
		}
	}
}

void APBDGameMode::OnCatLanded(APBDCat* C, float FallSpeed)
{
	// a cat landing hard on one end of a seesaw launches whoever stands on the other end
	APBDGameState* S = GS();
	if (!S || Cats.Num() != 2 || FallSpeed > -250) return;
	const FPBDLevel& L = S->Level;
	APBDCat* Other = Cats[1 - C->Id];
	for (const TPair<FIntPoint, FIntPoint>& Pair : L.Seesaws)
	{
		const bool bA = C->Tile() == Pair.Key, bB = C->Tile() == Pair.Value;
		if (!bA && !bB) continue;
		const FIntPoint Far = bA ? Pair.Value : Pair.Key;
		const int32 Index = L.Seesaws.IndexOfByKey(Pair);
		if (S->SeesawKickAt.Num() < L.Seesaws.Num()) S->SeesawKickAt.SetNumZeroed(L.Seesaws.Num());
		S->SeesawKickAt[Index] = S->GetServerWorldTimeSeconds();
		if (Other->Tile() == Far && Other->GetCharacterMovement()->IsMovingOnGround() && Other->FeetZ() < 30)
		{
			Other->LaunchCharacter(FVector(0, 0, L.LaunchV * PBD_TILE), false, true);
			S->Burst(FPBDLevel::TileCentre(Far.X, Far.Y, 30), FLinearColor(1.f, 0.95f, 0.82f), 10);
			if (!ToldLaunch.Contains(Other->Id))
			{
				ToldLaunch.Add(Other->Id);
				S->Toast(FString::Printf(TEXT("Boing! Steer %s onto the high ground while in the air!"), *Other->CatName()));
			}
		}
		else if (!ToldSeesaw.Contains(C->Id))
		{
			ToldSeesaw.Add(C->Id);
			S->Toast(FString::Printf(TEXT("Thunk. %s needs to stand on the other end to be launched."), *Other->CatName()));
		}
		return;
	}
}
