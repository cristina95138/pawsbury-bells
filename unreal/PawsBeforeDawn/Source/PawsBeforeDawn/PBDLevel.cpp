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

	if (const TSharedPtr<FJsonObject>* NightObj = nullptr; J->TryGetObjectField(TEXT("night"), NightObj))
	{
		const TSharedPtr<FJsonObject>& Nt = *NightObj;
		for (const TSharedPtr<FJsonValue>& V : Nt->GetArrayField(TEXT("rafts")))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = V->AsArray();
			Rafts.Add({ (int32)A[0]->AsNumber(), (float)A[1]->AsNumber(), (float)A[2]->AsNumber(), (float)A[3]->AsNumber() });
		}
		for (const TSharedPtr<FJsonValue>& V : Nt->GetArrayField(TEXT("guards")))
		{
			FPBDGuard G;
			G.Speed = V->AsObject()->GetNumberField(TEXT("speed"));
			for (const TSharedPtr<FJsonValue>& P : V->AsObject()->GetArrayField(TEXT("path"))) G.Path.Add(FVector2D(P->AsArray()[0]->AsNumber(), P->AsArray()[1]->AsNumber()));
			Guards.Add(G);
		}
		auto NPoints = [&Nt](const TCHAR* Field, TArray<FIntPoint>& Out)
		{
			for (const TSharedPtr<FJsonValue>& V : Nt->GetArrayField(Field)) Out.Add(FIntPoint((int32)V->AsArray()[0]->AsNumber(), (int32)V->AsArray()[1]->AsNumber()));
		};
		NPoints(TEXT("keepSpawn"), KeepSpawn);
		NPoints(TEXT("docks"), Docks);
		SightBlock = Nt->GetStringField(TEXT("sightBlock"));
		RaftH = Nt->GetNumberField(TEXT("raftH"));
		RaftSpeed = Nt->GetNumberField(TEXT("raftSpeed"));
		RaftPause = Nt->GetNumberField(TEXT("raftPause"));
		ViewLen = Nt->GetNumberField(TEXT("viewLen"));
		ViewAng = Nt->GetNumberField(TEXT("viewAng"));
	}

	if (const TSharedPtr<FJsonObject>* ChObj = nullptr; J->TryGetObjectField(TEXT("challenges"), ChObj))
	{
		const TSharedPtr<FJsonObject>& Ch = *ChObj;
		for (const TSharedPtr<FJsonValue>& V : Ch->GetArrayField(TEXT("raceRings"))) RaceRings.Add(FIntPoint((int32)V->AsArray()[0]->AsNumber(), (int32)V->AsArray()[1]->AsNumber()));
		for (const TSharedPtr<FJsonValue>& V : Ch->GetArrayField(TEXT("raceStart"))) RaceStart.Add(FIntPoint((int32)V->AsArray()[0]->AsNumber(), (int32)V->AsArray()[1]->AsNumber()));
		HoistTop = Ch->GetNumberField(TEXT("hoistTop"));
		LoftH = Ch->GetNumberField(TEXT("loftH"));
		const TArray<TSharedPtr<FJsonValue>>& G = Ch->GetArrayField(TEXT("needleGreen"));
		NeedleGreen = FVector2D(G[0]->AsNumber(), G[1]->AsNumber());
	}
	if (const TSharedPtr<FJsonObject>* WoodObj = nullptr; J->TryGetObjectField(TEXT("wood"), WoodObj))
	{
		const TSharedPtr<FJsonObject>& Wd = *WoodObj;
		auto Pt = [&Wd](const TCHAR* F) { const TArray<TSharedPtr<FJsonValue>>& A = Wd->GetArrayField(F); return FIntPoint((int32)A[0]->AsNumber(), (int32)A[1]->AsNumber()); };
		SouthGate = Pt(TEXT("southGate"));
		Beacon = Pt(TEXT("beacon"));
		LanternSpot = Pt(TEXT("lanternSpot"));
		TimerTime = Wd->GetNumberField(TEXT("timer"));
		LaunchV = Wd->GetNumberField(TEXT("launchV"));
		MillTime = Wd->GetNumberField(TEXT("millTime"));
	}
	// seesaws are pairs of neighbouring seesaw tiles, as in the web version
	for (int32 Y = 0; Y < H; Y++)
		for (int32 X = 0; X < W && Y < Map.Num(); X++)
		{
			if (Map[Y][X] != TEXT('s')) continue;
			if (X + 1 < W && Map[Y][X + 1] == TEXT('s')) Seesaws.Add({ FIntPoint(X, Y), FIntPoint(X + 1, Y) });
			else if (Y + 1 < H && Map[Y + 1][X] == TEXT('s')) Seesaws.Add({ FIntPoint(X, Y), FIntPoint(X, Y + 1) });
		}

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

FVector2D FPBDLevel::RaftPos(int32 I, float T) const
{
	const FPBDRaft& R = Rafts[I];
	const float Travel = FMath::Abs(R.Z1 - R.Z0) / RaftSpeed, Cycle = 2 * (Travel + RaftPause);
	const float S = FMath::Fmod(FMath::Fmod(T + R.Phase, Cycle) + Cycle, Cycle);
	float F;
	if (S < RaftPause) F = 0;
	else if (S < RaftPause + Travel) F = (S - RaftPause) / Travel;
	else if (S < 2 * RaftPause + Travel) F = 1;
	else F = 1 - (S - 2 * RaftPause - Travel) / Travel;
	const float E = F < 0.5f ? 2 * F * F : 1 - FMath::Pow(-2 * F + 2, 2) / 2;
	return FVector2D(R.X, R.Z0 + (R.Z1 - R.Z0) * E);
}

FVector2D FPBDLevel::GuardPos(int32 I, float T, float& Yaw) const
{
	const FPBDGuard& G = Guards[I];
	TArray<FVector2D> Pts = G.Path;
	if (Pts.Num() > 2) { const FVector2D First = Pts[0]; Pts.Add(First); }
	else Pts = { G.Path[0], G.Path[1], G.Path[0] };
	TArray<float> Segs;
	float Total = 0;
	for (int32 K = 0; K + 1 < Pts.Num(); K++) { Segs.Add(FVector2D::Distance(Pts[K], Pts[K + 1])); Total += Segs.Last(); }
	float S = FMath::Fmod(FMath::Max(0.f, T) * G.Speed, Total);
	for (int32 K = 0; K < Segs.Num(); K++)
	{
		if (S <= Segs[K])
		{
			const FVector2D D = Pts[K + 1] - Pts[K];
			Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
			return Pts[K] + D * (Segs[K] > 0 ? S / Segs[K] : 0);
		}
		S -= Segs[K];
	}
	Yaw = 0;
	return Pts[0];
}
