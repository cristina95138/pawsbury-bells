// Chapter 1, "The Bell of Pawsbury", run by the host: collectibles, villagers and their quests,
// pressure stones and gates, crates, the levers, the tower door and the bell. Follows the web
// version (index.html): pickUp, interact, openDialog, advance, pushCrate, updateGates and update.
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "PBDCat.h"
#include "PBDCrate.h"
#include "PBDGameMode.h"
#include "PBDGameState.h"

namespace
{
	constexpr float LeverWindow = 1.5f;
	const FLinearColor GoldCol(1.f, 0.8f, 0.3f), BlueCol(0.6f, 0.85f, 1.f), CreamCol(1.f, 0.93f, 0.8f);
}

void APBDGameMode::SpawnCrates(const TArray<FIntPoint>& Tiles, const TArray<FIntPoint>& Homes)
{
	for (int32 I = 0; I < Tiles.Num(); I++)
	{
		const FIntPoint T = Tiles[I];
		// the ice blocks of Frostfall Pond belong to a later chapter
		if (GS()->Level.ZoneAt(Homes[I].X, Homes[I].Y) > 5) continue;
		APBDCrate* K = GetWorld()->SpawnActor<APBDCrate>(FPBDLevel::TileCentre(T.X, T.Y, 42), FRotator::ZeroRotator);
		if (!K) continue;
		K->Tile = K->From = T;
		K->Home = Homes[I];
	}
}

