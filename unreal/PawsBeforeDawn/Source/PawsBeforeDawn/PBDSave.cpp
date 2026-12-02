#include "PBDSave.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"

namespace
{
	const TCHAR* SaveSlotName = TEXT("PawsBeforeDawn");
	// test runs (-pbdnosave) neither read nor overwrite the player's save
	bool NoSave() { return FParse::Param(FCommandLine::Get(), TEXT("pbdnosave")); }
}

bool PBDSave::Exists()
{
	if (NoSave()) return false;
	return UGameplayStatics::DoesSaveGameExist(SaveSlotName, 0);
}

bool PBDSave::Read(FPBDProgress& Out)
{
	if (NoSave()) return false;
	const UPBDSaveGame* S = Cast<UPBDSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, 0));
	if (!S || !S->Progress.bValid || S->Progress.CatPos.Num() != 2 || S->Progress.CamYaw.Num() != 2) return false;
	Out = S->Progress;
	return true;
}

void PBDSave::Write(const FPBDProgress& P)
{
	if (NoSave()) return;
	UPBDSaveGame* S = Cast<UPBDSaveGame>(UGameplayStatics::CreateSaveGameObject(UPBDSaveGame::StaticClass()));
	S->Progress = P;
	S->Progress.SavedAt = FDateTime::Now();
	UGameplayStatics::SaveGameToSlot(S, SaveSlotName, 0);
}

FString PBDSave::Describe()
{
	FPBDProgress P;
	if (!Read(P)) return FString();
	const FTimespan Ago = FDateTime::Now() - P.SavedAt;
	const FString When = Ago.GetTotalMinutes() < 1 ? TEXT("just now")
		: Ago.GetTotalHours() < 1 ? FString::Printf(TEXT("%d min ago"), (int32)Ago.GetTotalMinutes())
		: Ago.GetTotalDays() < 1 ? FString::Printf(TEXT("%d h ago"), (int32)Ago.GetTotalHours())
		: P.SavedAt.ToString(TEXT("%d %b"));
	return FString::Printf(TEXT("saved %s, %d min played"), *When, (int32)(P.PlaySeconds / 60));
}
