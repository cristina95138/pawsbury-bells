#include "PBDGameInstance.h"
#include "Engine/Engine.h"

void UPBDGameInstance::Init()
{
	Super::Init();
	GEngine->OnNetworkFailure().AddUObject(this, &UPBDGameInstance::OnNetworkFailure);
	GEngine->OnTravelFailure().AddUObject(this, &UPBDGameInstance::OnTravelFailure);
}

void UPBDGameInstance::OnNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Type, const FString& Error)
{
	switch (Type)
	{
	case ENetworkFailure::ConnectionLost:
	case ENetworkFailure::ConnectionTimeout:
		Notice = TEXT("Lost the connection to the other computer.");
		break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
		Notice = TEXT("You and your friend have different versions of the game. Both of you need the latest one (the itch app updates it).");
		break;
	case ENetworkFailure::PendingConnectionFailure:
		Notice = Error.Contains(TEXT("two cats")) ? TEXT("That game already has two cats playing.")
			: TEXT("Couldn't join. Check the address, and that your friend is hosting.");
		break;
	default:
		Notice = TEXT("The online game ended.");
		break;
	}
}

void UPBDGameInstance::OnTravelFailure(UWorld* World, ETravelFailure::Type Type, const FString& Error)
{
	Notice = TEXT("Couldn't reach that address. Check it, and that your friend is hosting.");
}
