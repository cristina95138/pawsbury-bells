#include "PBDHUD.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "PBDCat.h"
#include "PBDGameMode.h"
#include "PBDPlayerController.h"

void APBDHUD::Centred(const FString& Text, float Y, float Scale, const FLinearColor& Col, bool bPanel)
{
	UFont* Font = GEngine->GetLargeFont();
	float W = 0, H = 0;
	GetTextSize(Text, W, H, Font, Scale);
	const float X = (Canvas->ClipX - W) / 2;
	if (bPanel) DrawRect(FLinearColor(0.12f, 0.09f, 0.16f, 0.6f * Col.A), X - 16, Y - 8, W + 32, H + 16);
	DrawText(Text, Col, X, Y, Font, Scale);
}

void APBDHUD::DrawHUD()
{
	Super::DrawHUD();
	const APBDGameMode* GM = GetWorld()->GetAuthGameMode<APBDGameMode>();
	if (!GM) return;
	const float S = Canvas->ClipY / 720.f;
	if (!GM->LoadError.IsEmpty())
	{
		Centred(GM->LoadError, Canvas->ClipY * 0.45f, 1.2f * S, FLinearColor(1, 0.6f, 0.5f), true);
		return;
	}
	const APBDPlayerController* PC = Cast<APBDPlayerController>(GetOwningPlayerController());
	const APBDCat* Cat = PC ? PC->MyCat() : nullptr;
	if (!Cat) return;

	const double Now = GetWorld()->GetTimeSeconds();
	const FIntPoint T = Cat->Tile();
	const int32 Zone = GM->Level.ZoneAt(T.X, T.Y);
	if (Zone != LastZone && GM->Level.ZoneNames.IsValidIndex(Zone)) { LastZone = Zone; ZoneShownAt = Now; }
	if (Now - ZoneShownAt < 3.2 && GM->Level.ZoneNames.IsValidIndex(LastZone))
	{
		const float A = (float)FMath::Clamp((3.2 - (Now - ZoneShownAt)) / 0.6, 0.0, 1.0);
		Centred(GM->Level.ZoneNames[LastZone].Name, 40 * S, 1.7f * S, FLinearColor(1, 0.95f, 0.82f, A), true);
		Centred(GM->Level.ZoneNames[LastZone].Sub, 92 * S, 1.0f * S, FLinearColor(0.85f, 0.8f, 0.95f, A), false);
	}
	if (Now < GM->ToastUntil) Centred(GM->ToastMsg, Canvas->ClipY - 120 * S, 1.1f * S, FLinearColor(1, 0.95f, 0.82f), true);
	DrawText(Cat->CatName(), Cat->Id == 0 ? FLinearColor(0.65f, 0.9f, 0.7f) : FLinearColor(1, 0.7f, 0.6f), 16 * S, Canvas->ClipY - 44 * S, GEngine->GetLargeFont(), 1.2f * S);
}
