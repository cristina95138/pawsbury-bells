// The autopilot: plays the game from a script, to prove each chapter can be finished in one run.
// Start with -pbdlocal -pbdnosave -pbdauto=FILE (scripts are in unreal/Tests). It walks real routes,
// jumps, uses things and waits for the story, and writes PBDAUTO lines to the log, ending with
// PASS or FAIL (and why), then quits.
//
// Script lines (tiles are map coordinates; # starts a comment):
//   go C x,y x,y ...      cat C (0 Sunshine, 1 Daydream) starts walking through these points
//   goto C x,y ...        the same, and waits until it gets there
//   jumpgo C x,y ...      jump, then steer through the points (also waits)
//   leap C D x,y ...      run at the last point and jump when D tiles from it (a run-up; also waits)
//   goretry C x,y ...     like goto, but starts again if the night watch sends the cats back
//   hold C x,y / stop C   keep walking towards a point (to run in a treadwheel or push), or stop
//   jump C / use C        press jump or use
//   talk C                use, then keep pressing until the conversation is over
//   waitgo C / waitall    wait until cat C (or both) have arrived
//   wait S                wait S seconds
//   until COND [S]        wait until COND is true (fail after S seconds, 40 by default)
//   expect COND           fail unless COND is true
//   log TEXT / end        write to the log / finish with PASS
// Conditions: NAME OP NUMBER with OP one of = != < > <= >=, or carryC=KIND. Names: pieces fish
// talkedN dialog gateA..gateD levers door ch1 night padlock ch2 ch3started mill lantern ch3 race
// loft crates hoist needlegood raceon caught raftzN xC yC hC (feet height in tiles).
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/FileHelper.h"
#include "PBDCat.h"
#include "PBDCrate.h"
#include "PBDGameMode.h"
#include "PBDGameState.h"

void APBDGameMode::LoadAutopilot(const FString& File)
{
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		UE_LOG(LogTemp, Display, TEXT("PBDAUTO FAIL could not read %s"), *File);
		return;
	}
	for (FString L : Lines)
	{
		int32 Hash;
		if (L.FindChar(TEXT('#'), Hash)) L.LeftInline(Hash);
		L.TrimStartAndEndInline();
		if (!L.IsEmpty()) Auto.Lines.Add(L);
	}
	Auto.bOn = true;
	Auto.StepStart = GetWorld()->GetTimeSeconds();
	UE_LOG(LogTemp, Display, TEXT("PBDAUTO loaded %d steps from %s"), Auto.Lines.Num(), *File);
}

float APBDGameMode::AutoValue(const FString& Name) const
{
	const APBDGameState* S = GS();
	auto CatAt = [&](int32 I) { return Cats.IsValidIndex(I) ? Cats[I].Get() : nullptr; };
	if (Name == TEXT("pieces")) return S->Pieces;
	if (Name == TEXT("fish")) return S->Fish;
	if (Name.StartsWith(TEXT("talked"))) return S->Talked.Contains(FCString::Atoi(*Name.Mid(6)));
	if (Name == TEXT("dialog")) return S->InDialog();
	if (Name.StartsWith(TEXT("gate")) && Name.Len() == 5) return (S->GatesOpen >> (Name[4] - TEXT('A'))) & 1;
	if (Name == TEXT("levers")) return S->bLeversDone;
	if (Name == TEXT("door")) return S->TowerDoorOpen();
	if (Name == TEXT("ch1")) return S->bChapter1Done;
	if (Name == TEXT("night")) return S->NightStartAt >= 0;
	if (Name == TEXT("padlock")) return S->PadlockOpen();
	if (Name == TEXT("ch2")) return S->bChapter2Done;
	if (Name == TEXT("ch3started")) return S->bChapter3Started;
	if (Name == TEXT("mill")) return S->MillP;
	if (Name == TEXT("lantern")) return S->LanternState;
	if (Name == TEXT("ch3")) return S->bChapter3Done;
	if (Name == TEXT("race")) return S->bRaceDone;
	if (Name == TEXT("loft")) return S->bLoftDone;
	if (Name == TEXT("hoist")) return S->HoistH;
	if (Name == TEXT("needlegood")) return S->Needle() > S->Level.NeedleGreen.X + 0.03f && S->Needle() < S->Level.NeedleGreen.Y - 0.03f;
	if (Name == TEXT("raceon")) return S->bRaceOn;
	if (Name == TEXT("caught")) return Auto.Caught;
	if (Name == TEXT("crates")) { int32 N = 0; for (TActorIterator<APBDCrate> It(GetWorld()); It; ++It) N++; return N; }
	if (Name.StartsWith(TEXT("raftz"))) return S->Level.Rafts.IsValidIndex(FCString::Atoi(*Name.Mid(5))) ? S->Level.RaftPos(FCString::Atoi(*Name.Mid(5)), S->NightTime()).Y : -1.f;
	if (Name.Len() == 2 && (Name[0] == TEXT('x') || Name[0] == TEXT('y') || Name[0] == TEXT('h')))
		if (const APBDCat* C = CatAt(Name[1] - TEXT('0')))
			return Name[0] == TEXT('x') ? C->GetActorLocation().X / PBD_TILE : Name[0] == TEXT('y') ? C->GetActorLocation().Y / PBD_TILE : C->FeetZ() / PBD_TILE;
	return 0;
}

