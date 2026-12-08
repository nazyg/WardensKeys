#include "SWKMenu.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "InputCoreTypes.h"

#define LOCTEXT_NAMESPACE "WKMenu"

namespace WKMenuStyle
{
	const FLinearColor Gold(1.0f, 0.78f, 0.25f, 1.0f);
	const FLinearColor Soft(0.85f, 0.85f, 0.9f, 1.0f);
}

SWKMenu::SWKMenu()
	: BackgroundBrush(FLinearColor(0.f, 0.f, 0.f, 0.9f))
	, PanelBrush(FLinearColor(0.05f, 0.05f, 0.07f, 0.95f))
{
}

void SWKMenu::Construct(const FArguments& InArgs)
{
	bIsPauseMenu = InArgs._bIsPauseMenu;
	OnPlayOrResume = InArgs._OnPlayOrResume;

	BackgroundBrush = FSlateColorBrush(bIsPauseMenu ? FLinearColor(0.f, 0.f, 0.f, 0.6f) : FLinearColor(0.01f, 0.01f, 0.02f, 0.97f));

	const FText Title = bIsPauseMenu ? LOCTEXT("Paused", "PAUSED") : LOCTEXT("Title", "WARDEN'S KEYS");
	const FText Subtitle = bIsPauseMenu
		? FText::GetEmpty()
		: LOCTEXT("Subtitle", "Collect 5 keys. Reach the exit. Don't get caught.");

	const FText ControlsText = LOCTEXT("ControlsBody",
		"W A S D          Move\n"
		"Mouse            Look\n"
		"Left Shift       Sprint (uses stamina)\n"
		"C                Crouch (harder to spot)\n"
		"E                Search lockers, drawers and crates\n"
		"Space            Jump\n"
		"Esc / P          Pause\n"
		"\n"
		"Goal: find 5 of the 10 hidden keys, then reach the exit.\n"
		"Stay out of the Wardens' sight and avoid the alarm traps.");

	TSharedRef<SVerticalBox> Buttons = SNew(SVerticalBox);
	Buttons->AddSlot().AutoHeight().Padding(8)
		[ MakeButton(bIsPauseMenu ? LOCTEXT("Resume", "RESUME") : LOCTEXT("Play", "PLAY"), InArgs._OnPlayOrResume) ];
	if (bIsPauseMenu)
	{
		Buttons->AddSlot().AutoHeight().Padding(8)[ MakeButton(LOCTEXT("Restart", "RESTART"), InArgs._OnRestart) ];
	}
	Buttons->AddSlot().AutoHeight().Padding(8)
		[ MakeButton(LOCTEXT("Controls", "CONTROLS"), FSimpleDelegate::CreateSP(this, &SWKMenu::ShowControls, true)) ];
	if (bIsPauseMenu)
	{
		Buttons->AddSlot().AutoHeight().Padding(8)[ MakeButton(LOCTEXT("MainMenu", "MAIN MENU"), InArgs._OnMainMenu) ];
	}
	Buttons->AddSlot().AutoHeight().Padding(8)[ MakeButton(LOCTEXT("Quit", "QUIT"), InArgs._OnQuit) ];

	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot()
		[
			SNew(SImage).Image(&BackgroundBrush)
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(STextBlock)
				.Text(Title)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 64))
				.ColorAndOpacity(WKMenuStyle::Gold)
				.ShadowOffset(FVector2D(3.f, 3.f))
				.ShadowColorAndOpacity(FLinearColor::Black)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 40)
			[
				SNew(STextBlock)
				.Text(Subtitle)
				.Visibility(Subtitle.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 22))
				.ColorAndOpacity(WKMenuStyle::Soft)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SAssignNew(Switcher, SWidgetSwitcher)
				+ SWidgetSwitcher::Slot().HAlign(HAlign_Center)
				[
					SNew(SBox).WidthOverride(360.f)[ Buttons ]
				]
				+ SWidgetSwitcher::Slot().HAlign(HAlign_Center)
				[
					SNew(SBorder)
					.BorderImage(&PanelBrush)
					.Padding(FMargin(40.f, 28.f))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 16)
						[
							SNew(STextBlock)
							.Text(LOCTEXT("ControlsTitle", "CONTROLS"))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 30))
							.ColorAndOpacity(WKMenuStyle::Gold)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 20)
						[
							SNew(STextBlock)
							.Text(ControlsText)
							.Font(FCoreStyle::GetDefaultFontStyle("Mono", 18))
							.ColorAndOpacity(WKMenuStyle::Soft)
						]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[
							SNew(SBox).WidthOverride(240.f)
							[
								MakeButton(LOCTEXT("Back", "BACK"), FSimpleDelegate::CreateSP(this, &SWKMenu::ShowControls, false))
							]
						]
					]
				]
			]
		]
	];
}

TSharedRef<SWidget> SWKMenu::MakeButton(const FText& Label, FSimpleDelegate Action)
{
	return SNew(SButton)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(24.f, 10.f))
		.OnClicked_Lambda([Action]()
		{
			Action.ExecuteIfBound();
			return FReply::Handled();
		})
		[
			SNew(STextBlock)
			.Text(Label)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
		];
}

void SWKMenu::ShowControls(bool bShow)
{
	if (Switcher.IsValid())
	{
		Switcher->SetActiveWidgetIndex(bShow ? 1 : 0);
	}
}

FReply SWKMenu::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::P)
	{
		if (Switcher.IsValid() && Switcher->GetActiveWidgetIndex() == 1)
		{
			ShowControls(false);
			return FReply::Handled();
		}
		if (bIsPauseMenu)
		{
			OnPlayOrResume.ExecuteIfBound();
			return FReply::Handled();
		}
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE
