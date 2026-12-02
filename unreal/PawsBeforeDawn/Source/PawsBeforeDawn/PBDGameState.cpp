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
	World->Build(Level);
	bBuilt = true;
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

void APBDGameState::OnRep_Progress()
{
	// the friend's computer keeps its own copy, so either player can continue later
	if (Progress.bValid)
	{
		PBDSave::Write(Progress);
		UE_LOG(LogTemp, Display, TEXT("PBD saved a copy of the host's progress (%.0f s played)"), Progress.PlaySeconds);
	}
}
