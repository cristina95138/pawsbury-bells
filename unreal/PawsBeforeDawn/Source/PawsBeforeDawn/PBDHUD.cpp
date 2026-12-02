#include "PBDHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "PBDCat.h"
#include "PBDGameInstance.h"
#include "PBDGameState.h"
#include "PBDPlayerController.h"
#include "PBDSave.h"

namespace
{
	const FLinearColor Cream(1, 0.95f, 0.82f), Lilac(0.85f, 0.8f, 0.95f), Gold(1, 0.82f, 0.4f), Coral(1, 0.6f, 0.5f);
}

void APBDHUD::Centred(const FString& Text, float Y, float Scale, const FLinearColor& Col, bool bPanel)
{
	UFont* Font = GEngine->GetLargeFont();
	float W = 0, H = 0;
	GetTextSize(Text, W, H, Font, Scale);
	const float X = (Canvas->ClipX - W) / 2;
	if (bPanel) DrawRect(FLinearColor(0.12f, 0.09f, 0.16f, 0.6f * Col.A), X - 16, Y - 8, W + 32, H + 16);
	DrawText(Text, Col, X, Y, Font, Scale);
}

void APBDHUD::DrawTitle(const APBDPlayerController* PC, float S)
{
	if (!bSaveChecked) { SaveInfo = PBDSave::Describe(); bSaveChecked = true; }
	DrawRect(FLinearColor(0.1f, 0.07f, 0.14f, 0.55f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	float Y = Canvas->ClipY * 0.16f;
	Centred(TEXT("Paws Before Dawn"), Y, 3.2f * S, Cream, false);
	Centred(TEXT("A cozy two-cat adventure"), Y += 92 * S, 1.2f * S, Lilac, false);
	Y += 80 * S;
	if (PC && PC->bTyping)
	{
		Centred(TEXT("Join a friend's game"), Y, 1.6f * S, Gold, false);
		Centred(TEXT("Type the address on your friend's screen, then press Enter"), Y += 60 * S, 1.1f * S, Lilac, false);
		Centred((PC->Address.IsEmpty() ? FString(TEXT(" ")) : PC->Address) + TEXT("_"), Y += 60 * S, 1.8f * S, Cream, true);
		Centred(TEXT("Esc to go back"), Y += 90 * S, 1.0f * S, Lilac, false);
	}
	else
	{
		Centred(TEXT("1   Play on this computer (split screen)"), Y, 1.4f * S, Cream, false);
		Centred(TEXT("2   Host an online game"), Y += 50 * S, 1.4f * S, Cream, false);
		Centred(TEXT("3   Join a friend's game"), Y += 50 * S, 1.4f * S, Cream, false);
		Y += 80 * S;
		const int32 N = PC ? PC->NewGamePresses : 0;
		if (N >= 2) Centred(TEXT("Starting a NEW game. Your saved game will be replaced. (Esc to cancel)"), Y, 1.1f * S, Coral, true);
		else if (N == 1) Centred(TEXT("Press N again to start a new game instead of continuing"), Y, 1.1f * S, Gold, true);
		else if (!SaveInfo.IsEmpty()) Centred(FString::Printf(TEXT("Continuing your saved game (%s).  N: new game"), *SaveInfo), Y, 1.1f * S, Lilac, false);
		else Centred(TEXT("A new adventure. The game saves as you play."), Y, 1.1f * S, Lilac, false);
		Centred(TEXT("Esc to quit"), Canvas->ClipY - 60 * S, 1.0f * S, Lilac, false);
	}
	const UPBDGameInstance* GI = GetGameInstance() ? Cast<UPBDGameInstance>(GetGameInstance()) : nullptr;
	if (GI && !GI->Notice.IsEmpty()) Centred(GI->Notice, Canvas->ClipY - 130 * S, 1.1f * S, Coral, true);
}

void APBDHUD::DrawHUD()
{
	Super::DrawHUD();
	const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
	if (!GS) return;
	const float S = Canvas->ClipY / 720.f;
	if (!GS->LoadError.IsEmpty())
	{
		Centred(GS->LoadError, Canvas->ClipY * 0.45f, 1.2f * S, Coral, true);
		return;
	}
	const APBDPlayerController* PC = Cast<APBDPlayerController>(GetOwningPlayerController());
	if (GS->Mode == EPBDMode::Title)
	{
		DrawTitle(PC, S);
		return;
	}
	const APBDCat* Cat = PC ? PC->MyCat() : nullptr;
	if (!Cat || !Cat->Level)
	{
		Centred(TEXT("Joining..."), Canvas->ClipY * 0.45f, 1.6f * S, Cream, true);
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const FIntPoint T = Cat->Tile();
	const int32 Zone = GS->Level.ZoneAt(T.X, T.Y);
	if (Zone != LastZone && GS->Level.ZoneNames.IsValidIndex(Zone)) { LastZone = Zone; ZoneShownAt = Now; }
	if (Now - ZoneShownAt < 3.2 && GS->Level.ZoneNames.IsValidIndex(LastZone))
	{
		const float A = (float)FMath::Clamp((3.2 - (Now - ZoneShownAt)) / 0.6, 0.0, 1.0);
		Centred(GS->Level.ZoneNames[LastZone].Name, 40 * S, 1.7f * S, FLinearColor(1, 0.95f, 0.82f, A), true);
		Centred(GS->Level.ZoneNames[LastZone].Sub, 92 * S, 1.0f * S, FLinearColor(0.85f, 0.8f, 0.95f, A), false);
	}
	// the host waits for a friend: show the address to give them
	if (GS->Mode == EPBDMode::Online && GetNetMode() != NM_Client && Cat->Partner && !Cat->Partner->GetController())
	{
		Centred(FString::Printf(TEXT("Waiting for your friend.  Your address: %s"), *GS->HostAddress), Canvas->ClipY - 190 * S, 1.2f * S, Gold, true);
		Centred(TEXT("Same home network: they type this address.  Over the internet: forward UDP port 7777 and give them your public address."), Canvas->ClipY - 150 * S, 0.85f * S, Lilac, false);
	}
	if (Now < GS->ToastUntil) Centred(GS->ToastMsg, Canvas->ClipY - 120 * S, 1.1f * S, Cream, true);
	DrawText(Cat->CatName(), Cat->Id == 0 ? FLinearColor(0.65f, 0.9f, 0.7f) : FLinearColor(1, 0.7f, 0.6f), 16 * S, Canvas->ClipY - 44 * S, GEngine->GetLargeFont(), 1.2f * S);
}
