#include "PBDLevel.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

bool FPBDLevel::Load(FString& OutError)
{
	const FString Path = FPaths::ProjectContentDir() / TEXT("Data/level.json");
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		OutError = FString::Printf(TEXT("Could not read %s. Run: node tools/export-level.js"), *Path);
		return false;
	}
	TSharedPtr<FJsonObject> J;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), J) || !J.IsValid())
	{
		OutError = TEXT("level.json is not valid JSON");
		return false;
	}

	W = J->GetIntegerField(TEXT("width"));
	H = J->GetIntegerField(TEXT("height"));
	auto Strings = [&J](const TCHAR* Field, TArray<FString>& Out)
	{
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(Field)) Out.Add(V->AsString());
	};
	auto Points = [&J](const TCHAR* Field, TArray<FIntPoint>& Out)
	{
		for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(Field))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
			Out.Add(FIntPoint((int32)A[0]->AsNumber(), (int32)A[1]->AsNumber()));
		}
	};
	Strings(TEXT("map"), Map);
	Strings(TEXT("zones"), Zones);
	Points(TEXT("spawns"), Spawns);
	Points(TEXT("crates"), Crates);
	Block = J->GetStringField(TEXT("block"));
	Snag = J->GetStringField(TEXT("snag"));

	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("zoneNames")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		ZoneNames.Add({ O->GetStringField(TEXT("name")), O->GetStringField(TEXT("sub")) });
	}
	for (const auto& P : J->GetObjectField(TEXT("surface"))->Values) Surface.Add(FString(P.Key)[0], (float)P.Value->AsNumber());
	for (const auto& P : J->GetObjectField(TEXT("plateColours"))->Values) PlateColours.Add(FString(P.Key)[0], Hex(P.Value->AsString()));
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("items")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		Items.Add({ O->GetIntegerField(TEXT("x")), O->GetIntegerField(TEXT("y")), O->GetStringField(TEXT("kind")) });
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("npcs")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		FPBDNpc N;
		N.Name = O->GetStringField(TEXT("name"));
		N.Kind = O->GetStringField(TEXT("kind"));
		N.Quest = O->GetStringField(TEXT("quest"));
		N.Start = O->GetStringField(TEXT("start"));
		N.X = O->GetIntegerField(TEXT("x"));
		N.Y = O->GetIntegerField(TEXT("y"));
		for (const TSharedPtr<FJsonValue>& T : O->GetArrayField(TEXT("talk")))
		{
			const TSharedPtr<FJsonObject>& TO = T->AsObject();
			FPBDTalk Talk;
			Talk.When = TO->GetStringField(TEXT("when"));
			for (const TSharedPtr<FJsonValue>& L : TO->GetArrayField(TEXT("lines"))) Talk.Lines.Add(L->AsString());
			N.Talk.Add(Talk);
		}
		Npcs.Add(N);
	}
	for (const TSharedPtr<FJsonValue>& V : J->GetArrayField(TEXT("cats")))
	{
		const TSharedPtr<FJsonObject>& O = V->AsObject();
		Cats.Add({ O->GetStringField(TEXT("name")), Hex(O->GetStringField(TEXT("body"))), Hex(O->GetStringField(TEXT("dark"))),
			Hex(O->GetStringField(TEXT("light"))), Hex(O->GetStringField(TEXT("scarf"))) });
	}
	const TSharedPtr<FJsonObject>& Ph = J->GetObjectField(TEXT("physics"));
	Gravity = Ph->GetNumberField(TEXT("G"));
	JumpV = Ph->GetNumberField(TEXT("JUMP_V"));
	Step = Ph->GetNumberField(TEXT("STEP"));
	LedgeH = Ph->GetNumberField(TEXT("LEDGE_H"));
	FenceH = Ph->GetNumberField(TEXT("FENCE_H"));
	CrateH = Ph->GetNumberField(TEXT("CRATE_H"));
	WallH = Ph->GetNumberField(TEXT("WALL_H"));
	BackReach = Ph->GetNumberField(TEXT("BACK_REACH"));

	if (W <= 0 || Map.Num() != H || Zones.Num() != H || Cats.Num() != 2 || Spawns.Num() != 2)
	{
		OutError = TEXT("level.json is missing parts of the level");
		return false;
	}
	for (int32 Y = 0; Y < H; Y++)
		if (Map[Y].Len() != W || Zones[Y].Len() != W)
		{
			OutError = FString::Printf(TEXT("level.json row %d has the wrong width"), Y);
			return false;
		}
	return true;
}

int32 FPBDLevel::ZoneAt(int32 X, int32 Y) const
{
	if (X < 0 || Y < 0 || X >= W || Y >= H) return -1;
	const TCHAR C = Zones[Y][X];
	return C <= TEXT('9') ? C - TEXT('0') : C - TEXT('a') + 10;
}
