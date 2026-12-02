#include "PBDHUD.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "UObject/ConstructorHelpers.h"
#include "PBDCat.h"
#include "PBDGameInstance.h"
#include "PBDGameState.h"
#include "PBDPlayerController.h"
#include "PBDSave.h"

namespace
{
	const FLinearColor Cream(1.f, 0.95f, 0.85f), Soft(0.82f, 0.79f, 0.9f), Gold(1.f, 0.8f, 0.38f), Coral(1.f, 0.52f, 0.42f), Sky(0.6f, 0.84f, 1.f);
	const FLinearColor Ink(0.09f, 0.07f, 0.13f);
	FLinearColor Fade(FLinearColor C, float A) { C.A *= A; return C; }
}

APBDHUD::APBDHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> RobotoF(TEXT("/Engine/EngineFonts/Roboto.Roboto"));
	Roboto = RobotoF.Object;
}

FVector2D APBDHUD::Measure(const FString& Text, float Size, bool bBold) const
{
	if (!FSlateApplication::IsInitialized()) return FVector2D(Text.Len() * Size * 0.5f, Size * 1.3f);
	const FSlateFontInfo Font(Roboto, FMath::Max(6, FMath::RoundToInt(Size)), bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Text, Font);
}

void APBDHUD::Txt(const FString& Text, float X, float Y, float Size, const FLinearColor& Col, bool bBold, EAlign Align)
{
	if (Text.IsEmpty() || Col.A <= 0.01f) return;
	if (Align != EAlign::Left)
	{
		const float W = Measure(Text, Size, bBold).X;
		X -= Align == EAlign::Centre ? W / 2 : W;
	}
	const FSlateFontInfo Font(Roboto, FMath::Max(6, FMath::RoundToInt(Size)), bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")));
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Font, Col);
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.6f * Col.A), FVector2D(1.5f, 1.5f) * FMath::Max(1.f, S));
	Canvas->DrawItem(Item);
}

TArray<FString> APBDHUD::Wrap(const FString& Text, float Width, float Size, bool bBold) const
{
	TArray<FString> Words, Lines;
	Text.ParseIntoArray(Words, TEXT(" "));
	FString Line;
	for (const FString& W : Words)
	{
		const FString Try = Line.IsEmpty() ? W : Line + TEXT(" ") + W;
		if (Measure(Try, Size, bBold).X > Width && !Line.IsEmpty()) { Lines.Add(Line); Line = W; }
		else Line = Try;
	}
	if (!Line.IsEmpty()) Lines.Add(Line);
	return Lines;
}

void APBDHUD::Card(float X, float Y, float W, float H, float Alpha, bool bAccent)
{
	DrawRect(FLinearColor(0, 0, 0, 0.22f * Alpha), X + 3 * S, Y + 4 * S, W, H);
	DrawRect(Fade(Ink, Alpha), X, Y, W, H);
	DrawRect(FLinearColor(1, 1, 1, 0.06f * Alpha), X, Y, W, 1.5f * S);
	if (bAccent) DrawRect(Fade(Gold, 0.95f * Alpha / 0.78f), X, Y, 4 * S, H);
}

