// The level data shared with the web game: Content/Data/level.json, exported from index.html
// by tools/export-level.js. One tile is one metre (100 Unreal units); tile (x, y) sits at
// world (x * 100, y * 100), with y running south just like the rows of the web game's map.
#pragma once

#include "CoreMinimal.h"

constexpr float PBD_TILE = 100.f;

// one set of lines a villager says; When is a condition on the story, like "s.pieces === 3" (empty = always)
struct FPBDTalk { FString When; TArray<FString> Lines; };
struct FPBDNpc { FString Name, Kind, Quest, Start; int32 X = 0, Y = 0; TArray<FPBDTalk> Talk; };
struct FPBDItem { int32 X = 0, Y = 0; FString Kind; };
struct FPBDCatLook { FString Name; FLinearColor Body, Dark, Light, Scarf; };
struct FPBDZone { FString Name, Sub; };
// a raft shuttling along a column of water: tile X, from Z0 to Z1, with its own timing offset
struct FPBDRaft { int32 X = 0; float Z0 = 0, Z1 = 0, Phase = 0; };
// a watchdog of the night watch walking a loop (or back and forth along two points)
struct FPBDGuard { TArray<FVector2D> Path; float Speed = 1; };

struct FPBDLevel
{
	int32 W = 0, H = 0;
	TArray<FString> Map;        // Map[y][x] is one tile, as in the web game's MAP
	TArray<FString> Zones;      // the area each tile belongs to, one base-36 digit per tile
	TArray<FPBDZone> ZoneNames;
	TMap<TCHAR, float> Surface; // tiles cats can stand on, and how high (in tiles)
	FString Block, Snag;
	TArray<FIntPoint> Spawns, Crates;
	TArray<FPBDItem> Items;
	TArray<FPBDNpc> Npcs;
	TArray<FPBDCatLook> Cats;
	TMap<TCHAR, FLinearColor> PlateColours;
	// chapter 2, the night at the Old Keep
	TArray<FPBDRaft> Rafts;
	TArray<FPBDGuard> Guards;
	TArray<FIntPoint> KeepSpawn, Docks;
	FString SightBlock;
	// chapter 1's side challenges
	TArray<FIntPoint> RaceRings, RaceStart;
	float HoistTop = 2.3f, LoftH = 2.4f;
	FVector2D NeedleGreen = FVector2D(0.38f, 0.62f);
	// chapter 3, the Moonlight Festival
	FIntPoint SouthGate = FIntPoint(6, 27), Beacon = FIntPoint(33, 30), LanternSpot = FIntPoint(41, 34);
	float TimerTime = 2.4f, LaunchV = 7.6f, MillTime = 6.f;
	// seesaws: pairs of neighbouring seesaw tiles
	TArray<TPair<FIntPoint, FIntPoint>> Seesaws;
	float RaftH = 0.12f, RaftSpeed = 1.1f, RaftPause = 1.6f, ViewLen = 3.3f, ViewAng = 0.62f;
	// where a raft is (in tiles) T seconds into the night, as raftPos() in the web version
	FVector2D RaftPos(int32 I, float T) const;
	// where a watchdog is (in tiles) and which way it faces (Unreal yaw, degrees), as guardState()
	FVector2D GuardPos(int32 I, float T, float& Yaw) const;
	float Gravity = 12.5f, JumpV = 3.7f, Step = 0.21f, LedgeH = 0.9f, FenceH = 0.45f, CrateH = 0.84f, WallH = 1.4f, BackReach = 1.f;

	bool Load(FString& OutError);
	TCHAR At(int32 X, int32 Y) const { return (X < 0 || Y < 0 || X >= W || Y >= H) ? TEXT('#') : Map[Y][X]; }
	int32 ZoneAt(int32 X, int32 Y) const;
	float SurfaceOf(TCHAR C) const { const float* S = Surface.Find(C); return S ? *S : 0.f; }
	bool IsBlock(TCHAR C) const { int32 I; return Block.FindChar(C, I); }
	static FIntPoint TileOf(const FVector& P) { return FIntPoint(FMath::RoundToInt(P.X / PBD_TILE), FMath::RoundToInt(P.Y / PBD_TILE)); }
	static FVector TileCentre(int32 X, int32 Y, float Z = 0.f) { return FVector(X * PBD_TILE, Y * PBD_TILE, Z); }
	static FLinearColor Hex(const FString& S) { return FLinearColor(FColor::FromHex(S)); }
};
