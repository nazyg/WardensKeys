// Warden's Keys - main menu and pause menu, built in Slate.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Brushes/SlateColorBrush.h"

class SWidgetSwitcher;

class SWKMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SWKMenu) : _bIsPauseMenu(false) {}
		SLATE_ARGUMENT(bool, bIsPauseMenu)
		SLATE_EVENT(FSimpleDelegate, OnPlayOrResume)
		SLATE_EVENT(FSimpleDelegate, OnRestart)
		SLATE_EVENT(FSimpleDelegate, OnMainMenu)
		SLATE_EVENT(FSimpleDelegate, OnQuit)
	SLATE_END_ARGS()

	SWKMenu();
	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedRef<SWidget> MakeButton(const FText& Label, FSimpleDelegate Action);
	void ShowControls(bool bShow);

	bool bIsPauseMenu = false;
	FSimpleDelegate OnPlayOrResume;
	TSharedPtr<SWidgetSwitcher> Switcher;
	FSlateColorBrush BackgroundBrush;
	FSlateColorBrush PanelBrush;
};
