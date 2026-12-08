#include "WKUIManager.h"
#include "WKGameInstance.h"
#include "SWKMenu.h"

#include "Components/InputComponent.h"
#include "Components/TextBlock.h"
#include "UObject/UObjectIterator.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "WKUIManager"

namespace WKUI
{
	// Reads a bool variable from a Blueprint actor. Returns false in bFound if the variable doesn't exist.
	static bool ReadBool(const UObject* Obj, FName Name, bool& bFound)
	{
		bFound = false;
		if (!Obj) return false;
		if (const FBoolProperty* Prop = FindFProperty<FBoolProperty>(Obj->GetClass(), Name))
		{
			bFound = true;
			return Prop->GetPropertyValue_InContainer(Obj);
		}
		return false;
	}

	// Reads an int (or float) variable from a Blueprint object. Returns INDEX_NONE if missing.
	static int32 ReadInt(const UObject* Obj, FName Name)
	{
		if (!Obj) return INDEX_NONE;
		if (const FNumericProperty* Prop = CastField<FNumericProperty>(Obj->GetClass()->FindPropertyByName(Name)))
		{
			const void* Value = Prop->ContainerPtrToValuePtr<void>(Obj);
			return Prop->IsInteger()
				? static_cast<int32>(Prop->GetSignedIntPropertyValue(Value))
				: FMath::RoundToInt(Prop->GetFloatingPointPropertyValue(Value));
		}
		return INDEX_NONE;
	}

	static bool IsBlueprintNamed(const AActor* Actor, const TCHAR* Prefix)
	{
		return Actor && Actor->GetClass()->GetName().StartsWith(Prefix);
	}

	const FLinearColor Red(1.f, 0.15f, 0.1f);
	const FLinearColor Yellow(1.f, 0.8f, 0.1f);
	const FLinearColor Green(0.25f, 1.f, 0.35f);
	const FLinearColor Gold(1.f, 0.78f, 0.25f);
}

AWKUIManager::AWKUIManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetActorHiddenInGame(true);
	SetCanBeDamaged(false);
}

void AWKUIManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Real time, so the message timer and cooldowns also run while the game is paused.
	const float RealDelta = static_cast<float>(FApp::GetDeltaTime());

	if (!bSetupDone)
	{
		APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
		if (PC && PC->GetPawn())
		{
			// Runs on the first frame after every BeginPlay, so the character's own
			// "Set Input Mode Game Only" has already happened and won't undo the menu.
			Setup(PC);
		}
		return;
	}

	RunPendingAction();

	if (MessageTimeLeft > 0.f)
	{
		MessageTimeLeft -= RealDelta;
		if (MessageTimeLeft <= 0.f && MessageRoot.IsValid())
		{
			MessageRoot->SetVisibility(EVisibility::Collapsed);
		}
	}
	ExitLockedCooldown = FMath::Max(0.f, ExitLockedCooldown - RealDelta);

	if (!bHudHintPatched)
	{
		PatchHudHint();
	}

	WatchGameplay(DeltaSeconds);
}

void AWKUIManager::PatchHudHint()
{
	// The HUD widget's top line lists the controls; append the search key to it.
	for (TObjectIterator<UTextBlock> It; It; ++It)
	{
		UTextBlock* Block = *It;
		if (!Block || Block->GetWorld() != GetWorld()) continue;
		const FString Current = Block->GetText().ToString();
		if (Current.Contains(TEXT("E Search")))
		{
			bHudHintPatched = true;
			return;
		}
		if (Current.EndsWith(TEXT("C Crouch")))
		{
			Block->SetText(FText::FromString(Current + TEXT(" · E Search")));
			bHudHintPatched = true;
			return;
		}
	}
}

