#include "PBDGameMode.h"
#include "Camera/CameraActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "SocketSubsystem.h"
#include "TimerManager.h"
#include "UnrealClient.h"
#include "EngineUtils.h"
#include "PBDCat.h"
#include "PBDCrate.h"
#include "PBDHUD.h"
#include "PBDPlayerController.h"
#include "PBDWorld.h"

APBDGameMode::APBDGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = APBDPlayerController::StaticClass();
	HUDClass = APBDHUD::StaticClass();
	GameStateClass = APBDGameState::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

void APBDGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Mode != EPBDMode::Title) { AutoTick(Dt); StoryTick(Dt); }
}

void APBDGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	const FString M = UGameplayStatics::ParseOption(Options, TEXT("pbdmode"));
	const TCHAR* Cmd = FCommandLine::Get();
	FString Unused;
	if (M == TEXT("host")) Mode = EPBDMode::Online;
	else if (M == TEXT("local") || FParse::Param(Cmd, TEXT("pbdlocal")) || FParse::Value(Cmd, TEXT("pbdat="), Unused)) Mode = EPBDMode::Local;
	bNewGame = UGameplayStatics::HasOption(Options, TEXT("pbdnew"));
}

void APBDGameMode::BeginPlay()
{
	Super::BeginPlay();
	APBDGameState* S = GS();
	S->Mode = Mode;
	if (!S->EnsureLevel()) return;
	const FPBDLevel& Level = S->Level;

	if (Mode == EPBDMode::Title)
	{
		// a view over the village behind the title screen
		TitleCamera = GetWorld()->SpawnActor<ACameraActor>(FVector(1800, 3600, 900), FRotator(-24, -100, 0));
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) ShowTitleView(It->Get());
		TestHooks();
		// -pbdplay, -pbdhost and -pbdjoin=ADDRESS go through the title menu's own choices
		const TCHAR* Cmd = FCommandLine::Get();
		FString JoinAt;
		const bool bPlay = FParse::Param(Cmd, TEXT("pbdplay")), bHost = FParse::Param(Cmd, TEXT("pbdhost")), bJoin = FParse::Value(Cmd, TEXT("pbdjoin="), JoinAt, false);
		if (bPlay || bHost || bJoin)
		{
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([this, bPlay, bHost, JoinAt]
			{
				APBDPlayerController* PC = Cast<APBDPlayerController>(GetWorld()->GetFirstPlayerController());
				if (!PC) return;
				if (bPlay) PC->PlayHere(false);
				else if (bHost) PC->Host(false);
				else PC->Join(JoinAt);
			}), 1.f, false);
		}
		return;
	}

	for (int32 I = 0; I < 2; I++)
	{
		const FIntPoint Sp = Level.Spawns[I];
		const FTransform At(FRotator(0, -90, 0), FPBDLevel::TileCentre(Sp.X, Sp.Y, 60));
		APBDCat* C = GetWorld()->SpawnActorDeferred<APBDCat>(APBDCat::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		C->Setup(I, Level, S->World);
		C->CamYaw = -90; // looking north, as the web version starts
		C->FinishSpawning(At);
		Cats.Add(C);
	}
	Cats[0]->Partner = Cats[1];
	Cats[1]->Partner = Cats[0];

	S->TakenItems.SetNumZeroed(Level.Items.Num());
	FPBDProgress Saved;
	const bool bContinue = !bNewGame && PBDSave::Read(Saved);
	if (bContinue) Restore(Saved);
	else SpawnCrates(Level.Crates, Level.Crates);
	StartedAt = GetWorld()->GetTimeSeconds();

	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It) TakeCat(It->Get());
	if (Mode == EPBDMode::Local) UGameplayStatics::CreatePlayer(this, 1, true);
	else
	{
		bool bCanBindAll = false;
		S->HostAddress = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->GetLocalHostAddr(*GLog, bCanBindAll)->ToString(false);
	}
	GetWorldTimerManager().SetTimer(AutosaveTimer, this, &APBDGameMode::SaveNow, 4.f, true);
	TestHooks();
	S->Toast(bContinue ? TEXT("Welcome back! Carrying on where you left off.")
		: Mode == EPBDMode::Online ? TEXT("Hosting. Tell your friend the address at the top of the screen.")
		: TEXT("Sunshine: WASD, Space jump, F use, Q/E turn.   Daydream: arrows, Enter jump, / use, comma and full stop turn."));
}

void APBDGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	SaveNow();
	Super::EndPlay(Reason);
}

