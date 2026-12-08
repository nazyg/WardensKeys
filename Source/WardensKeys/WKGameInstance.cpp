#include "WKGameInstance.h"
#include "WKUIManager.h"

void UWKGameInstance::Init()
{
	Super::Init();
	ActorsInitializedHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &UWKGameInstance::HandleWorldActorsInitialized);
}

void UWKGameInstance::Shutdown()
{
	FWorldDelegates::OnWorldInitializedActors.Remove(ActorsInitializedHandle);
	Super::Shutdown();
}

void UWKGameInstance::HandleWorldActorsInitialized(const UWorld::FActorsInitializedParams& Params)
{
	UWorld* World = Params.World;
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != this)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.ObjectFlags |= RF_Transient;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	World->SpawnActor<AWKUIManager>(AWKUIManager::StaticClass(), FTransform::Identity, SpawnParams);
}