void AWKUIManager::Setup(APlayerController* PC)
{
	bSetupDone = true;

	// Hide all Print String debug text on screen. The messages the player needs are shown by ShowMessage instead.
	if (GEngine)
	{
		bSavedDebugMessages = GEngine->bEnableOnScreenDebugMessages;
		GEngine->bEnableOnScreenDebugMessages = false;
		GEngine->ClearOnScreenDebugMessages();
	}

	// HUD message line.
	SAssignNew(MessageText, STextBlock)
		.Font(FCoreStyle::GetDefaultFontStyle("Bold", 36))
		.Justification(ETextJustify::Center)
		.ShadowOffset(FVector2D(2.f, 2.f))
		.ShadowColorAndOpacity(FLinearColor::Black);

	MessageRoot = SNew(SBox)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Top)
		.Padding(FMargin(0.f, 140.f, 0.f, 0.f))
		.Visibility(EVisibility::Collapsed)
		[
			MessageText.ToSharedRef()
		];
	AddToViewport(MessageRoot.ToSharedRef(), 500);

	// Esc and P open the pause menu. (In the editor, Esc stops Play, so use P there.)
	EnableInput(PC);
	if (InputComponent)
	{
		InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &AWKUIManager::TogglePause).bExecuteWhenPaused = true;
		InputComponent->BindKey(EKeys::P, IE_Pressed, this, &AWKUIManager::TogglePause).bExecuteWhenPaused = true;
	}

	// Alarm traps: watch their IsArmed variable so ALARM! shows exactly when a trap goes off.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (WKUI::IsBlueprintNamed(*It, TEXT("BP_AlarmTrap")))
		{
			bool bFound = false;
			const bool bArmed = WKUI::ReadBool(*It, TEXT("IsArmed"), bFound);
			if (!bFound)
			{
				bTrapsUseOverlap = true;
			}
			AlarmTraps.Add(*It);
			AlarmTrapArmed.Add(bArmed);
		}
	}

	const UWKGameInstance* GI = Cast<UWKGameInstance>(GetGameInstance());
	if (!GI || GI->bShowMainMenu)
	{
		OpenMenu(false);
	}
}

void AWKUIManager::WatchGameplay(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}

	// Follow the player's pawn so we see what it walks into.
	APawn* Pawn = PC->GetPawn();
	if (Pawn != WatchedPawn.Get())
	{
		if (APawn* Old = WatchedPawn.Get())
		{
			Old->OnActorBeginOverlap.RemoveDynamic(this, &AWKUIManager::HandlePawnOverlap);
		}
		if (Pawn)
		{
			Pawn->OnActorBeginOverlap.AddUniqueDynamic(this, &AWKUIManager::HandlePawnOverlap);
		}
		WatchedPawn = Pawn;
	}

	// ALARM! when a trap goes from armed to not armed.
	for (int32 i = 0; i < AlarmTraps.Num(); ++i)
	{
		bool bFound = false;
		const bool bArmed = WKUI::ReadBool(AlarmTraps[i].Get(), TEXT("IsArmed"), bFound);
		if (!bFound)
		{
			continue;
		}
		if (AlarmTrapArmed[i] && !bArmed)
		{
			ShowMessage(LOCTEXT("Alarm", "ALARM!"), WKUI::Red, 2.f);
		}
		AlarmTrapArmed[i] = bArmed;
	}

	// Key pickup and exit unlocked, read from the game mode (falls back to the player character).
	const UObject* KeyOwner = World->GetAuthGameMode();
	if (WKUI::ReadInt(KeyOwner, TEXT("KeysCollected")) == INDEX_NONE)
	{
		KeyOwner = Pawn;
	}
	const int32 Collected = WKUI::ReadInt(KeyOwner, TEXT("KeysCollected"));
	const int32 Required = WKUI::ReadInt(KeyOwner, TEXT("KeysRequired"));
	if (Collected != INDEX_NONE && Required > 0)
	{
		if (LastKeysCollected >= 0 && Collected > LastKeysCollected)
		{
			if (Collected >= Required && !bExitUnlockedShown)
			{
				bExitUnlockedShown = true;
				ShowMessage(LOCTEXT("ExitUnlocked", "All keys found! The exit is open."), WKUI::Green, 3.f);
			}
			else if (Collected < Required)
			{
				ShowMessage(FText::Format(LOCTEXT("KeyCollected", "Key collected  {0} / {1}"), Collected, Required), WKUI::Gold, 1.5f);
			}
		}
		LastKeysCollected = Collected;
	}
}

void AWKUIManager::HandlePawnOverlap(AActor* OverlappedActor, AActor* OtherActor)
{
	if (WKUI::IsBlueprintNamed(OtherActor, TEXT("BP_Exit")))
	{
		bool bFound = false;
		const bool bUnlocked = WKUI::ReadBool(OtherActor, TEXT("IsUnlocked"), bFound);
		if (bFound && !bUnlocked && ExitLockedCooldown <= 0.f)
		{
			ExitLockedCooldown = 2.5f;
			ShowMessage(LOCTEXT("ExitLocked", "Exit locked: find all the keys"), WKUI::Yellow, 2.f);
		}
	}
	else if (bTrapsUseOverlap && WKUI::IsBlueprintNamed(OtherActor, TEXT("BP_AlarmTrap")))
	{
		ShowMessage(LOCTEXT("Alarm", "ALARM!"), WKUI::Red, 2.f);
	}
}