void APBDHUD::DrawTitle(const APBDPlayerController* PC)
{
	if (!bSaveChecked) { SaveInfo = PBDSave::Describe(); bSaveChecked = true; }
	const float W = Canvas->ClipX, H = Canvas->ClipY, Cx = W / 2;
	// darken the village behind, more at the top and bottom
	DrawRect(FLinearColor(0.06f, 0.04f, 0.1f, 0.35f), 0, 0, W, H);
	DrawRect(FLinearColor(0.06f, 0.04f, 0.1f, 0.35f), 0, 0, W, H * 0.3f);
	DrawRect(FLinearColor(0.06f, 0.04f, 0.1f, 0.35f), 0, H * 0.78f, W, H * 0.22f);

	float Y = H * 0.13f;
	Txt(TEXT("Paws Before Dawn"), Cx, Y, 54 * S, Cream, true, EAlign::Centre);
	DrawRect(Fade(Gold, 0.9f), Cx - 40 * S, Y + 84 * S, 80 * S, 3 * S);
	Txt(TEXT("A cozy two-cat adventure"), Cx, Y + 96 * S, 17 * S, Soft, false, EAlign::Centre);
	Y = H * 0.42f;

	if (PC && PC->bTyping)
	{
		const float CW = 520 * S, CH = 190 * S;
		Card(Cx - CW / 2, Y, CW, CH);
		Txt(TEXT("JOIN A FRIEND'S GAME"), Cx, Y + 22 * S, 13 * S, Gold, true, EAlign::Centre);
		Txt(TEXT("Type the address on your friend's screen"), Cx, Y + 50 * S, 15 * S, Soft, false, EAlign::Centre);
		DrawRect(FLinearColor(1, 1, 1, 0.08f), Cx - 180 * S, Y + 88 * S, 360 * S, 48 * S);
		const bool bBlink = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 1.0) < 0.6;
		Txt(PC->Address + (bBlink ? TEXT("|") : TEXT(" ")), Cx, Y + 96 * S, 24 * S, Cream, true, EAlign::Centre);
		Txt(TEXT("Enter to join   ·   Esc to go back"), Cx, Y + 152 * S, 12 * S, Soft, false, EAlign::Centre);
	}
	else
	{
		const TCHAR* Items[3] = { TEXT("Play on this computer"), TEXT("Host an online game"), TEXT("Join a friend's game") };
		const TCHAR* Notes[3] = { TEXT("Split screen, one keyboard or two gamepads"), TEXT("You are Sunshine. Your friend joins as Daydream"), TEXT("Type the address your friend sees") };
		const float CW = 470 * S, RowH = 62 * S;
		for (int32 I = 0; I < 3; I++)
		{
			const float RY = Y + I * (RowH + 10 * S);
			Card(Cx - CW / 2, RY, CW, RowH, 0.72f, false);
			DrawRect(Fade(Gold, 0.95f), Cx - CW / 2 + 14 * S, RY + 14 * S, 34 * S, 34 * S);
			Txt(FString::FromInt(I + 1), Cx - CW / 2 + 31 * S, RY + 17 * S, 18 * S, Ink, true, EAlign::Centre);
			Txt(Items[I], Cx - CW / 2 + 64 * S, RY + 10 * S, 19 * S, Cream, true);
			Txt(Notes[I], Cx - CW / 2 + 64 * S, RY + 36 * S, 12 * S, Soft);
		}
		Y += 3 * (RowH + 10 * S) + 14 * S;
		const int32 N = PC ? PC->NewGamePresses : 0;
		if (N >= 2) Txt(TEXT("Starting a NEW game: your saved game will be replaced.   Esc to cancel"), Cx, Y, 14 * S, Coral, true, EAlign::Centre);
		else if (N == 1) Txt(TEXT("Press N again to start a new game instead of continuing"), Cx, Y, 14 * S, Gold, false, EAlign::Centre);
		else if (!SaveInfo.IsEmpty()) Txt(FString::Printf(TEXT("Continuing your saved game  ·  %s  ·  N for a new game"), *SaveInfo), Cx, Y, 14 * S, Soft, false, EAlign::Centre);
		else Txt(TEXT("A new adventure. The game saves as you play."), Cx, Y, 14 * S, Soft, false, EAlign::Centre);
		Txt(TEXT("Esc to quit"), Cx, H - 40 * S, 12 * S, Soft, false, EAlign::Centre);
	}
	const UPBDGameInstance* GI = GetGameInstance() ? Cast<UPBDGameInstance>(GetGameInstance()) : nullptr;
	if (GI && !GI->Notice.IsEmpty())
	{
		const float NW = Measure(GI->Notice, 15 * S).X + 48 * S;
		Card(Cx - NW / 2, H - 110 * S, NW, 42 * S);
		Txt(GI->Notice, Cx, H - 99 * S, 15 * S, Coral, false, EAlign::Centre);
	}
}

