#include "PBDGameState.h"
#include "Net/UnrealNetwork.h"
#include "PBDWorld.h"

void APBDGameState::BeginPlay()
{
	Super::BeginPlay();
	EnsureLevel();
}

void APBDGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(APBDGameState, Mode);
	DOREPLIFETIME(APBDGameState, Progress);
	DOREPLIFETIME(APBDGameState, Pieces);
	DOREPLIFETIME(APBDGameState, Fish);
	DOREPLIFETIME(APBDGameState, TakenItems);
	DOREPLIFETIME(APBDGameState, Quests);
	DOREPLIFETIME(APBDGameState, QuestsDone);
	DOREPLIFETIME(APBDGameState, Talked);
	DOREPLIFETIME(APBDGameState, bBasket);
	DOREPLIFETIME(APBDGameState, bLeversDone);
	DOREPLIFETIME(APBDGameState, bChapter1Done);
	DOREPLIFETIME(APBDGameState, LeverPulledAt);
	DOREPLIFETIME(APBDGameState, GatesOpen);
	DOREPLIFETIME(APBDGameState, DialogNpc);
	DOREPLIFETIME(APBDGameState, DialogVariant);
	DOREPLIFETIME(APBDGameState, DialogLine);
	DOREPLIFETIME(APBDGameState, BellRungAt);
	DOREPLIFETIME(APBDGameState, TileChanges);
}

bool APBDGameState::EnsureLevel()
{
	if (bBuilt || bTried) return bBuilt;
	bTried = true;
	if (!Level.Load(LoadError))
	{
		UE_LOG(LogTemp, Error, TEXT("Paws Before Dawn: %s"), *LoadError);
		return false;
	}
	World = GetWorld()->SpawnActor<APBDWorld>();
	World->Build(Level, this);
	bBuilt = true;
	ApplyTiles();
	return true;
}

void APBDGameState::Toast(const FString& Msg)
{
	if (HasAuthority()) MulticastToast(Msg);
}

void APBDGameState::MulticastToast_Implementation(const FString& Msg)
{
	ToastMsg = Msg;
	ToastUntil = GetWorld()->GetTimeSeconds() + 3.5 + Msg.Len() / 30.0;
}

void APBDGameState::QuestPopup(const FString& Head, const FString& Text)
{
	if (HasAuthority()) MulticastPopup(Head, Text);
}

void APBDGameState::MulticastPopup_Implementation(const FString& Head, const FString& Text)
{
	PopupHead = Head;
	PopupText = Text;
	PopupUntil = GetWorld()->GetTimeSeconds() + 4;
}

void APBDGameState::Burst(const FVector& At, const FLinearColor& Col, int32 Count)
{
	if (HasAuthority()) MulticastBurst(At, Col, Count);
}

void APBDGameState::MulticastBurst_Implementation(FVector At, FLinearColor Col, int32 Count)
{
	if (World) World->Burst(At, Col, Count);
}

void APBDGameState::ChangeTile(int32 X, int32 Y, TCHAR C)
{
	if (!HasAuthority()) return;
	TileChanges.Add(FIntVector(X, Y, (int32)C));
	ApplyTiles();
}

void APBDGameState::OnRep_Tiles()
{
	ApplyTiles();
}

void APBDGameState::ApplyTiles()
{
	if (!bBuilt) return;
	for (; TilesApplied < TileChanges.Num(); TilesApplied++)
	{
		const FIntVector& T = TileChanges[TilesApplied];
		if (T.X < 0 || T.Y < 0 || T.X >= Level.W || T.Y >= Level.H) continue;
		Level.Map[T.Y][T.X] = (TCHAR)T.Z;
		World->RebuildTile(Level, T.X, T.Y);
	}
}

void APBDGameState::OnRep_Progress()
{
	// the friend's computer keeps its own copy, so either player can continue later
	if (Progress.bValid)
	{
		PBDSave::Write(Progress);
		UE_LOG(LogTemp, Display, TEXT("PBD saved a copy of the host's progress (%.0f s played)"), Progress.PlaySeconds);
	}
}

bool APBDGameState::TowerDoorOpen() const
{
	for (const FString& Row : Level.Map) if (Row.Contains(TEXT("+"))) return false;
	return true;
}

const TArray<FString>& APBDGameState::DialogLines() const
{
	static const TArray<FString> None;
	if (!Level.Npcs.IsValidIndex(DialogNpc) || !Level.Npcs[DialogNpc].Talk.IsValidIndex(DialogVariant)) return None;
	return Level.Npcs[DialogNpc].Talk[DialogVariant].Lines;
}

bool APBDGameState::ItemInPlay(int32 Item) const
{
	if (!Level.Items.IsValidIndex(Item)) return false;
	const FPBDItem& It = Level.Items[Item];
	// chapter 1 takes place in the six village areas (zones 0 to 5)
	const int32 Zone = Level.ZoneAt(It.X, It.Y);
	return Zone >= 0 && Zone <= 5 && (It.Kind == TEXT("piece") || It.Kind == TEXT("key") || It.Kind == TEXT("basket") || It.Kind == TEXT("fish"));
}

int32 APBDGameState::FishTotal() const
{
	int32 N = 1; // Mother Pip's fish pie
	for (int32 I = 0; I < Level.Items.Num(); I++) if (ItemInPlay(I) && Level.Items[I].Kind == TEXT("fish")) N++;
	return N;
}

FString APBDGameState::Objective(FVector2D& Where) const
{
	// follows objective() in the web version, chapter 1
	auto Has = [this](const TCHAR* Kind, int32 X = -1, int32 Y = -1)
	{
		for (int32 I = 0; I < Level.Items.Num(); I++)
		{
			const FPBDItem& It = Level.Items[I];
			if (It.Kind == Kind && !Taken(I) && ItemInPlay(I) && (X < 0 || (It.X == X && It.Y == Y))) return true;
		}
		return false;
	};
	if (bChapter1Done) { Where = FVector2D(-1, -1); return TEXT("Chapter 1 is complete! More chapters are on their way to this version."); }
	if (!Talked.Contains(0)) { Where = FVector2D(7, 18); return TEXT("Talk to Barley the Sheepdog in Cottage Lane"); }
	if (Has(TEXT("piece"), 22, 15)) { Where = FVector2D(22, 15); return TEXT("Get the bell piece on the Village Green, past the gold gate"); }
	if (Has(TEXT("piece"), 33, 16)) { Where = FVector2D(33, 16); return TEXT("Bridge the brook in Tansy's Garden for the next bell piece"); }
	if (!bLeversDone) { Where = FVector2D(22, 6); return TEXT("Pull both levers in Market Square at the same time"); }
	if (Has(TEXT("piece"), 30, 2)) { Where = FVector2D(30, 2); return TEXT("Climb the castle ledges for the last bell piece"); }
	if (!TowerDoorOpen())
	{
		if (Has(TEXT("key"))) { Where = FVector2D(32, 3); return TEXT("Grab the tower key on the castle ledges"); }
		Where = FVector2D(12, 6);
		return TEXT("Take the key to the bell tower door, by Brother Thistle");
	}
	Where = FVector2D(5.5f, 5.5f);
	return TEXT("Stand together under the bell in the tower");
}