void APBDGameMode::SaveNow()
{
	APBDGameState* S = GS();
	if (Mode == EPBDMode::Title || Cats.Num() != 2 || !S) return;
	FPBDProgress P;
	P.bValid = true;
	for (const APBDCat* C : Cats)
	{
		P.CatPos.Add(C->SafeSpot());
		P.CamYaw.Add(C->CamYaw);
	}
	P.PlaySeconds = PlaySeconds + (float)(GetWorld()->GetTimeSeconds() - StartedAt);
	P.Version = 4;
	P.bChapter3Started = S->bChapter3Started;
	P.bMillDone = S->MillP >= 1;
	P.LanternState = S->LanternState;
	P.bChapter3Done = S->bChapter3Done;
	P.bRaceDone = S->bRaceDone;
	P.bLoftDone = S->bLoftDone;
	P.bNight = S->NightStartAt >= 0;
	P.bChapter2Done = S->bChapter2Done;
	P.Pieces = S->Pieces;
	P.Fish = S->Fish;
	P.TakenItems = S->TakenItems;
	P.Quests = S->Quests;
	P.QuestsDone = S->QuestsDone;
	P.Talked = S->Talked;
	P.bBasket = S->bBasket;
	P.bLeversDone = S->bLeversDone;
	P.bChapter1Done = S->bChapter1Done;
	P.TileChanges = S->TileChanges;
	for (TActorIterator<APBDCrate> It(GetWorld()); It; ++It) { P.CrateTiles.Add(It->Tile); P.CrateHomes.Add(It->Home); }
	for (const APBDCat* C : Cats) P.Carry.Add(C->Carry);
	S->Progress = P; // the friend's computer gets a copy and saves it too
	PBDSave::Write(P);
}

void APBDGameMode::Restore(const FPBDProgress& P)
{
	for (int32 I = 0; I < 2; I++)
	{
		Cats[I]->SetActorLocation(P.CatPos[I] + FVector(0, 0, 4), false, nullptr, ETeleportType::TeleportPhysics);
		Cats[I]->CamYaw = P.CamYaw[I];
		Cats[I]->SetActorRotation(FRotator(0, P.CamYaw[I], 0));
	}
	PlaySeconds = P.PlaySeconds;
	APBDGameState* S = GS();
	S->Pieces = P.Pieces;
	S->Fish = P.Fish;
	for (int32 I = 0; I < P.TakenItems.Num() && I < S->TakenItems.Num(); I++) S->TakenItems[I] = P.TakenItems[I];
	S->Quests = P.Quests;
	S->QuestsDone = P.QuestsDone;
	S->Talked = P.Talked;
	S->bBasket = P.bBasket;
	S->bLeversDone = P.bLeversDone;
	S->bChapter1Done = P.bChapter1Done;
	S->bChapter2Done = P.bChapter2Done;
	S->bChapter3Started = P.bChapter3Started;
	S->MillP = P.bMillDone ? 1.f : 0.f;
	S->LanternState = P.LanternState;
	S->bChapter3Done = P.bChapter3Done;
	S->bRaceDone = P.bRaceDone;
	S->bLoftDone = P.bLoftDone;
	if (P.bChapter2Done) S->Chapter2DoneAt = S->GetServerWorldTimeSeconds() - 100;
	if (P.bChapter3Done) { S->LanternState = 3; S->FestivalAt = S->GetServerWorldTimeSeconds() - 100; }
	// after the bell: straight into the night (if it was saved mid-magic, the night starts in a moment)
	if (P.bChapter1Done) S->BellRungAt = S->GetServerWorldTimeSeconds() - 100;
	if (P.bNight) S->NightStartAt = S->GetServerWorldTimeSeconds();
	for (const FIntVector& T : P.TileChanges) S->ChangeTile(T.X, T.Y, (TCHAR)T.Z);
	// saves from before crates were saved (version 1) start with the crates where they began
	if (P.Version >= 2) SpawnCrates(P.CrateTiles, P.CrateHomes);
	else SpawnCrates(S->Level.Crates, S->Level.Crates);
	for (int32 I = 0; I < 2 && I < P.Carry.Num(); I++) Cats[I]->Carry = P.Carry[I];
}

void APBDGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && GetNumPlayers() >= 2) ErrorMessage = TEXT("This game already has two cats playing.");
}

void APBDGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (Mode == EPBDMode::Title) ShowTitleView(NewPlayer);
	else if (Cats.Num() == 2)
	{
		TakeCat(NewPlayer);
		if (Mode == EPBDMode::Online && !NewPlayer->IsLocalController())
			if (APBDCat* C = Cast<APBDCat>(NewPlayer->GetPawn())) GS()->Toast(FString::Printf(TEXT("Your friend joined as %s!"), *C->CatName()));
	}
}

void APBDGameMode::Logout(AController* Exiting)
{
	if (Mode == EPBDMode::Online && Exiting && !Exiting->IsLocalController() && GS())
		GS()->Toast(TEXT("Your friend left. They can join again with the same address."));
	Super::Logout(Exiting);
}