bool APBDGameMode::AutoCond(const FString& Cond) const
{
	FString Name, Value;
	if (Cond.StartsWith(TEXT("carry")) && Cond.Split(TEXT("="), &Name, &Value))
	{
		const int32 I = FCString::Atoi(*Name.Mid(5));
		return Cats.IsValidIndex(I) && Cats[I]->Carry == Value;
	}
	static const TCHAR* Ops[] = { TEXT("<="), TEXT(">="), TEXT("!="), TEXT("<"), TEXT(">"), TEXT("=") };
	for (const TCHAR* Op : Ops)
		if (Cond.Split(Op, &Name, &Value))
		{
			const float A = AutoValue(Name.TrimStartAndEnd()), B = FCString::Atof(*Value);
			const FString O(Op);
			return O == TEXT("<=") ? A <= B : O == TEXT(">=") ? A >= B : O == TEXT("!=") ? FMath::Abs(A - B) > 0.001f
				: O == TEXT("<") ? A < B : O == TEXT(">") ? A > B : FMath::Abs(A - B) < 0.001f;
		}
	return AutoValue(Cond) != 0;
}

void APBDGameMode::AutoFinish(bool bPass, const FString& Why)
{
	FString Where;
	for (const APBDCat* C : Cats) Where += FString::Printf(TEXT(" %s at %.1f,%.1f h%.2f;"), *C->CatName(), C->GetActorLocation().X / PBD_TILE, C->GetActorLocation().Y / PBD_TILE, C->FeetZ() / PBD_TILE);
	UE_LOG(LogTemp, Display, TEXT("PBDAUTO %s after %.0f s%s %s"), bPass ? TEXT("PASS") : TEXT("FAIL"), GetWorld()->GetTimeSeconds(), *Where, *Why);
	Auto.bOn = false;
	UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
}

