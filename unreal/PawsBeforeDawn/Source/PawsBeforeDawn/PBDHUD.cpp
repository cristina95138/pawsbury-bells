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
	const FLinearColor Cream(1, 0.95f, 0.82f), Lilac(0.85f, 0.8f, 0.95f), Gold(1, 0.82f, 0.4f), Coral(1, 0.6f, 0.5f), Sky(0.6f, 0.85f, 1.f);
	const FLinearColor Ink(0.12f, 0.09f, 0.16f);
}

void APBDHUD::Panel(float X, float Y, float W, float H, float Alpha)
{
	DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, Alpha), X, Y, W, H);
}

void APBDHUD::Centred(const FString& Text, float Y, float Scale, const FLinearColor& Col, bool bPanel)
{
	UFont* Font = GEngine->GetLargeFont();
	float W = 0, H = 0;
	GetTextSize(Text, W, H, Font, Scale);
	const float X = (Canvas->ClipX - W) / 2;
	if (bPanel) Panel(X - 16, Y - 8, W + 32, H + 16, 0.6f * Col.A);
	DrawText(Text, Col, X, Y, Font, Scale);
}

TArray<FString> APBDHUD::Wrap(const FString& Text, float Width, float Scale) const
{
	TArray<FString> Words, Lines;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& W : Words)
	{
		const FString Try = Line.IsEmpty() ? W : Line + TEXT(" ") + W;
		float TW = 0, TH = 0;
		const_cast<APBDHUD*>(this)->GetTextSize(Try, TW, TH, GEngine->GetLargeFont(), Scale);
		if (TW > Width && !Line.IsEmpty()) { Lines.Add(Line); Line = W; }
		else Line = Try;
	}
	if (!Line.IsEmpty()) Lines.Add(Line);
	return Lines;
}

void APBDHUD::DrawTitle(const APBDPlayerController* PC, float S)
{
	if (!bSaveChecked) { SaveInfo = PBDSave::Describe(); bSaveChecked = true; }
	DrawRect(FLinearColor(0.1f, 0.07f, 0.14f, 0.5f), 0, 0, Canvas->ClipX, Canvas->ClipY);
	float Y = Canvas->ClipY * 0.14f;
	Centred(TEXT("Paws Before Dawn"), Y, 3.4f * S, Cream, false);
	Centred(TEXT("A cozy two-cat adventure"), Y += 96 * S, 1.2f * S, Lilac, false);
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
		Panel(Canvas->ClipX / 2 - 330 * S, Y - 20 * S, 660 * S, 190 * S, 0.45f);
		Centred(TEXT("1   Play on this computer (split screen)"), Y, 1.4f * S, Cream, false);
		Centred(TEXT("2   Host an online game"), Y += 52 * S, 1.4f * S, Cream, false);
		Centred(TEXT("3   Join a friend's game"), Y += 52 * S, 1.4f * S, Cream, false);
		Y += 96 * S;
		const int32 N = PC ? PC->NewGamePresses : 0;
		if (N >= 2) Centred(TEXT("Starting a NEW game. Your saved game will be replaced. (Esc to cancel)"), Y, 1.1f * S, Coral, true);
		else if (N == 1) Centred(TEXT("Press N again to start a new game instead of continuing"), Y, 1.1f * S, Gold, true);
		else if (!SaveInfo.IsEmpty()) Centred(FString::Printf(TEXT("Continuing your saved game (%s).  N: new game"), *SaveInfo), Y, 1.1f * S, Lilac, true);
		else Centred(TEXT("A new adventure. The game saves as you play."), Y, 1.1f * S, Lilac, true);
		Centred(TEXT("Esc to quit"), Canvas->ClipY - 60 * S, 1.0f * S, Lilac, false);
	}
	const UPBDGameInstance* GI = GetGameInstance() ? Cast<UPBDGameInstance>(GetGameInstance()) : nullptr;
	if (GI && !GI->Notice.IsEmpty()) Centred(GI->Notice, Canvas->ClipY - 130 * S, 1.1f * S, Coral, true);
}