void APBDGameMode::StoryTick(float Dt)
{
	APBDGameState* S = GS();
	if (!S || Cats.Num() != 2) return;
	const FPBDLevel& L = S->Level;
	const float Now = GetWorld()->GetTimeSeconds();

	for (APBDCat* C : Cats)
	{
		const FIntPoint T = C->Tile();
		const bool bLow = C->FeetZ() < 50;
		// collectibles
		for (int32 I = 0; I < L.Items.Num(); I++)
		{
			if (!S->ItemInPlay(I) || S->Taken(I)) continue;
			const FPBDItem& It = L.Items[I];
			const float Surf = L.SurfaceOf(L.At(It.X, It.Y)) * PBD_TILE;
			if (FVector::Dist2D(C->GetActorLocation(), FPBDLevel::TileCentre(It.X, It.Y)) < 50 && FMath::Abs(C->FeetZ() - Surf) < 60) PickUp(C, I);
		}
		// the tower key opens the tower door
		if (C->Carry == TEXT("key"))
			for (const FIntPoint D : { FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
			{
				const FIntPoint Door = T + D;
				if (L.At(Door.X, Door.Y) == TEXT('+') && FVector::Dist2D(C->GetActorLocation(), FPBDLevel::TileCentre(Door.X, Door.Y)) < 85)
				{
					S->ChangeTile(Door.X, Door.Y, TEXT('/'));
					C->Carry.Reset();
					S->Burst(FPBDLevel::TileCentre(Door.X, Door.Y, 100), GoldCol, 14);
					S->Toast(TEXT("The tower door creaks open!"));
					CompleteQuest(TEXT("Open the bell tower door"));
					break;
				}
			}
		// Daydream pushes crates; Sunshine is told they are too heavy
		const FVector Acc = C->GetCharacterMovement()->GetCurrentAcceleration();
		APBDCrate* Against = nullptr;
		FIntPoint Dir(0, 0);
		if (Acc.Size2D() > 10 && bLow && C->GetCharacterMovement()->IsMovingOnGround())
		{
			Dir = FMath::Abs(Acc.X) > FMath::Abs(Acc.Y) ? FIntPoint(FMath::Sign(Acc.X), 0) : FIntPoint(0, FMath::Sign(Acc.Y));
			for (TActorIterator<APBDCrate> It(GetWorld()); It; ++It)
			{
				const FVector D = It->GetActorLocation() - C->GetActorLocation();
				const float Along = D.X * Dir.X + D.Y * Dir.Y, Across = FMath::Abs(D.X * Dir.Y + D.Y * Dir.X);
				if (Along > 0 && Along < 42 + C->GetSimpleCollisionRadius() + 16 && Across < 45) { Against = *It; break; }
			}
		}
		float& Push = PushTime.FindOrAdd(C->Id);
		if (Against && C->Id == 1)
		{
			// line Daydream up behind the crate, so she keeps pushing it straight instead of sliding off its corner
			const FVector D = Against->GetActorLocation() - C->GetActorLocation();
			const FVector Side = Dir.X ? FVector(0, D.Y, 0) : FVector(D.X, 0, 0);
			C->AddActorWorldOffset(Side * FMath::Min(1.f, Dt * 10), true);
			if (!Against->Moving())
			{
				Push += Dt;
				if (Push > 0.22f) { Push = 0; Against->Push(Dir.X, Dir.Y); }
			}
		}
		else Push = 0;
		// bumping into something: a hint, as in the web version
		float& Bump = BumpTime.FindOrAdd(C->Id);
		const bool bStuck = Acc.Size2D() > 10 && C->GetVelocity().Size2D() < 30 && C->GetCharacterMovement()->IsMovingOnGround();
		Bump = bStuck ? Bump + Dt : 0;
		if (Bump > 0.45f && Now > HintUntil.FindOrAdd(C->Id))
		{
			const FIntPoint Ahead = T + (Dir.X || Dir.Y ? Dir : FIntPoint(FMath::Sign(Acc.X), 0));
			const TCHAR Ch = L.At(Ahead.X, Ahead.Y);
			const FString Other = Cats[1 - C->Id]->CatName();
			FString Hint;
			if (Against && C->Id == 0) Hint = TEXT("Too heavy for little Sunshine! Daydream can push crates.");
			else if (Ch == TEXT('o') && C->Id == 1) Hint = TEXT("Daydream is too big for the cat-flap. Sunshine can squeeze through!");
			else if (Ch == TEXT('Y')) Hint = TEXT("A heavy portcullis. Pull both levers in the market at the same time!");
			else if (Ch == TEXT('+')) Hint = TEXT("The tower door is locked. Brother Thistle might know where the key went.");
			else if (Ch == TEXT('~')) Hint = TEXT("Cats and water do not mix. Maybe a crate could make a bridge?");
			else if (Ch == TEXT('^') && C->FeetZ() < 60) Hint = FString::Printf(TEXT("Too high! Jump onto %s's back first, or ask for a pull-up."), *Other);
			else if (Ch >= TEXT('A') && Ch <= TEXT('D')) Hint = TEXT("This gate opens while something heavy sits on the stone of the same colour.");
			if (!Hint.IsEmpty()) { S->Toast(Hint); HintUntil.Add(C->Id, Now + 6); }
			Bump = 0;
		}
	}

	// pressure stones hold their gates open; a gate also stays open while something stands in it
	auto Occupied = [&](int32 X, int32 Y)
	{
		for (APBDCat* C : Cats) if (C->Tile() == FIntPoint(X, Y) && C->FeetZ() < 50) return true;
		for (TActorIterator<APBDCrate> It(GetWorld()); It; ++It) if (It->Tile == FIntPoint(X, Y)) return true;
		return false;
	};
	uint8 Open = 0;
	for (int32 G = 0; G < 4; G++)
	{
		const TCHAR Plate = TEXT('a') + G, Gate = TEXT('A') + G;
		int32 Plates = 0, Down = 0;
		bool bHold = false;
		for (int32 Y = 0; Y < L.H; Y++)
			for (int32 X = 0; X < L.W; X++)
			{
				const TCHAR Ch = L.At(X, Y);
				if (Ch == Plate) { Plates++; if (Occupied(X, Y)) Down++; }
				else if (Ch == Gate)
					for (APBDCat* C : Cats)
						if (FMath::Abs(C->GetActorLocation().X - X * PBD_TILE) < 50 + 26 && FMath::Abs(C->GetActorLocation().Y - Y * PBD_TILE) < 50 + 26) bHold = true;
			}
		const bool bWas = (S->GatesOpen >> G) & 1;
		const bool bHeld = G == 3 ? TimerT > 0 : (Plates > 0 && Down == Plates);
		if (bHeld || (bWas && bHold)) Open |= 1 << G;
	}
	S->GatesOpen = Open;

	// both cats on the dais beneath the bell
	int32 OnDais = 0;
	for (APBDCat* C : Cats) if (L.At(C->Tile().X, C->Tile().Y) == TEXT('>') && C->GetCharacterMovement()->IsMovingOnGround()) OnDais++;
	if (OnDais == 2 && !S->InDialog() && !S->bChapter1Done)
	{
		if (S->Pieces >= 3)
		{
			S->bChapter1Done = true;
			S->BellRungAt = S->GetServerWorldTimeSeconds();
			for (int32 I = 0; I < 4; I++) S->Burst(Cats[0]->GetActorLocation() + FVector(FMath::FRandRange(-100.f, 100.f), FMath::FRandRange(-100.f, 100.f), 150 + I * 40), GoldCol, 24);
			S->Toast(TEXT("BONG! The bell of Pawsbury rings again!"));
			S->QuestPopup(TEXT("Chapter 1 complete"), TEXT("The Bell of Pawsbury"));
			SaveNow();
		}
		else if (!bDaisWarned)
		{
			S->Toast(FString::Printf(TEXT("The bell needs all three pieces. You have %d."), S->Pieces));
			bDaisWarned = true;
		}
	}
	else if (OnDais < 2) bDaisWarned = false;
	NightTick(Dt);
	WoodTick(Dt);
	ChallengeTick(Dt);
}

void APBDGameMode::PickUp(APBDCat* C, int32 Item)
{
	APBDGameState* S = GS();
	const FPBDItem& It = S->Level.Items[Item];
	const FString Name = C->CatName();
	const FVector At = FPBDLevel::TileCentre(It.X, It.Y, S->Level.SurfaceOf(S->Level.At(It.X, It.Y)) * PBD_TILE + 40);
	if (It.Kind == TEXT("piece"))
	{
		S->TakenItems[Item] = 1;
		S->Pieces++;
		S->Burst(At, GoldCol, 24);
		S->Toast(FString::Printf(TEXT("%s found a bell piece! (%d/3)"), *Name, S->Pieces));
		if (S->Pieces == 3) CompleteQuest(TEXT("Find the three bell pieces"));
	}
	else if (It.Kind == TEXT("fish"))
	{
		S->TakenItems[Item] = 1;
		S->Fish++;
		S->Burst(At, BlueCol, 10);
		S->Toast(FString::Printf(TEXT("A fish treat! (%d/%d)"), S->Fish, S->FishTotal()));
	}
	else if (C->Carry.IsEmpty())
	{
		S->TakenItems[Item] = 1;
		C->Carry = It.Kind;
		S->Burst(At, CreamCol, 12);
		S->Toast(It.Kind == TEXT("key") ? FString::Printf(TEXT("%s picked up the tower key!"), *Name)
			: It.Kind == TEXT("gkey") ? FString::Printf(TEXT("%s found a giant golden key!"), *Name)
			: FString::Printf(TEXT("%s found Mother Pip's basket! Bring it back to the market."), *Name));
	}
	else if (!C->bToldFull)
	{
		C->bToldFull = true;
		S->Toast(FString::Printf(TEXT("%s's paws are full. Use or hand in what you're carrying first."), *Name));
	}
}

void APBDGameMode::CompleteQuest(const FString& Quest)
{
	APBDGameState* S = GS();
	if (S->QuestsDone.Contains(Quest)) return;
	S->Quests.Remove(Quest);
	S->QuestsDone.Add(Quest);
	S->QuestPopup(TEXT("Quest complete"), Quest);
}

bool APBDGameMode::QuestDone(const FString& Kind) const
{
	const APBDGameState* S = GS();
	if (Kind == TEXT("hen")) return S->bBasket;
	if (Kind == TEXT("dog")) return S->Pieces >= 3;
	if (Kind == TEXT("owl")) return S->TowerDoorOpen();
	if (Kind == TEXT("fox")) return S->bChapter3Done;
	if (Kind == TEXT("squirrel")) return S->bRaceDone;
	if (Kind == TEXT("badger")) return S->bLoftDone;
	return false;
}

void APBDGameMode::Interact(APBDCat* C)
{
	APBDGameState* S = GS();
	if (!S || Cats.Num() != 2) return;
	if (S->InCine()) return;
	if (S->InDialog()) { AdvanceDialog(); return; }
	const FPBDLevel& L = S->Level;
	for (int32 I = 0; I < L.Npcs.Num(); I++)
		if (FVector::Dist2D(FPBDLevel::TileCentre(L.Npcs[I].X, L.Npcs[I].Y), C->GetActorLocation()) < 130) { OpenDialog(I, C); return; }
	const TArray<FIntPoint> Levers = LeverTiles();
	for (int32 I = 0; I < Levers.Num(); I++)
		if (FVector::Dist2D(FPBDLevel::TileCentre(Levers[I].X, Levers[I].Y), C->GetActorLocation()) < 125) { PullLever(I); return; }
	if (TryCrank(C)) return;
	if (TryPadlock(C)) return;
	C->TryPullUp();
}

TArray<FIntPoint> APBDGameMode::LeverTiles() const
{
	TArray<FIntPoint> Out;
	const FPBDLevel& L = GS()->Level;
	for (int32 Y = 0; Y < L.H; Y++) for (int32 X = 0; X < L.W; X++) if (L.At(X, Y) == TEXT('y')) Out.Add(FIntPoint(X, Y));
	return Out;
}

void APBDGameMode::PullLever(int32 Index)
{
	APBDGameState* S = GS();
	if (S->bLeversDone) { S->Toast(TEXT("The levers are locked in place. The portcullis is open.")); return; }
	const float Now = S->GetServerWorldTimeSeconds();
	if (S->LeverPulledAt.Num() < LeverTiles().Num()) S->LeverPulledAt.SetNum(LeverTiles().Num());
	S->LeverPulledAt[Index] = Now;
	bool bAll = true;
	for (const float T : S->LeverPulledAt) if (Now - T >= LeverWindow || T <= 0) bAll = false;
	if (!bAll) { S->Toast(TEXT("The lever springs back... pull both levers at the same time!")); return; }
	S->bLeversDone = true;
	const FPBDLevel& L = S->Level;
	for (int32 Y = 0; Y < L.H; Y++)
		for (int32 X = 0; X < L.W; X++)
			if (L.At(X, Y) == TEXT('Y'))
			{
				S->ChangeTile(X, Y, TEXT('Z'));
				S->Burst(FPBDLevel::TileCentre(X, Y, 120), FLinearColor(0.9f, 0.86f, 0.77f), 16);
			}
	S->Toast(TEXT("Clank! The portcullis rises into the castle courtyard."));
}

bool APBDGameMode::WhenTrue(const FString& When, const TMap<FString, int32>& State) const
{
	if (When.IsEmpty()) return true;
	TArray<FString> Terms;
	When.ParseIntoArray(Terms, TEXT("&&"));
	for (FString Term : Terms)
	{
		Term.TrimStartAndEndInline();
		Term.RemoveFromStart(TEXT("s."));
		static const TCHAR* Ops[] = { TEXT("==="), TEXT("!=="), TEXT(">="), TEXT("<="), TEXT(">"), TEXT("<") };
		FString Name = Term, Op, Value;
		for (const TCHAR* O : Ops)
			if (Term.Split(O, &Name, &Value)) { Op = O; break; }
		Name.TrimStartAndEndInline();
		const int32 V = State.Contains(Name) ? State[Name] : 0, N = FCString::Atoi(*Value.TrimStartAndEnd());
		const bool bOk = Op.IsEmpty() ? V != 0 : Op == TEXT("===") ? V == N : Op == TEXT("!==") ? V != N : Op == TEXT(">=") ? V >= N : Op == TEXT("<=") ? V <= N : Op == TEXT(">") ? V > N : V < N;
		if (!bOk) return false;
	}
	return true;
}

void APBDGameMode::OpenDialog(int32 Index, APBDCat* C)
{
	APBDGameState* S = GS();
	const FPBDNpc& N = S->Level.Npcs[Index];
	bool bJustDelivered = false;
	if (N.Kind == TEXT("hen") && C->Carry == TEXT("basket"))
	{
		S->bBasket = true;
		C->Carry.Reset();
		S->Fish++;
		bJustDelivered = true;
		S->Burst(FPBDLevel::TileCentre(N.X, N.Y, 80), FLinearColor(1.f, 0.82f, 0.86f), 18);
		CompleteQuest(TEXT("Return Mother Pip's basket"));
	}
	else if (!N.Quest.IsEmpty() && !S->HasQuest(N.Quest) && !QuestDone(N.Kind) && IsQuestPorted(N.Quest))
	{
		S->Quests.Add(N.Quest);
		S->QuestPopup(TEXT("New quest"), N.Quest);
	}
	const TMap<FString, int32> State = {
		{ TEXT("pieces"), S->Pieces }, { TEXT("basket"), S->bBasket }, { TEXT("justDelivered"), bJustDelivered },
		{ TEXT("doorOpen"), S->TowerDoorOpen() }, { TEXT("night"), S->NightStartAt >= 0 }, { TEXT("ch3"), S->bChapter2Done }, { TEXT("race"), S->bRaceDone },
		{ TEXT("rope"), 0 }, { TEXT("loft"), S->bLoftDone }, { TEXT("mill"), S->MillP >= 1 }, { TEXT("duckJust"), 0 }, { TEXT("ducks"), 0 } };
	int32 Variant = 0;
	for (int32 I = 0; I < N.Talk.Num(); I++) if (WhenTrue(N.Talk[I].When, State)) { Variant = I; break; }
	S->DialogVariant = Variant;
	S->DialogLine = 0;
	S->DialogNpc = Index;
	S->Talked.AddUnique(Index);
	C->SetActorRotation(FRotator(0, (FPBDLevel::TileCentre(N.X, N.Y) - C->GetActorLocation()).Rotation().Yaw, 0));
}

bool APBDGameMode::IsQuestPorted(const FString& Quest) const
{
	// the side challenges (race, bunting, granary hoist) are not in this version yet
	return Quest != TEXT("Carry the bunting to the maypole");
}

void APBDGameMode::AdvanceDialog()
{
	APBDGameState* S = GS();
	S->DialogLine++;
	if (S->DialogLine < S->DialogLines().Num()) return;
	const FString Start = S->Level.Npcs.IsValidIndex(S->DialogNpc) ? S->Level.Npcs[S->DialogNpc].Start : FString();
	S->DialogNpc = -1;
	// the magpie gives everything back once her padlock is open: the end of chapter 2
	if (Start == TEXT("ch3") && S->PadlockOpen()) FinishChapter2();
	if (Start == TEXT("race")) StartRace();
	else if (Start == TEXT("rope"))
		S->Toast(TEXT("This challenge isn't in the Unreal version yet. It's coming soon!"));
}

void APBDGameMode::ResetCrates(APBDCat* C)
{
	APBDGameState* S = GS();
	const int32 Zone = S->Level.ZoneAt(C->Tile().X, C->Tile().Y);
	int32 N = 0;
	for (TActorIterator<APBDCrate> It(GetWorld()); It; ++It)
	{
		if (It->Moving() || S->Level.ZoneAt(It->Home.X, It->Home.Y) != Zone || It->Tile == It->Home) continue;
		bool bBlocked = false;
		for (APBDCat* Cat : Cats) if (Cat->Tile() == It->Home) bBlocked = true;
		if (bBlocked) continue;
		It->SendHome();
		N++;
	}
	S->Toast(N ? TEXT("The crates in this area are back where they started.") : TEXT("Nothing to reset here."));
}
