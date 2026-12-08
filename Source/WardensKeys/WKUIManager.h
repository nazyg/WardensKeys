// Warden's Keys - spawned in every game level by UWKGameInstance.
// Shows the main menu at start, the Esc/P pause menu, and short HUD messages
// (ALARM!, Exit locked, Exit unlocked) in place of the old Print String debug text.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "WKUIManager.generated.h"

class SWKMenu;
class STextBlock;
class SWidget;
class APlayerController;
class APawn;

UCLASS(NotPlaceable, Transient)
class WARDENSKEYS_API AWKUIManager : public AActor
{
	GENERATED_BODY()

public:
	AWKUIManager();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Shows a short message in the middle-top of the screen. */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	void ShowMessage(const FText& Message, FLinearColor Color, float Duration = 2.f);

private:
	enum class EPendingAction : uint8 { None, Play, Resume, Restart, MainMenu, Quit };

	void Setup(APlayerController* PC);
	void OpenMenu(bool bPause);
	void CloseMenu();
	void TogglePause();
	void RunPendingAction();
	void ReloadLevel(bool bShowMainMenuAfter);

	void WatchGameplay(float DeltaSeconds);

	/** Adds "E Search" to the controls hint line at the top of WBP_HUD. */
	void PatchHudHint();
	bool bHudHintPatched = false;

	UFUNCTION()
	void HandlePawnOverlap(AActor* OverlappedActor, AActor* OtherActor);

	void AddToViewport(TSharedRef<SWidget> Widget, int32 ZOrder);
	void RemoveFromViewport(TSharedPtr<SWidget> Widget);

	bool bSetupDone = false;
	bool bMenuOpen = false;
	bool bMenuIsPause = false;
	bool bSavedDebugMessages = true;
	bool bExitUnlockedShown = false;
	bool bTrapsUseOverlap = false;
	int32 LastKeysCollected = -1;
	EPendingAction PendingAction = EPendingAction::None;

	float MessageTimeLeft = 0.f;
	float ExitLockedCooldown = 0.f;

	TSharedPtr<SWKMenu> MenuWidget;
	TSharedPtr<SWidget> MessageRoot;
	TSharedPtr<STextBlock> MessageText;

	TWeakObjectPtr<APawn> WatchedPawn;

	TArray<TWeakObjectPtr<AActor>> AlarmTraps;
	TArray<bool> AlarmTrapArmed;
};