void APBDHUD::DrawDialog(const APBDGameState* GS)
{
	const TArray<FString>& Lines = GS->DialogLines();
	if (!Lines.IsValidIndex(GS->DialogLine) || !GS->Level.Npcs.IsValidIndex(GS->DialogNpc)) return;
	const float W = FMath::Min(Canvas->ClipX - 40 * S, 860 * S), X = (Canvas->ClipX - W) / 2;
	const float Size = 18 * S, LineH = Size * 1.45f;
	const TArray<FString> Wrapped = Wrap(Lines[GS->DialogLine], W - 56 * S, Size);
	const float H = 58 * S + Wrapped.Num() * LineH + 34 * S, Y = Canvas->ClipY - H - 22 * S;
	Card(X, Y, W, H, 0.86f);
	Txt(GS->Level.Npcs[GS->DialogNpc].Name, X + 28 * S, Y + 16 * S, 16 * S, Gold, true);
	for (int32 I = 0; I < Wrapped.Num(); I++) Txt(Wrapped[I], X + 28 * S, Y + 50 * S + I * LineH, Size, Cream);
	// progress dots, and how to continue
	const int32 Count = Lines.Num();
	for (int32 I = 0; I < Count; I++)
		DrawRect(I == GS->DialogLine ? Gold : FLinearColor(1, 1, 1, 0.25f), X + 28 * S + I * 14 * S, Y + H - 20 * S, 8 * S, 4 * S);
	Txt(GS->DialogLine + 1 < Count ? TEXT("F / Enter  ›  next") : TEXT("F / Enter  ›  done"), X + W - 22 * S, Y + H - 28 * S, 12 * S, Soft, false, EAlign::Right);
}

void APBDHUD::DrawWorldLabels(const APBDGameState* GS, const APBDCat* Cat)
{
	const FVector Eye = Cat->GetActorLocation();
	// villagers' names when a cat is near
	for (const FPBDNpc& N : GS->Level.Npcs)
	{
		const FVector At = FPBDLevel::TileCentre(N.X, N.Y, GS->Level.SurfaceOf(GS->Level.At(N.X, N.Y)) * PBD_TILE + 135);
		const float D = FVector::Dist2D(At, Eye);
		if (D > 420 || GS->InDialog()) continue;
		const FVector P = Project(At);
		if (P.Z <= 0 || P.Y < 70 * S) continue;
		const float A = FMath::Clamp((420 - D) / 120, 0.f, 1.f);
		const FVector2D Sz = Measure(N.Name, 13 * S, true);
		Card(P.X - Sz.X / 2 - 10 * S, P.Y - 4 * S, Sz.X + 20 * S, Sz.Y + 8 * S, 0.7f * A, false);
		Txt(N.Name, P.X, P.Y, 13 * S, Fade(Cream, A), true, EAlign::Centre);
		if (D < 140) Txt(TEXT("F  talk"), P.X, P.Y + Sz.Y + 8 * S, 11 * S, Gold, true, EAlign::Centre);
	}
	// a red "!" over a watchdog that has spotted a cat
	if (GS->NightStartAt >= 0)
		for (int32 G = 0; G < GS->Level.Guards.Num(); G++)
		{
			if (!((GS->GuardsSeeing >> G) & 1)) continue;
			float Yaw = 0;
			const FVector2D Gp = GS->Level.GuardPos(G, GS->NightTime(), Yaw);
			const FVector P = Project(FVector(Gp.X * PBD_TILE, Gp.Y * PBD_TILE, 150));
			if (P.Z > 0) Txt(TEXT("!"), P.X, P.Y - 40 * S, 40 * S, Coral, true, EAlign::Centre);
		}
	// a marker over the next goal, with how far away it is
	FVector2D Goal;
	GS->Objective(Goal);
	if (Goal.X < 0) return;
	const FIntPoint T(FMath::RoundToInt(Goal.X), FMath::RoundToInt(Goal.Y));
	const FVector At(Goal.X * PBD_TILE, Goal.Y * PBD_TILE, GS->Level.SurfaceOf(GS->Level.At(T.X, T.Y)) * PBD_TILE + 160);
	const FVector P = Project(At);
	if (P.Z <= 0 || P.X < 0 || P.Y < 0 || P.X > Canvas->ClipX || P.Y > Canvas->ClipY) return;
	const float Pulse = 1 + FMath::Sin(GetWorld()->GetTimeSeconds() * 4) * 0.12f, R = 7 * S * Pulse;
	DrawRect(FLinearColor(0, 0, 0, 0.35f), P.X - R - 2 * S, P.Y - R - 2 * S, 2 * R + 4 * S, 2 * R + 4 * S);
	DrawRect(Gold, P.X - R, P.Y - R, 2 * R, 2 * R);
	Txt(FString::Printf(TEXT("%d m"), FMath::RoundToInt(FVector::Dist2D(At, Eye) / PBD_TILE)), P.X, P.Y + R + 4 * S, 11 * S, Cream, true, EAlign::Centre);
}

