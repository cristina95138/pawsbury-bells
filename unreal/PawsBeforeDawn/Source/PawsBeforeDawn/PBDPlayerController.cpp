#include "PBDPlayerController.h"
#include "PBDCat.h"
#include "PBDGameInstance.h"
#include "PBDGameState.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "UnrealClient.h"

namespace
{
	const FString TitleMap = TEXT("/Engine/Maps/Entry");
}

void APBDPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;

	// test hooks on a computer that joined someone else's game (the host runs its own in the game mode):
	// -pbdshot=FILE screenshot after 8 s, -pbdquit=SEC quit, -pbdwalk=SEC walk this player's cat forward
	if (GetNetMode() != NM_Client || !IsLocalController()) return;
	const TCHAR* Cmd = FCommandLine::Get();
	FString Shot;
	float Quit = 0, Walk = 0;
	FTimerHandle H1, H2, H3;
	if (FParse::Value(Cmd, TEXT("pbdshot="), Shot))
		GetWorldTimerManager().SetTimer(H1, FTimerDelegate::CreateLambda([Shot] { FScreenshotRequest::RequestScreenshot(Shot, true, false); }), 8.f, false);
	if (FParse::Value(Cmd, TEXT("pbdwalk="), Walk))
		GetWorldTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([this, Walk] { if (APBDCat* C = MyCat()) C->TestWalk = Walk; }), 3.f, false);
	if (FParse::Value(Cmd, TEXT("pbdquit="), Quit))
		GetWorldTimerManager().SetTimer(H3, FTimerDelegate::CreateLambda([this]
		{
			if (APBDCat* C = MyCat()) UE_LOG(LogTemp, Display, TEXT("PBDCLIENT I am %s at %.0f,%.0f"), *C->CatName(), C->GetActorLocation().X, C->GetActorLocation().Y);
			UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
		}), Quit, false);
}

APBDCat* APBDPlayerController::MyCat() const
{
	return Cast<APBDCat>(GetPawn());
}

void APBDPlayerController::Go(const FString& Url)
{
	if (UPBDGameInstance* GI = GetGameInstance<UPBDGameInstance>()) GI->Notice.Reset();
	// travel with the engine's own calls (console commands are switched off in shipping builds)
	FString Map, Options;
	if (Url.StartsWith(TEXT("/")))
	{
		if (!Url.Split(TEXT("?"), &Map, &Options)) Map = Url;
		UGameplayStatics::OpenLevel(this, FName(*Map), true, Options);
	}
	else ClientTravel(Url, TRAVEL_Absolute);
}

void APBDPlayerController::PlayHere(bool bNew)
{
	Go(TitleMap + TEXT("?pbdmode=local") + (bNew ? TEXT("?pbdnew") : TEXT("")));
}

void APBDPlayerController::Host(bool bNew)
{
	Go(TitleMap + TEXT("?listen?pbdmode=host") + (bNew ? TEXT("?pbdnew") : TEXT("")));
}

void APBDPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
	if (!GS) return;
	if (GS->Mode == EPBDMode::Title)
	{
		MenuInput();
		return;
	}
	APBDCat* Me = MyCat();
	// Esc: back to the title screen (the game saves as it closes)
	if (WasInputKeyJustPressed(EKeys::Escape) && (GS->Mode == EPBDMode::Online || !Me || Me->Id == 0))
	{
		Go(TitleMap);
		return;
	}
	static const FKeySet Sunshine{ EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::Q, EKeys::E, { EKeys::SpaceBar }, { EKeys::F } };
	static const FKeySet Daydream{ EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Comma, EKeys::Period,
		{ EKeys::Enter, EKeys::NumPadZero }, { EKeys::Slash, EKeys::RightShift, EKeys::NumPadOne } };
	if (GS->Mode == EPBDMode::Online)
	{
		ReadKeys(Sunshine, Me, Dt);
		ReadKeys(Daydream, Me, Dt);
	}
	else if (Me && Me->Id == 0)
	{
		ReadKeys(Sunshine, Me, Dt);
		ReadKeys(Daydream, Me->Partner, Dt);
	}
	if (Me && WasInputKeyJustPressed(EKeys::R)) Me->PressReset();
	// the mouse turns and tilts the camera of the cat played with this keyboard and mouse; the wheel zooms
	if (Me && (GS->Mode == EPBDMode::Online || Me->Id == 0))
	{
		float MX = 0, MY = 0;
		GetInputMouseDelta(MX, MY);
		float Zoom = 0;
		if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) Zoom -= 45;
		if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) Zoom += 45;
		if (MX != 0 || MY != 0 || Zoom != 0) Me->Look(MX * 0.35f, MY * 0.35f, Zoom);
	}
	ReadPad(Me, Dt);
}