void APBDHUD::DrawDialog(const APBDGameState* GS, float S)
{
	const TArray<FString>& Lines = GS->DialogLines();
	if (!Lines.IsValidIndex(GS->DialogLine) || !GS->Level.Npcs.IsValidIndex(GS->DialogNpc)) return;
	const float W = FMath::Min(Canvas->ClipX - 40 * S, 900 * S), X = (Canvas->ClipX - W) / 2;
	const float Scale = 1.15f * S;
	const TArray<FString> Wrapped = Wrap(Lines[GS->DialogLine], W - 48 * S, Scale);
	const float LineH = 30 * S, H = 70 * S + Wrapped.Num() * LineH + 30 * S, Y = Canvas->ClipY - H - 24 * S;
	Panel(X, Y, W, H, 0.82f);
	DrawRect(FLinearColor(Gold.R, Gold.G, Gold.B, 0.9f), X, Y, W, 4 * S);
	DrawText(GS->Level.Npcs[GS->DialogNpc].Name, Gold, X + 24 * S, Y + 16 * S, GEngine->GetLargeFont(), 1.25f * S);
	for (int32 I = 0; I < Wrapped.Num(); I++) DrawText(Wrapped[I], Cream, X + 24 * S, Y + 58 * S + I * LineH, GEngine->GetLargeFont(), Scale);
	const FString More = GS->DialogLine + 1 < Lines.Num() ? TEXT("F / Enter / Space: next") : TEXT("F / Enter / Space: done");
	float MW = 0, MH = 0;
	GetTextSize(More, MW, MH, GEngine->GetLargeFont(), 0.85f * S);
	DrawText(More, Lilac, X + W - MW - 20 * S, Y + H - MH - 10 * S, GEngine->GetLargeFont(), 0.85f * S);
}