void APBDHUD::DrawEnding(const FString& Head, const FString& Line, float Since)
{
	const float A = FMath::Clamp(Since < 1 ? Since : (9 - Since) / 1.5f, 0.f, 1.f);
	const float Y = Canvas->ClipY * 0.3f;
	DrawRect(FLinearColor(Ink.R, Ink.G, Ink.B, 0.62f * A), 0, Y - 26 * S, Canvas->ClipX, 128 * S);
	DrawRect(Fade(Gold, 0.9f * A), 0, Y - 26 * S, Canvas->ClipX, 2 * S);
	DrawRect(Fade(Gold, 0.9f * A), 0, Y + 100 * S, Canvas->ClipX, 2 * S);
	Txt(Head, Canvas->ClipX / 2, Y - 8 * S, 13 * S, Fade(Gold, A), true, EAlign::Centre);
	// as big as fits: split screen halves are narrow
	float Size = 30 * S;
	const float Width = Measure(Line, Size, true).X;
	if (Width > Canvas->ClipX - 48 * S) Size *= (Canvas->ClipX - 48 * S) / Width;
	Txt(Line, Canvas->ClipX / 2, Y + 18 * S + (30 * S - Size) / 2, Size, Fade(Cream, A), true, EAlign::Centre);
}

void APBDHUD::DrawHUD()
{
	Super::DrawHUD();
	const APBDGameState* GS = GetWorld()->GetGameState<APBDGameState>();
	if (!GS || !Roboto) return;
	S = Canvas->ClipY / 720.f;
	const float W = Canvas->ClipX, H = Canvas->ClipY;
	if (!GS->LoadError.IsEmpty())
	{
		Txt(GS->LoadError, W / 2, H * 0.45f, 16 * S, Coral, true, EAlign::Centre);
		return;
	}
	const APBDPlayerController* PC = Cast<APBDPlayerController>(GetOwningPlayerController());
	if (GS->Mode == EPBDMode::Title)
	{
		DrawTitle(PC);
		return;
	}
	const APBDCat* Cat = PC ? PC->MyCat() : nullptr;
	if (!Cat || !Cat->Level)
	{
		Txt(TEXT("Joining..."), W / 2, H * 0.45f, 22 * S, Cream, true, EAlign::Centre);
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const float ServerNow = GS->GetServerWorldTimeSeconds();
	const float Since1 = ServerNow - GS->BellRungAt, Since2 = ServerNow - GS->Chapter2DoneAt;
	const float Since3 = ServerNow - GS->FestivalAt;
	const bool bEnding = (GS->bChapter1Done && Since1 >= 0 && Since1 < 9) || (GS->bChapter2Done && Since2 >= 0 && Since2 < 9) || (GS->bChapter3Done && Since3 >= 0 && Since3 < 9);
	const bool bTalking = GS->InDialog();
	DrawWorldLabels(GS, Cat);

	// the area's name, top centre, as a cat walks into it
	const FIntPoint T = Cat->Tile();
	const int32 Zone = GS->Level.ZoneAt(T.X, T.Y);
	if (Zone != LastZone && GS->Level.ZoneNames.IsValidIndex(Zone)) { LastZone = Zone; ZoneShownAt = Now; }
	const float ZoneAge = (float)(Now - ZoneShownAt);
	if (ZoneAge < 3.4f && GS->Level.ZoneNames.IsValidIndex(LastZone) && !bEnding)
	{
		const float A = FMath::Clamp(FMath::Min(ZoneAge / 0.4f, (3.4f - ZoneAge) / 0.7f), 0.f, 1.f);
		Txt(GS->Level.ZoneNames[LastZone].Name, W / 2, 30 * S, 30 * S, Fade(Cream, A), true, EAlign::Centre);
		DrawRect(Fade(Gold, 0.9f * A), W / 2 - 28 * S, 74 * S, 56 * S, 2 * S);
		Txt(GS->Level.ZoneNames[LastZone].Sub, W / 2, 82 * S, 14 * S, Fade(Soft, A), false, EAlign::Centre);
	}

	// bell pieces and fish, top left
	{
		const FString Bell = FString::Printf(TEXT("%d/3"), GS->Pieces), Fish = FString::Printf(TEXT("%d/%d"), GS->Fish, GS->FishTotal());
		const float Lab = 11 * S, Val = 17 * S;
		const float CW = 22 * S + Measure(TEXT("BELL"), Lab, true).X + 8 * S + Measure(Bell, Val, true).X + 22 * S + Measure(TEXT("FISH"), Lab, true).X + 8 * S + Measure(Fish, Val, true).X + 18 * S;
		Card(14 * S, 14 * S, CW, 38 * S, 0.7f, false);
		float X = 30 * S;
		Txt(TEXT("BELL"), X, 25 * S, Lab, Soft, true); X += Measure(TEXT("BELL"), Lab, true).X + 8 * S;
		Txt(Bell, X, 21 * S, Val, Gold, true); X += Measure(Bell, Val, true).X + 22 * S;
		Txt(TEXT("FISH"), X, 25 * S, Lab, Soft, true); X += Measure(TEXT("FISH"), Lab, true).X + 8 * S;
		Txt(Fish, X, 21 * S, Val, Sky, true);
	}

	// a quest starting or finishing, under the area name
	if (Now < GS->PopupUntil && !bEnding)
	{
		const float A = FMath::Clamp((float)(GS->PopupUntil - Now) / 0.5f, 0.f, 1.f);
		const bool bDone = GS->PopupHead.Contains(TEXT("complete"));
		const float PW = FMath::Max(Measure(GS->PopupText, 18 * S, true).X, 160 * S) + 56 * S, PY = 112 * S;
		Card(W / 2 - PW / 2, PY, PW, 62 * S, 0.8f * A);
		Txt(GS->PopupHead.ToUpper(), W / 2, PY + 10 * S, 11 * S, Fade(bDone ? Gold : Sky, A), true, EAlign::Centre);
		Txt(GS->PopupText, W / 2, PY + 28 * S, 18 * S, Fade(Cream, A), true, EAlign::Centre);
	}

	// the host waits for a friend: show the address to give them
	if (GS->Mode == EPBDMode::Online && GetNetMode() != NM_Client && Cat->Partner && !Cat->Partner->GetController())
	{
		const FString Addr = FString::Printf(TEXT("Waiting for your friend  ·  your address is %s"), *GS->HostAddress);
		const float AW = Measure(Addr, 16 * S, true).X + 56 * S, AY = H * 0.6f;
		Card(W / 2 - AW / 2, AY, AW, 64 * S);
		Txt(Addr, W / 2, AY + 12 * S, 16 * S, Gold, true, EAlign::Centre);
		Txt(TEXT("Same home network: they type this.  Internet: forward UDP port 7777 and share your public address."), W / 2, AY + 38 * S, 11 * S, Soft, false, EAlign::Centre);
	}

	// the granary crank: a gauge with a green zone and a swinging needle, while a cat stands at the crank
	for (int32 Y = 0; Y < GS->Level.H && !bTalking; Y++)
		for (int32 X = 0; X < GS->Level.W; X++)
		{
			if (GS->Level.At(X, Y) != TEXT('j') || FVector::Dist2D(FPBDLevel::TileCentre(X, Y), Cat->GetActorLocation()) > 160) continue;
			const float GW = 260 * S, GX = W / 2 - GW / 2, GY = H * 0.62f;
			Card(GX - 14 * S, GY - 34 * S, GW + 28 * S, 66 * S, 0.8f, false);
			Txt(TEXT("F when the needle is in the green"), W / 2, GY - 26 * S, 12 * S, Soft, false, EAlign::Centre);
			DrawRect(FLinearColor(1, 1, 1, 0.12f), GX, GY, GW, 14 * S);
			DrawRect(FLinearColor(0.4f, 0.85f, 0.45f, 0.9f), GX + GW * GS->Level.NeedleGreen.X, GY, GW * (GS->Level.NeedleGreen.Y - GS->Level.NeedleGreen.X), 14 * S);
			DrawRect(Cream, GX + GW * GS->Needle() - 2 * S, GY - 5 * S, 4 * S, 24 * S);
			Txt(FString::Printf(TEXT("hoist %d%%"), FMath::RoundToInt(GS->HoistH / FMath::Max(0.1f, GS->Level.HoistTop) * 100)), W / 2, GY + 18 * S, 11 * S, Gold, true, EAlign::Centre);
		}
	// the rooftop race: a countdown, then this cat's progress and a marker on its next ring
	if (GS->bRaceOn)
	{
		const float ToGo = GS->RaceGoAt - ServerNow;
		if (ToGo > 0) Txt(FString::FromInt(FMath::CeilToInt(ToGo)), W / 2, H * 0.3f, 72 * S, Gold, true, EAlign::Centre);
		else if (ToGo > -0.8f) Txt(TEXT("GO!"), W / 2, H * 0.3f, 72 * S, Gold, true, EAlign::Centre);
		const int32 Prog = GS->RaceProg.IsValidIndex(Cat->Id) ? GS->RaceProg[Cat->Id] : 0;
		if (GS->RaceWinner < 0) Txt(FString::Printf(TEXT("RING %d / %d"), FMath::Min(Prog + 1, GS->Level.RaceRings.Num()), GS->Level.RaceRings.Num()), W / 2, 112 * S, 16 * S, Gold, true, EAlign::Centre);
		if (GS->Level.RaceRings.IsValidIndex(Prog))
		{
			const FIntPoint R = GS->Level.RaceRings[Prog];
			const TCHAR RC = GS->Level.At(R.X, R.Y);
			const FVector P = Project(FPBDLevel::TileCentre(R.X, R.Y, (RC == TEXT('F') ? GS->Level.FenceH : GS->Level.SurfaceOf(RC)) * PBD_TILE + 120));
			if (P.Z > 0) Txt(TEXT("v"), P.X, P.Y - 20 * S, 26 * S, Gold, true, EAlign::Centre);
		}
	}
	// when a pull-up would work, say so (on both cats' screens)
	{
		const APBDCat* Up = nullptr;
		const APBDCat* Low = nullptr;
		FIntPoint Onto;
		if (!bTalking && Cat->CanPullUp(Up, Low, Onto))
		{
			const FString Key = GS->Mode == EPBDMode::Online ? TEXT("F") : Cat->Id == 0 ? TEXT("F") : TEXT("/");
			const FString Msg = Cat == Up ? FString::Printf(TEXT("%s   pull %s up"), *Key, *Low->CatName()) : FString::Printf(TEXT("%s   get pulled up by %s"), *Key, *Up->CatName());
			const float PW = Measure(Msg, 16 * S, true).X + 44 * S, PY = H * 0.66f;
			Card(W / 2 - PW / 2, PY, PW, 40 * S, 0.8f);
			Txt(Msg, W / 2, PY + 9 * S, 16 * S, Gold, true, EAlign::Centre);
		}
	}
	if (bTalking) DrawDialog(GS);
	else
	{
		// a message, centred above the bottom bar
		if (Now < GS->ToastUntil && !bEnding)
		{
			const float A = FMath::Clamp((float)(GS->ToastUntil - Now) / 0.4f, 0.f, 1.f);
			const TArray<FString> Lines = Wrap(GS->ToastMsg, FMath::Min(W - 80 * S, 620 * S), 16 * S);
			float TW = 0;
			for (const FString& L : Lines) TW = FMath::Max(TW, Measure(L, 16 * S).X);
			const float TH = Lines.Num() * 23 * S + 20 * S, TY = H - 128 * S - TH;
			Card(W / 2 - TW / 2 - 22 * S, TY, TW + 44 * S, TH, 0.8f * A, false);
			for (int32 I = 0; I < Lines.Num(); I++) Txt(Lines[I], W / 2, TY + 10 * S + I * 23 * S, 16 * S, Fade(Cream, A), false, EAlign::Centre);
		}
		// the next goal, bottom left
		FVector2D Goal;
		const FString Next = GS->Objective(Goal);
		const float NW = FMath::Min(W * 0.62f, 520 * S);
		const TArray<FString> NL = Wrap(Next, NW - 40 * S, 14 * S);
		const float NH = 34 * S + NL.Num() * 20 * S, NY = H - NH - 16 * S;
		Card(14 * S, NY, NW, NH, 0.74f);
		Txt(TEXT("NEXT"), 30 * S, NY + 9 * S, 10 * S, Gold, true);
		for (int32 I = 0; I < NL.Num(); I++) Txt(NL[I], 30 * S, NY + 25 * S + I * 20 * S, 14 * S, Cream);
		// the cat's name and what it carries, bottom right
		const FLinearColor CatCol = Cat->Id == 0 ? FLinearColor(0.6f, 0.9f, 0.68f) : FLinearColor(1.f, 0.66f, 0.56f);
		FString Carry;
		if (Cat->Carry == TEXT("key")) Carry = TEXT("carrying the tower key");
		else if (Cat->Carry == TEXT("basket")) Carry = TEXT("carrying Mother Pip's basket");
		else if (Cat->Carry == TEXT("gkey")) Carry = TEXT("carrying a giant golden key");
		else if (Cat->Carry == TEXT("lantern")) Carry = TEXT("carrying the Moon Lantern");
		const float RY = H - (Carry.IsEmpty() ? 44 : 60) * S;
		Txt(Cat->CatName(), W - 22 * S, RY, 17 * S, CatCol, true, EAlign::Right);
		if (!Carry.IsEmpty()) Txt(Carry, W - 22 * S, RY + 24 * S, 12 * S, Soft, false, EAlign::Right);
	}

	// chapter endings
	if (GS->bChapter3Done && Since3 >= 0 && Since3 < 9) DrawEnding(TEXT("CHAPTER 3 COMPLETE"), TEXT("The Moonlight Festival begins!"), Since3);
	else if (GS->bChapter2Done && Since2 >= 0 && Since2 < 9) DrawEnding(TEXT("CHAPTER 2 COMPLETE"), TEXT("Pawsbury's treasures are home again!"), Since2);
	else if (GS->bChapter1Done && Since1 >= 0 && Since1 < 9) DrawEnding(TEXT("CHAPTER 1 COMPLETE"), TEXT("The bell of Pawsbury rings again!"), Since1);
}