void APBDPlayerController::MenuInput()
{
	if (bTyping)
	{
		static const TArray<TPair<FKey, TCHAR>> Typed = {
			{ EKeys::Zero, '0' }, { EKeys::One, '1' }, { EKeys::Two, '2' }, { EKeys::Three, '3' }, { EKeys::Four, '4' },
			{ EKeys::Five, '5' }, { EKeys::Six, '6' }, { EKeys::Seven, '7' }, { EKeys::Eight, '8' }, { EKeys::Nine, '9' },
			{ EKeys::NumPadZero, '0' }, { EKeys::NumPadOne, '1' }, { EKeys::NumPadTwo, '2' }, { EKeys::NumPadThree, '3' }, { EKeys::NumPadFour, '4' },
			{ EKeys::NumPadFive, '5' }, { EKeys::NumPadSix, '6' }, { EKeys::NumPadSeven, '7' }, { EKeys::NumPadEight, '8' }, { EKeys::NumPadNine, '9' },
			{ EKeys::Period, '.' }, { EKeys::Decimal, '.' }, { EKeys::Semicolon, ':' } };
		for (const TPair<FKey, TCHAR>& K : Typed)
			if (WasInputKeyJustPressed(K.Key) && Address.Len() < 40) Address.AppendChar(K.Value);
		if (WasInputKeyJustPressed(EKeys::BackSpace)) Address.LeftChopInline(1);
		if (WasInputKeyJustPressed(EKeys::Escape)) bTyping = false;
		if ((WasInputKeyJustPressed(EKeys::Enter) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) && !Address.IsEmpty()) Go(Address);
		return;
	}
	if (WasInputKeyJustPressed(EKeys::One) || WasInputKeyJustPressed(EKeys::NumPadOne) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
		PlayHere(NewGamePresses >= 2);
	else if (WasInputKeyJustPressed(EKeys::Two) || WasInputKeyJustPressed(EKeys::NumPadTwo))
		Host(NewGamePresses >= 2);
	else if (WasInputKeyJustPressed(EKeys::Three) || WasInputKeyJustPressed(EKeys::NumPadThree))
		bTyping = true;
	else if (WasInputKeyJustPressed(EKeys::N))
		NewGamePresses = FMath::Min(NewGamePresses + 1, 2);
	else if (WasInputKeyJustPressed(EKeys::Escape))
	{
		if (NewGamePresses > 0) NewGamePresses = 0;
		else UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

void APBDPlayerController::ReadKeys(const FKeySet& K, APBDCat* Cat, float Dt)
{
	if (!Cat) return;
	const FVector2D Move((IsInputKeyDown(K.Right) ? 1 : 0) - (IsInputKeyDown(K.Left) ? 1 : 0), (IsInputKeyDown(K.Up) ? 1 : 0) - (IsInputKeyDown(K.Down) ? 1 : 0));
	const float Turn = (IsInputKeyDown(K.TurnR) ? 1 : 0) - (IsInputKeyDown(K.TurnL) ? 1 : 0);
	if (!Move.IsZero() || Turn != 0) Cat->Drive(Move.GetSafeNormal(), Turn, 0, Dt);
	for (const FKey& Key : K.Jump) if (WasInputKeyJustPressed(Key)) Cat->PressJump();
	for (const FKey& Key : K.Use) if (WasInputKeyJustPressed(Key)) Cat->PressUse();
}

void APBDPlayerController::ReadPad(APBDCat* Cat, float Dt)
{
	if (!Cat) return;
	FVector2D Move(GetInputAnalogKeyState(EKeys::Gamepad_LeftX), GetInputAnalogKeyState(EKeys::Gamepad_LeftY));
	if (Move.Size() < 0.2f) Move = FVector2D::ZeroVector;
	if (Move.Size() > 1) Move.Normalize();
	float Turn = GetInputAnalogKeyState(EKeys::Gamepad_RightX), Zoom = -GetInputAnalogKeyState(EKeys::Gamepad_RightY);
	if (FMath::Abs(Turn) < 0.2f) Turn = 0;
	if (FMath::Abs(Zoom) < 0.3f) Zoom = 0;
	if (!Move.IsZero() || Turn != 0 || Zoom != 0) Cat->Drive(Move, Turn, Zoom, Dt);
	if (WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) Cat->PressJump();
	if (WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left) || WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) Cat->PressUse();
}
