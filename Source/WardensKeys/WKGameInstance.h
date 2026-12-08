// Warden's Keys - game instance that adds the menus and HUD messages to every game level.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "WKGameInstance.generated.h"

UCLASS()
class WARDENSKEYS_API UWKGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	virtual void Init() override;
	virtual void Shutdown() override;

	/** True until the player presses Play. Set back to true by "Main Menu" in the pause menu. */
	UPROPERTY(BlueprintReadWrite, Category = "Menus")
	bool bShowMainMenu = true;

private:
	void HandleWorldActorsInitialized(const UWorld::FActorsInitializedParams& Params);

	FDelegateHandle ActorsInitializedHandle;
};
