#include "PBDPlayerController.h"
#include "PBDCat.h"
#include "PBDGameMode.h"

void APBDPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	bShowMouseCursor = false;
}

APBDCat* APBDPlayerController::MyCat() const
{
	const APBDGameMode* GM = GetWorld()->GetAuthGameMode<APBDGameMode>();
	return GM ? GM->Cat(CatIndex) : nullptr;
}

void APBDPlayerController::PlayerTick(float Dt)
{
	Super::PlayerTick(Dt);
	const APBDGameMode* GM = GetWorld()->GetAuthGameMode<APBDGameMode>();
	if (!GM || !GM->Cat(0)) return;
	if (CatIndex == 0)
	{
		static const FKeySet Sunshine{ EKeys::W, EKeys::S, EKeys::A, EKeys::D, EKeys::Q, EKeys::E, { EKeys::SpaceBar }, { EKeys::F } };
		static const FKeySet Daydream{ EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::Comma, EKeys::Period,
			{ EKeys::Enter, EKeys::NumPadZero }, { EKeys::Slash, EKeys::RightShift, EKeys::NumPadOne } };
		ReadKeys(Sunshine, GM->Cat(0), Dt);
		ReadKeys(Daydream, GM->Cat(1), Dt);
		if (WasInputKeyJustPressed(EKeys::Escape)) ConsoleCommand(TEXT("quit"));
	}
	ReadPad(MyCat(), Dt);
}

void APBDPlayerController::ReadKeys(const FKeySet& K, APBDCat* Cat, float Dt)
{
	if (!Cat) return;
	const FVector2D Move((IsInputKeyDown(K.Right) ? 1 : 0) - (IsInputKeyDown(K.Left) ? 1 : 0), (IsInputKeyDown(K.Up) ? 1 : 0) - (IsInputKeyDown(K.Down) ? 1 : 0));
	const float Turn = (IsInputKeyDown(K.TurnR) ? 1 : 0) - (IsInputKeyDown(K.TurnL) ? 1 : 0);
	Cat->Drive(Move.GetSafeNormal(), Turn, 0, Dt);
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