void AWKUIManager::ShowMessage(const FText& Message, FLinearColor Color, float Duration)
{
	if (!MessageText.IsValid() || !MessageRoot.IsValid())
	{
		return;
	}
	MessageText->SetText(Message);
	MessageText->SetColorAndOpacity(FSlateColor(Color));
	MessageRoot->SetVisibility(EVisibility::HitTestInvisible);
	MessageTimeLeft = Duration;
}

void AWKUIManager::TogglePause()
{
	if (bMenuOpen)
	{
		if (bMenuIsPause)
		{
			PendingAction = EPendingAction::Resume;
		}
		return;
	}
	// The win/lose screen pauses the game too; don't open the pause menu on top of it.
	if (UGameplayStatics::IsGamePaused(this))
	{
		return;
	}
	OpenMenu(true);
}

void AWKUIManager::OpenMenu(bool bPause)
{
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (bMenuOpen || !PC)
	{
		return;
	}

	TWeakObjectPtr<AWKUIManager> WeakThis(this);
	auto Queue = [WeakThis](EPendingAction Action)
	{
		return FSimpleDelegate::CreateLambda([WeakThis, Action]()
		{
			if (WeakThis.IsValid())
			{
				// Run on the next tick, not inside the button's own click handler.
				WeakThis->PendingAction = Action;
			}
		});
	};

	MenuWidget = SNew(SWKMenu)
		.bIsPauseMenu(bPause)
		.OnPlayOrResume(Queue(bPause ? EPendingAction::Resume : EPendingAction::Play))
		.OnRestart(Queue(EPendingAction::Restart))
		.OnMainMenu(Queue(EPendingAction::MainMenu))
		.OnQuit(Queue(EPendingAction::Quit));

	AddToViewport(MenuWidget.ToSharedRef(), 1000);
	bMenuOpen = true;
	bMenuIsPause = bPause;

	UGameplayStatics::SetGamePaused(this, true);

	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(MenuWidget);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
}

void AWKUIManager::CloseMenu()
{
	if (!bMenuOpen)
	{
		return;
	}
	RemoveFromViewport(MenuWidget);
	MenuWidget.Reset();
	bMenuOpen = false;

	UGameplayStatics::SetGamePaused(this, false);

	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void AWKUIManager::RunPendingAction()
{
	const EPendingAction Action = PendingAction;
	PendingAction = EPendingAction::None;

	switch (Action)
	{
	case EPendingAction::Play:
		if (UWKGameInstance* GI = Cast<UWKGameInstance>(GetGameInstance()))
		{
			GI->bShowMainMenu = false;
		}
		CloseMenu();
		break;
	case EPendingAction::Resume:
		CloseMenu();
		break;
	case EPendingAction::Restart:
		ReloadLevel(false);
		break;
	case EPendingAction::MainMenu:
		ReloadLevel(true);
		break;
	case EPendingAction::Quit:
		UKismetSystemLibrary::QuitGame(this, GetWorld()->GetFirstPlayerController(), EQuitPreference::Quit, false);
		break;
	default:
		break;
	}
}

void AWKUIManager::ReloadLevel(bool bShowMainMenuAfter)
{
	if (UWKGameInstance* GI = Cast<UWKGameInstance>(GetGameInstance()))
	{
		GI->bShowMainMenu = bShowMainMenuAfter;
	}
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void AWKUIManager::AddToViewport(TSharedRef<SWidget> Widget, int32 ZOrder)
{
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		Viewport->AddViewportWidgetContent(Widget, ZOrder);
	}
}

void AWKUIManager::RemoveFromViewport(TSharedPtr<SWidget> Widget)
{
	if (!Widget.IsValid())
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
}

void AWKUIManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveFromViewport(MenuWidget);
	RemoveFromViewport(MessageRoot);
	MenuWidget.Reset();
	MessageRoot.Reset();
	MessageText.Reset();

	if (APawn* Pawn = WatchedPawn.Get())
	{
		Pawn->OnActorBeginOverlap.RemoveDynamic(this, &AWKUIManager::HandlePawnOverlap);
	}

	if (bSetupDone && GEngine)
	{
		GEngine->bEnableOnScreenDebugMessages = bSavedDebugMessages;
	}

	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