void APBDHUD::DrawWorldLabels(const APBDGameState* GS, const APBDCat* Cat, float S)
{
	const FVector Eye = Cat->GetActorLocation();
	// villagers' names when a cat is near
	for (const FPBDNpc& N : GS->Level.Npcs)
	{
		const FVector At = FPBDLevel::TileCentre(N.X, N.Y, GS->Level.SurfaceOf(GS->Level.At(N.X, N.Y)) * PBD_TILE + 130);
		if (FVector::Dist2D(At, Eye) > 450) continue;
		const FVector P = Project(At);
		if (P.Z <= 0) continue;
		float W = 0, H = 0;
		GetTextSize(N.Name, W, H, GEngine->GetLargeFont(), 0.85f * S);
		Panel(P.X - W / 2 - 8 * S, P.Y - 4 * S, W + 16 * S, H + 8 * S, 0.5f);
		DrawText(N.Name, Cream, P.X - W / 2, P.Y, GEngine->GetLargeFont(), 0.85f * S);
		if (FVector::Dist2D(At, Eye) < 140 && !GS->InDialog())
			DrawText(TEXT("F: talk"), Gold, P.X - 24 * S, P.Y + H + 6 * S, GEngine->GetLargeFont(), 0.8f * S);
	}
	// a twinkling star over the next goal
	FVector2D Goal;
	GS->Objective(Goal);
	if (Goal.X >= 0)
	{
		const FIntPoint T(FMath::RoundToInt(Goal.X), FMath::RoundToInt(Goal.Y));
		const FVector At(Goal.X * PBD_TILE, Goal.Y * PBD_TILE, GS->Level.SurfaceOf(GS->Level.At(T.X, T.Y)) * PBD_TILE + 160);
		const FVector P = Project(At);
		if (P.Z > 0 && P.X > 0 && P.Y > 0 && P.X < Canvas->ClipX && P.Y < Canvas->ClipY)
		{
			const float R = (10 + FMath::Sin(GetWorld()->GetTimeSeconds() * 5) * 2) * S;
			DrawRect(FLinearColor(Gold.R, Gold.G, Gold.B, 0.9f), P.X - R / 2, P.Y - R / 2, R, R);
			DrawText(TEXT("*"), Gold, P.X - 9 * S, P.Y - 30 * S, GEngine->GetLargeFont(), 1.8f * S);
			const int32 Metres = FMath::RoundToInt(FVector::Dist2D(At, Eye) / PBD_TILE);
			DrawText(FString::Printf(TEXT("%d m"), Metres), Cream, P.X - 14 * S, P.Y + 12 * S, GEngine->GetLargeFont(), 0.75f * S);
		}
	}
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
	DrawWorldLabels(GS, Cat, S);

	// the area's name as a cat walks into it
	const FIntPoint T = Cat->Tile();
	const int32 Zone = GS->Level.ZoneAt(T.X, T.Y);
	if (Zone != LastZone && GS->Level.ZoneNames.IsValidIndex(Zone)) { LastZone = Zone; ZoneShownAt = Now; }
	if (Now - ZoneShownAt < 3.2 && GS->Level.ZoneNames.IsValidIndex(LastZone))
	{
		const float A = (float)FMath::Clamp((3.2 - (Now - ZoneShownAt)) / 0.6, 0.0, 1.0);
		Centred(GS->Level.ZoneNames[LastZone].Name, 40 * S, 1.7f * S, FLinearColor(1, 0.95f, 0.82f, A), true);
		Centred(GS->Level.ZoneNames[LastZone].Sub, 92 * S, 1.0f * S, FLinearColor(0.85f, 0.8f, 0.95f, A), false);
	}

	// bell pieces and fish, top left
	Panel(12 * S, 12 * S, 250 * S, 62 * S, 0.5f);
	DrawText(FString::Printf(TEXT("Bell pieces  %d / 3"), GS->Pieces), Gold, 24 * S, 18 * S, GEngine->GetLargeFont(), 1.0f * S);
	DrawText(FString::Printf(TEXT("Fish treats  %d / %d"), GS->Fish, GS->FishTotal()), Sky, 24 * S, 44 * S, GEngine->GetLargeFont(), 1.0f * S);

	// a quest starting or finishing
	if (Now < GS->PopupUntil)
	{
		const bool bDone = GS->PopupHead.Contains(TEXT("complete"));
		Centred(GS->PopupHead.ToUpper(), 130 * S, 0.9f * S, bDone ? Gold : Lilac, false);
		Centred(GS->PopupText, 156 * S, 1.4f * S, Cream, true);
	}

	// the host waits for a friend: show the address to give them
	if (GS->Mode == EPBDMode::Online && GetNetMode() != NM_Client && Cat->Partner && !Cat->Partner->GetController())
	{
		Centred(FString::Printf(TEXT("Waiting for your friend.  Your address: %s"), *GS->HostAddress), Canvas->ClipY - 230 * S, 1.2f * S, Gold, true);
		Centred(TEXT("Same home network: they type this address.  Over the internet: forward UDP port 7777 and give them your public address."), Canvas->ClipY - 190 * S, 0.85f * S, Lilac, false);
	}

	if (GS->InDialog()) DrawDialog(GS, S);
	else
	{
		if (Now < GS->ToastUntil)
		{
			const TArray<FString> Lines = Wrap(GS->ToastMsg, Canvas->ClipX - 120 * S, 1.1f * S);
			for (int32 I = 0; I < Lines.Num(); I++) Centred(Lines[I], Canvas->ClipY - (120 + (Lines.Num() - 1 - I) * 40) * S, 1.1f * S, Cream, true);
		}
		// the next goal, bottom left; the cat's name and what it carries
		FVector2D Goal;
		const FString Next = GS->Objective(Goal);
		const TArray<FString> NL = Wrap(TEXT("Next: ") + Next, FMath::Min(Canvas->ClipX - 40 * S, 620 * S), 0.95f * S);
		const float NY = Canvas->ClipY - (52 + NL.Num() * 26) * S;
		Panel(12 * S, NY - 8 * S, FMath::Min(Canvas->ClipX - 24 * S, 640 * S), (NL.Num() * 26 + 12) * S, 0.5f);
		for (int32 I = 0; I < NL.Num(); I++) DrawText(NL[I], Gold, 24 * S, NY + I * 26 * S, GEngine->GetLargeFont(), 0.95f * S);
		FString Who = Cat->CatName();
		if (Cat->Carry == TEXT("key")) Who += TEXT("  (carrying the tower key)");
		else if (Cat->Carry == TEXT("basket")) Who += TEXT("  (carrying Mother Pip's basket)");
		DrawText(Who, Cat->Id == 0 ? FLinearColor(0.65f, 0.9f, 0.7f) : FLinearColor(1, 0.7f, 0.6f), 16 * S, Canvas->ClipY - 40 * S, GEngine->GetLargeFont(), 1.1f * S);
	}

	// chapter 1's ending
	const float Since = GS->GetServerWorldTimeSeconds() - GS->BellRungAt;
	if (GS->bChapter1Done && Since >= 0 && Since < 9)
	{
		const float A = FMath::Clamp(Since < 1 ? Since : (9 - Since) / 1.5f, 0.f, 1.f);
		DrawRect(FLinearColor(1.f, 0.9f, 0.6f, 0.18f * A), 0, 0, Canvas->ClipX, Canvas->ClipY);
		Centred(TEXT("The bell of Pawsbury rings again!"), Canvas->ClipY * 0.3f, 2.0f * S, FLinearColor(1, 0.95f, 0.82f, A), true);
		Centred(TEXT("Chapter 1 complete"), Canvas->ClipY * 0.3f + 70 * S, 1.3f * S, FLinearColor(Gold.R, Gold.G, Gold.B, A), false);
	}
}
