// Chapter 2, the night at the Old Keep, run by the host. Follows the web version (index.html):
// cineTick (night falls), nightTick and canSee (the night watch), rescueFromWater, turnLock,
// and the magpie in the treasure room.
#include "PBDCat.h"
#include "PBDGameMode.h"
#include "PBDGameState.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
	const TCHAR* PadlockQuest = TEXT("Open the magpie's giant padlock");
	constexpr float MagicTime = 6.6f, LockWindow = 1.5f, CaughtAfter = 0.35f;
}

void APBDGameMode::NightTick(float Dt)
{
	APBDGameState* S = GS();
	const FPBDLevel& L = S->Level;
	const float Now = S->GetServerWorldTimeSeconds();

	// the bell's magic ends: night falls, and the gate to the Old Keep swings open
	if (S->bChapter1Done && S->NightStartAt < 0 && Now - S->BellRungAt > MagicTime)
	{
		S->NightStartAt = Now;
		for (int32 Y = 0; Y < L.H; Y++)
			for (int32 X = 0; X < L.W; X++)
				if (L.At(X, Y) == TEXT('X')) S->ChangeTile(X, Y, TEXT(','));
		S->Quests.AddUnique(PadlockQuest);
		S->QuestPopup(TEXT("New quest"), PadlockQuest);
		S->Toast(TEXT("Night falls... and a magpie flutters off toward the old keep!"));
		SaveNow();
	}
	if (S->NightStartAt < 0) return;

	// the night watch: a cat seen for a moment in the keep is sent back to the gate
	uint8 Seeing = 0;
	for (int32 G = 0; G < L.Guards.Num(); G++)
	{
		float Yaw = 0;
		const FVector2D P = L.GuardPos(G, S->NightTime(), Yaw);
		for (APBDCat* C : Cats)
			if (L.ZoneAt(C->Tile().X, C->Tile().Y) == 6 && CanSee(P, Yaw, C)) Seeing |= 1 << G;
	}
	S->GuardsSeeing = Seeing;
	CaughtT = Seeing ? CaughtT + Dt : FMath::Max(0.f, CaughtT - Dt * 2);
	if (CaughtT > CaughtAfter)
	{
		CaughtT = 0;
		for (int32 I = 0; I < 2 && I < L.KeepSpawn.Num(); I++)
		{
			Cats[I]->PlaceOn(L.KeepSpawn[I], 0);
			Cats[I]->SetActorRotation(FRotator::ZeroRotator);
		}
		S->Toast(TEXT("Spotted by the night watch! Back to the gate."));
	}

	// a cat that misses a raft splashes into the cellar and scrambles back onto the nearest stones
	for (APBDCat* C : Cats)
	{
		const FIntPoint T = C->Tile();
		if (L.At(T.X, T.Y) != TEXT('~') || L.ZoneAt(T.X, T.Y) != 7 || C->FeetZ() > -15 || L.Docks.IsEmpty()) continue;
		FIntPoint Best = L.Docks[0];
		for (const FIntPoint D : L.Docks)
			if (FVector::Dist2D(FPBDLevel::TileCentre(D.X, D.Y), C->GetActorLocation()) < FVector::Dist2D(FPBDLevel::TileCentre(Best.X, Best.Y), C->GetActorLocation())) Best = D;
		C->PlaceOn(Best, 0);
		S->Burst(FPBDLevel::TileCentre(Best.X, Best.Y, 20), FLinearColor(0.62f, 0.85f, 0.69f), 14);
		S->Toast(FString::Printf(TEXT("Splash! %s scrambles back onto the stones."), *C->CatName()));
	}
}

bool APBDGameMode::CanSee(const FVector2D& Guard, float Yaw, const APBDCat* C) const
{
	// as canSee() in the web version: within the lantern's reach and angle, not hiding in tall grass,
	// and nothing in between (walls, houses, trees, barrels...)
	const FPBDLevel& L = GS()->Level;
	const FVector2D Cat(C->GetActorLocation().X / PBD_TILE, C->GetActorLocation().Y / PBD_TILE);
	const FVector2D D = Cat - Guard;
	if (D.Size() > L.ViewLen) return false;
	const float A = FMath::FindDeltaAngleRadians(FMath::DegreesToRadians(Yaw), FMath::Atan2(D.Y, D.X));
	if (FMath::Abs(A) > L.ViewAng) return false;
	if (L.At(C->Tile().X, C->Tile().Y) == TEXT('g') && C->GetCharacterMovement()->IsMovingOnGround()) return false;
	for (float S = 0.15f; S < 0.95f; S += 0.1f)
	{
		const FVector2D P = Guard + D * S;
		int32 Unused;
		if (L.SightBlock.FindChar(L.At(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y)), Unused)) return false;
	}
	return true;
}

bool APBDGameMode::TryPadlock(APBDCat* C)
{
	APBDGameState* S = GS();
	const FPBDLevel& L = S->Level;
	FIntPoint Lock(-1, -1);
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
			if (L.At(X, Y) == TEXT('G') && FVector::Dist2D(FPBDLevel::TileCentre(X, Y), C->GetActorLocation()) < 175) Lock = FIntPoint(X, Y); // a big lock: diagonal neighbours reach it too
	if (Lock.X < 0) return false;
	if (C->Carry != TEXT("gkey"))
	{
		S->Toast(TEXT("A giant golden padlock with two keyholes. You need a giant key each."));
		return true;
	}
	const float Now = S->GetServerWorldTimeSeconds();
	LockTurnedAt[C->Id] = Now;
	if (Cats[0]->Carry == TEXT("gkey") && Cats[1]->Carry == TEXT("gkey") && FMath::Abs(LockTurnedAt[0] - LockTurnedAt[1]) < LockWindow)
	{
		S->ChangeTile(Lock.X, Lock.Y, TEXT('U'));
		for (APBDCat* Cat : Cats) Cat->Carry.Reset();
		S->Burst(FPBDLevel::TileCentre(Lock.X, Lock.Y, 120), FLinearColor(0.95f, 0.76f, 0.3f), 30);
		S->Toast(TEXT("Clunk! The giant padlock falls open!"));
		CompleteQuest(PadlockQuest);
	}
	else S->Toast(TEXT("Click! One key turned. Both keys have to turn at the same moment!"));
	return true;
}

void APBDGameMode::FinishChapter2()
{
	APBDGameState* S = GS();
	if (S->bChapter2Done) return;
	S->bChapter2Done = true;
	S->Chapter2DoneAt = S->GetServerWorldTimeSeconds();
	for (int32 I = 0; I < 4; I++)
		S->Burst(FPBDLevel::TileCentre(45, 25, 80) + FVector(FMath::FRandRange(-150.f, 150.f), FMath::FRandRange(-60.f, 60.f), I * 30), FLinearColor(1.f, 0.82f, 0.4f), 22);
	S->Toast(TEXT("Magnolia gives back all of Pawsbury's treasures!"));
	S->QuestPopup(TEXT("Chapter 2 complete"), TEXT("The Night of the Magpie"));
	SaveNow();
}