void APBDGameMode::TakeCat(APlayerController* PC)
{
	APBDPlayerController* P = Cast<APBDPlayerController>(PC);
	if (!P || P->GetPawn()) return;
	// the host (or the first player here) is Sunshine; whoever joins next takes the free cat
	for (APBDCat* C : Cats)
		if (!C->GetController())
		{
			P->Possess(C);
			return;
		}
}

void APBDGameMode::ShowTitleView(APlayerController* PC)
{
	if (PC && TitleCamera) PC->SetViewTarget(TitleCamera);
}

// Command-line hooks for checking the game without playing it by hand:
//   -pbdat=X,Y      start Sunshine on tile (X, Y) and Daydream south of it, or -pbdat=X,Y,X2,Y2
//   -pbdyaw=DEG     point both cameras this way (0 = east, -90 = north)
//   -pbdpitch=DEG   tilt both cameras (default -22)
//   -pbdwalk=SEC    Sunshine walks forward for this long
//   -pbdscript=...  timed actions, see below
//   -pbdshot=FILE   save a screenshot after 8 seconds, then quit
//   -pbdquit=SEC    log both cats every half second and quit after this long (10 with -pbdshot)
void APBDGameMode::TestHooks()
{
	const TCHAR* Cmd = FCommandLine::Get();
	const FPBDLevel& Level = GS()->Level;
	FString At;
	if (Cats.Num() == 2 && FParse::Value(Cmd, TEXT("pbdat="), At, false))
	{
		TArray<FString> N;
		At.ParseIntoArray(N, TEXT(","));
		for (int32 I = 0; I < 2 && N.Num() >= 2; I++)
		{
			const FIntPoint T = N.Num() >= 4 ? FIntPoint(FCString::Atoi(*N[I * 2]), FCString::Atoi(*N[I * 2 + 1])) : FIntPoint(FCString::Atoi(*N[0]), FCString::Atoi(*N[1]) + I);
			Cats[I]->PlaceOn(T, Level.SurfaceOf(Level.At(T.X, T.Y)) * PBD_TILE);
		}
	}
	float Yaw = 0, Pitch = 0, Walk = 0, QuitAfter = 0;
	if (Cats.Num() != 2) {}
	else if (FParse::Value(Cmd, TEXT("pbdyaw="), Yaw)) for (APBDCat* C : Cats) { C->CamYaw = Yaw; C->SetActorRotation(FRotator(0, Yaw, 0)); }
	if (Cats.Num() == 2 && FParse::Value(Cmd, TEXT("pbdpitch="), Pitch)) for (APBDCat* C : Cats) C->CamPitch = Pitch;
	if (Cats.Num() == 2 && FParse::Value(Cmd, TEXT("pbdwalk="), Walk)) Cats[0]->TestWalk = Walk;
	// -pbdpieces=N starts with N bell pieces (for testing the ending)
	int32 Pieces = 0;
	if (FParse::Value(Cmd, TEXT("pbdpieces="), Pieces)) GS()->Pieces = Pieces;
	// starting part-way through the story: leave the world as a real playthrough would have
	auto OpenAll = [this](TCHAR From, TCHAR To)
	{
		const FPBDLevel& Lv = GS()->Level;
		for (int32 Y = 0; Y < Lv.H; Y++) for (int32 X = 0; X < Lv.W; X++) if (Lv.At(X, Y) == From) GS()->ChangeTile(X, Y, To);
	};
	if (FParse::Param(Cmd, TEXT("pbdnight")) || FParse::Param(Cmd, TEXT("pbdch3"))) { OpenAll(TEXT('+'), TEXT('/')); OpenAll(TEXT('Y'), TEXT('Z')); GS()->bLeversDone = true; }
	if (FParse::Param(Cmd, TEXT("pbdch3"))) { OpenAll(TEXT('X'), TEXT(',')); OpenAll(TEXT('G'), TEXT('U')); GS()->NightStartAt = GS()->GetServerWorldTimeSeconds(); }
	// -pbdch3 starts at the beginning of chapter 3 (the south gate opens a moment later)
	if (FParse::Param(Cmd, TEXT("pbdch3"))) { GS()->Pieces = 3; GS()->bChapter1Done = true; GS()->BellRungAt = GS()->GetServerWorldTimeSeconds() - 100; GS()->bChapter2Done = true; GS()->Chapter2DoneAt = GS()->GetServerWorldTimeSeconds() - 100; }
	// -pbdauto=FILE plays the game from a script (see PBDAutopilot.cpp)
	FString AutoFile;
	if (Cats.Num() == 2 && FParse::Value(Cmd, TEXT("pbdauto="), AutoFile, false)) LoadAutopilot(AutoFile);
	// -pbdfest starts with the Moon Lantern already being carried (use with -pbdcarry=lantern)
	if (FParse::Param(Cmd, TEXT("pbdfest"))) { GS()->MillP = 1; GS()->LanternState = 2; }
	// -pbdmill starts with the windmill turning and the lantern on the gallery
	if (FParse::Param(Cmd, TEXT("pbdmill"))) { GS()->MillP = 1; GS()->LanternState = 1; }
	// -pbdnight starts after the bell has rung (night falls a moment later)
	if (FParse::Param(Cmd, TEXT("pbdnight"))) { GS()->Pieces = 3; GS()->bChapter1Done = true; GS()->BellRungAt = GS()->GetServerWorldTimeSeconds() - 100; }
	// -pbdcarry=KIND gives both cats something to carry
	FString Carry;
	if (Cats.Num() == 2 && FParse::Value(Cmd, TEXT("pbdcarry="), Carry)) for (APBDCat* C : Cats) C->Carry = Carry;
	// -pbdscript=TIME:ACTION;...  with ACTION w (walk on), s (stop), j (jump), u (use) and the cat's number,
	// for example 0.5:w0;0.8:j0 makes Sunshine walk forward and jump
	FString Script;
	if (Cats.Num() == 2 && FParse::Value(Cmd, TEXT("pbdscript="), Script, false))
	{
		TArray<FString> Steps;
		Script.ParseIntoArray(Steps, TEXT(";"));
		for (const FString& Step : Steps)
		{
			FString When, What;
			if (!Step.Split(TEXT(":"), &When, &What) || What.Len() < 2) continue;
			APBDCat* C = Cats[FMath::Clamp(What[1] - TEXT('0'), 0, 1)];
			const TCHAR Act = What[0];
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([C, Act]
			{
				if (Act == TEXT('w')) C->TestWalk = 1000;
				else if (Act == TEXT('s')) C->TestWalk = 0;
				else if (Act == TEXT('j')) C->PressJump();
				else if (Act == TEXT('u')) C->PressUse();
			}), FCString::Atof(*When), false);
		}
	}
	FString Shot;
	const bool bShot = FParse::Value(Cmd, TEXT("pbdshot="), Shot);
	if (bShot)
	{
		FTimerHandle T1;
		GetWorldTimerManager().SetTimer(T1, FTimerDelegate::CreateLambda([Shot] { FScreenshotRequest::RequestScreenshot(Shot, true, false); }), 8.f, false);
	}
	if (FParse::Value(Cmd, TEXT("pbdquit="), QuitAfter) || bShot)
	{
		FTimerHandle T2, T3;
		GetWorldTimerManager().SetTimer(T3, FTimerDelegate::CreateLambda([this]
		{
			if (Cats.Num() != 2) return;
			const APBDGameState* St = GS();
			FString Crates;
			for (TActorIterator<APBDCrate> It(GetWorld()); It; ++It) Crates += FString::Printf(TEXT("%d,%d "), It->Tile.X, It->Tile.Y);
			UE_LOG(LogTemp, Display, TEXT("PBDSTORY %.1f pieces %d fish %d gates %d levers %d dialog %d/%d quests [%s] done [%s] ch1 %d night %.1f seen %d ch2 %d ch3 %d mill %.2f lantern %d gates %d carry [%s|%s] crates %s"), GetWorld()->GetTimeSeconds(), St->Pieces, St->Fish, St->GatesOpen, St->bLeversDone, St->DialogNpc, St->DialogLine,
				*FString::Join(St->Quests, TEXT(";")), *FString::Join(St->QuestsDone, TEXT(";")), St->bChapter1Done, St->NightTime(), St->GuardsSeeing, St->bChapter2Done, St->bChapter3Started + St->bChapter3Done, St->MillP, St->LanternState, St->GatesOpen, *Cats[0]->Carry, *Cats[1]->Carry, *Crates);
			for (APBDCat* C : Cats)
			{
				const UObject* B = C->GetCharacterMovement()->GetMovementBaseObject();
				UE_LOG(LogTemp, Display, TEXT("PBDTRACE %.1f %s pos %.0f,%.0f,%.0f vel %.0f,%.0f mode %d base %s ctrl %s"), GetWorld()->GetTimeSeconds(), *C->CatName(),
					C->GetActorLocation().X, C->GetActorLocation().Y, C->FeetZ(), C->GetVelocity().X, C->GetVelocity().Y, (int32)C->GetCharacterMovement()->MovementMode,
					B ? *B->GetName() : TEXT("-"), C->GetController() ? *C->GetController()->GetName() : TEXT("-"));
			}
		}), 0.5f, true);
		GetWorldTimerManager().SetTimer(T2, FTimerDelegate::CreateLambda([this]
		{
			UKismetSystemLibrary::QuitGame(this, nullptr, EQuitPreference::Quit, false);
		}), QuitAfter > 0 ? QuitAfter : 10.f, false);
	}
}