void APBDGameMode::AutoTick(float Dt)
{
	if (!Auto.bOn || Cats.Num() != 2) return;
	const float Now = GetWorld()->GetTimeSeconds();

	// the night watch sends both cats back to the gate: paths marked "retry" start over
	for (int32 I = 0; I < 2; I++)
	{
		FAutoCat& A = Auto.Cat[I];
		APBDCat* C = Cats[I];
		const FVector P = C->GetActorLocation();
		if (!A.LastPos.IsZero() && FVector::Dist2D(P, A.LastPos) > 250 && GS()->NightStartAt >= 0 && Now - Auto.CaughtAt > 1)
		{
			Auto.Caught++;
			Auto.CaughtAt = Now;
			// carry on from the nearest point of the route (the cats are back at the keep gate)
			for (int32 K = 0; K < 2; K++)
			{
				FAutoCat& B = Auto.Cat[K];
				if (!B.bRetry || B.Full.IsEmpty()) continue;
				const FVector2D Here(Cats[K]->GetActorLocation().X / PBD_TILE, Cats[K]->GetActorLocation().Y / PBD_TILE);
				int32 Near = 0;
				for (int32 Q = 1; Q < B.Full.Num(); Q++) if (FVector2D::Distance(B.Full[Q], Here) < FVector2D::Distance(B.Full[Near], Here)) Near = Q;
				B.Path.Reset();
				for (int32 Q = Near; Q < B.Full.Num(); Q++) B.Path.Add(B.Full[Q]);
				B.ProgressAt = Now;
			}
		}
		A.LastPos = P;
		// nobody can move during the bell's magic, a conversation or the race countdown: that is not being stuck
		if (GS()->InCine() || GS()->InDialog() || GS()->InRaceCountdown()) A.ProgressAt = Now;
		// steer towards the next point; a point is reached within a fifth of a tile
		FVector2D Want = FVector2D::ZeroVector;
		if (!A.Path.IsEmpty())
		{
			const FVector2D T = A.Path[0] * PBD_TILE, D = T - FVector2D(P.X, P.Y);
			if (A.LeapAt > 0 && A.Path.Num() == 1 && D.Size() < A.LeapAt * PBD_TILE && C->GetCharacterMovement()->IsMovingOnGround()) { C->PressJump(); A.LeapAt = 0; }
			if (D.Size() < 20) { A.Path.RemoveAt(0); A.ProgressAt = Now; }
			else Want = D.GetSafeNormal();
			if (D.Size() < A.Best - 10) { A.Best = D.Size(); A.ProgressAt = Now; }
			// at the end of a route the cat stops, as a careful player would before jumping or using something
			if (A.Path.IsEmpty()) { A.Best = 1e9f; A.bRetry = false; if (C->GetCharacterMovement()->IsMovingOnGround()) C->GetCharacterMovement()->StopMovementImmediately(); }
		}
		else if (A.bHold) Want = (A.HoldAt * PBD_TILE - FVector2D(P.X, P.Y)).GetSafeNormal();
		if (!Want.IsZero())
		{
			// the cat's camera follows where it walks, so treadwheels and jumps behave as for a player
			C->CamYaw = FMath::RadiansToDegrees(FMath::Atan2(Want.Y, Want.X));
			C->Drive(FVector2D(0, 1), 0, 0, Dt);
		}
	}

	// run the script until a step has to wait
	for (int32 Guard = 0; Guard < 50 && Auto.bOn; Guard++)
	{
		if (!Auto.Lines.IsValidIndex(Auto.Step)) { AutoFinish(true, TEXT("end of script")); return; }
		const FString& Line = Auto.Lines[Auto.Step];
		TArray<FString> W;
		Line.ParseIntoArrayWS(W);
		const FString Cmd = W[0];
		const int32 CI = W.Num() > 1 ? FMath::Clamp(FCString::Atoi(*W[1]), 0, 1) : 0;
		APBDCat* C = Cats[CI];
		FAutoCat& A = Auto.Cat[CI];
		auto Points = [&](int32 From)
		{
			TArray<FVector2D> Out;
			for (int32 K = From; K < W.Num(); K++)
			{
				FString X, Y;
				if (W[K].Split(TEXT(","), &X, &Y)) Out.Add(FVector2D(FCString::Atof(*X), FCString::Atof(*Y)));
			}
			return Out;
		};
		auto Next = [&]() { Auto.Step++; Auto.StepStart = Now; Auto.Pressed = false; };
		const float Age = Now - Auto.StepStart;
		if (!Auto.bLogged) { UE_LOG(LogTemp, Display, TEXT("PBDAUTO %.1f step %d: %s"), Now, Auto.Step + 1, *Line); Auto.bLogged = true; }
		auto Done = [&]() { Next(); Auto.bLogged = false; };

		if (Cmd == TEXT("leap"))
		{
			if (!Auto.Pressed) { A.Path = A.Full = Points(3); A.LeapAt = FCString::Atof(*W[2]); A.bRetry = false; A.bHold = false; A.Best = 1e9f; A.ProgressAt = Now; Auto.Pressed = true; }
			if (A.Path.IsEmpty()) { Done(); continue; }
			if (Now - A.ProgressAt > 6) { AutoFinish(false, FString::Printf(TEXT("stuck on step %d: %s"), Auto.Step + 1, *Line)); return; }
			return;
		}
		if (Cmd == TEXT("go") || Cmd == TEXT("goto") || Cmd == TEXT("jumpgo") || Cmd == TEXT("goretry"))
		{
			if (!Auto.Pressed)
			{
				A.Path = A.Full = Points(2);
				A.bRetry = Cmd == TEXT("goretry");
				A.bHold = false;
				A.Best = 1e9f;
				A.ProgressAt = Now;
				if (Cmd == TEXT("jumpgo")) C->PressJump();
				Auto.Pressed = true;
			}
			if (Cmd == TEXT("go")) { Done(); continue; }
			if (A.Path.IsEmpty()) { Done(); continue; }
			const float Patience = A.bRetry ? 25.f : 6.f;
			if (Now - A.ProgressAt > Patience) { AutoFinish(false, FString::Printf(TEXT("stuck on step %d: %s"), Auto.Step + 1, *Line)); return; }
			return;
		}
		if (Cmd == TEXT("hold")) { A.Path.Empty(); A.bHold = true; const TArray<FVector2D> P = Points(2); if (P.Num()) A.HoldAt = P[0]; Done(); continue; }
		if (Cmd == TEXT("stop")) { A.Path.Empty(); A.bHold = false; Done(); continue; }
		if (Cmd == TEXT("jump")) { C->PressJump(); Done(); continue; }
		if (Cmd == TEXT("use")) { Interact(C); Done(); continue; }
		if (Cmd == TEXT("talk"))
		{
			if (!Auto.Pressed) { Interact(C); Auto.Pressed = true; Auto.LastPress = Now; if (!GS()->InDialog()) { AutoFinish(false, TEXT("nobody to talk to: ") + Line); return; } return; }
			if (!GS()->InDialog()) { Done(); continue; }
			if (Now - Auto.LastPress > 0.3f) { Interact(C); Auto.LastPress = Now; }
			return;
		}
		if (Cmd == TEXT("waitgo")) { if (A.Path.IsEmpty()) { Done(); continue; } if (Now - A.ProgressAt > 6) { AutoFinish(false, TEXT("stuck waiting for ") + C->CatName()); return; } return; }
		if (Cmd == TEXT("waitall")) { if (Auto.Cat[0].Path.IsEmpty() && Auto.Cat[1].Path.IsEmpty()) { Done(); continue; } return; }
		if (Cmd == TEXT("wait")) { if (Age >= FCString::Atof(*W[1])) { Done(); continue; } return; }
		if (Cmd == TEXT("until"))
		{
			if (AutoCond(W[1])) { Done(); continue; }
			const float Limit = W.Num() > 2 ? FCString::Atof(*W[2]) : 40.f;
			if (Age > Limit) { AutoFinish(false, FString::Printf(TEXT("timed out on step %d: %s (value %.2f)"), Auto.Step + 1, *Line, AutoValue(W[1].Left(W[1].Find(TEXT("="))).Replace(TEXT("<"), TEXT("")).Replace(TEXT(">"), TEXT("")).Replace(TEXT("!"), TEXT(""))))); return; }
			return;
		}
		if (Cmd == TEXT("expect")) { if (!AutoCond(W[1])) { AutoFinish(false, TEXT("expected ") + W[1]); return; } Done(); continue; }
		if (Cmd == TEXT("log")) { UE_LOG(LogTemp, Display, TEXT("PBDAUTO note: %s"), *Line.Mid(4)); Done(); continue; }
		if (Cmd == TEXT("end")) { AutoFinish(true, TEXT("end")); return; }
		AutoFinish(false, TEXT("unknown step: ") + Line);
		return;
	}
}
