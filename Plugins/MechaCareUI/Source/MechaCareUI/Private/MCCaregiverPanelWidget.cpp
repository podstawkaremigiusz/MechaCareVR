#include "MCCaregiverPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "MCCharacter.h"
#include "MCConfig.h"
#include "MCInterfaceComponent.h"
#include "MCSessionSubsystem.h"
#include "MCStyle.h"

namespace
{
	FString CareStr(const FString& Key)
	{
		return FMCConfig::Get().Str(TEXT("teksty.opiekun.") + Key, Key);
	}

	FText CareText(const FString& Key)
	{
		return FText::FromString(CareStr(Key));
	}
}

TSharedRef<SWidget> UMCCaregiverPanelWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UTextBlock* UMCCaregiverPanelWidget::AddLine(UVerticalBox* Box, int32 Size, bool bBold, const FLinearColor& Color, float TopPadding)
{
	UTextBlock* Line = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Line->SetFont(MCStyle::Font(Size, bBold));
	Line->SetColorAndOpacity(FSlateColor(Color));
	Line->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Line))
	{
		S->SetPadding(FMargin(0.f, TopPadding, 0.f, 0.f));
	}
	return Line;
}

UButton* UMCCaregiverPanelWidget::AddButton(UHorizontalBox* Row, const FText& Label, const FLinearColor& Fill)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	Style.SetNormal(MCStyle::Rounded(Fill, MCStyle::TileOutline(), 1.5f, 8.f));
	Style.SetHovered(MCStyle::Rounded(Fill, MCStyle::Gold(), 2.f, 8.f));
	Style.SetPressed(MCStyle::Rounded(MCStyle::Teal(), MCStyle::Gold(), 2.f, 8.f));
	Style.SetNormalPadding(FMargin(8.f, 5.f));
	Style.SetPressedPadding(FMargin(8.f, 5.f));
	Button->SetStyle(Style);

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(Label);
	Text->SetFont(MCStyle::Font(10, true));
	Text->SetColorAndOpacity(FSlateColor(MCStyle::Text()));
	Text->SetJustification(ETextJustify::Center);
	Button->AddChild(Text);

	if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Button))
	{
		S->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	}
	return Button;
}

void UMCCaregiverPanelWidget::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CareRoot"));
	WidgetTree->RootWidget = Root;

	USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Width->SetWidthOverride(390.f);
	if (UOverlaySlot* S = Root->AddChildToOverlay(Width))
	{
		S->SetHorizontalAlignment(HAlign_Left);
		S->SetVerticalAlignment(VAlign_Top);
		S->SetPadding(FMargin(20.f, 20.f, 0.f, 0.f));
	}

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(MCStyle::Rounded(FLinearColor(0.02f, 0.03f, 0.06f, 0.82f), MCStyle::PanelOutline(), 2.f, 14.f));
	Panel->SetBrushColor(FLinearColor::White);
	Panel->SetPadding(FMargin(16.f, 12.f));
	Width->SetContent(Panel);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Box);

	UTextBlock* Title = AddLine(Box, 14, true, MCStyle::Yellow(), 0.f);
	Title->SetText(CareText(TEXT("tytul")));
	UTextBlock* HideHint = AddLine(Box, 9, false, MCStyle::Muted(), 0.f);
	HideHint->SetText(CareText(TEXT("ukryj")));

	SeniorText = AddLine(Box, 12, true, MCStyle::Text(), 8.f);
	TimeText = AddLine(Box, 12, false, MCStyle::Text());
	ScreenText = AddLine(Box, 12, false, MCStyle::Text());
	VoiceText = AddLine(Box, 12, false, MCStyle::Text());
	CountsText = AddLine(Box, 11, false, MCStyle::SubText());

	// Alarm wezwania pomocy
	AlertBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	AlertBorder->SetBrush(MCStyle::Rounded(MCStyle::HelpFill(), MCStyle::HelpOutline(), 2.f, 10.f));
	AlertBorder->SetBrushColor(FLinearColor::White);
	AlertBorder->SetPadding(FMargin(10.f, 8.f));
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(AlertBorder))
	{
		S->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}
	UVerticalBox* AlertBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	AlertBorder->SetContent(AlertBox);
	AlertText = AddLine(AlertBox, 13, true, MCStyle::Text(), 0.f);
	UHorizontalBox* AlertRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* S = AlertBox->AddChildToVerticalBox(AlertRow))
	{
		S->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
	AddButton(AlertRow, CareText(TEXT("przyjalem")), MCStyle::Teal())->OnClicked.AddDynamic(this, &UMCCaregiverPanelWidget::OnAcknowledgeClicked);
	AlertBorder->SetVisibility(ESlateVisibility::Collapsed);

	// Przyciski opiekuna
	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Buttons))
	{
		S->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
	}
	AddButton(Buttons, CareText(TEXT("plus5")), MCStyle::Tile())->OnClicked.AddDynamic(this, &UMCCaregiverPanelWidget::OnExtendClicked);
	AddButton(Buttons, CareText(TEXT("widok")), MCStyle::Tile())->OnClicked.AddDynamic(this, &UMCCaregiverPanelWidget::OnCalibrateClicked);
	AddButton(Buttons, CareText(TEXT("zakoncz")), MCStyle::HelpFill())->OnClicked.AddDynamic(this, &UMCCaregiverPanelWidget::OnEndClicked);

	UTextBlock* EventsTitle = AddLine(Box, 11, true, MCStyle::Yellow(), 10.f);
	EventsTitle->SetText(CareText(TEXT("zdarzenia_tytul")));
	EventsText = AddLine(Box, 10, false, MCStyle::SubText());
}

void UMCCaregiverPanelWidget::Refresh(float DeltaSeconds)
{
	AMCCharacter* Character = OwnerCharacter.Get();
	UMCSessionSubsystem* Session = Character ? Character->GetSession() : nullptr;
	UMCInterfaceComponent* Logic = Character ? Character->GetUILogic() : nullptr;
	if (!Session || !Logic || !SeniorText)
	{
		return;
	}

	SeniorText->SetText(FText::FromString(FMCConfig::Format(CareStr(TEXT("senior")), {
		{ TEXT("pseudonim"), FMCConfig::Get().Str(TEXT("profil.pseudonim"), TEXT("senior")) } })));

	if (Session->IsSessionActive())
	{
		const int32 Seconds = FMath::FloorToInt(Session->GetSessionMinutes() * 60.f);
		TimeText->SetText(FText::FromString(FMCConfig::Format(CareStr(TEXT("czas")), {
			{ TEXT("czas"), FString::Printf(TEXT("%02d:%02d"), Seconds / 60, Seconds % 60) },
			{ TEXT("limit"), FString::FromInt(FMath::RoundToInt(Session->GetLimitMinutes())) } })));
	}
	else
	{
		TimeText->SetText(CareText(TEXT("sesja_zakonczona")));
	}

	const FString Place = Logic->GetPlaceLabel();
	ScreenText->SetText(FText::FromString(FMCConfig::Format(CareStr(TEXT("ekran")), {
		{ TEXT("ekran"), Logic->GetScreenLabel() }, { TEXT("miejsce"), Place.IsEmpty() ? TEXT("-") : Place } })));

	const TCHAR* VoiceKey = TEXT("glos_wylaczony");
	switch (Session->GetVoiceState())
	{
	case EMCVoiceState::Listening: VoiceKey = TEXT("glos_slucha"); break;
	case EMCVoiceState::Paused:    VoiceKey = TEXT("glos_wstrzymany"); break;
	case EMCVoiceState::Starting:  VoiceKey = TEXT("glos_start"); break;
	default: break;
	}
	VoiceText->SetText(CareText(VoiceKey));

	CountsText->SetText(FText::FromString(FMCConfig::Format(CareStr(TEXT("liczniki")), {
		{ TEXT("glos"), FString::FromInt(Session->GetVoiceCommandCount()) },
		{ TEXT("joystick"), FString::FromInt(Session->GetJoystickCommandCount()) },
		{ TEXT("cwiczenia"), FString::FromInt(Session->GetExerciseCount()) },
		{ TEXT("dobrze"), FString::FromInt(Session->GetExerciseCorrectCount()) } })));

	if (Session->IsHelpPending())
	{
		Blink += DeltaSeconds;
		const bool bBright = FMath::Fmod(Blink, 1.f) < 0.5f;
		AlertBorder->SetVisibility(ESlateVisibility::Visible);
		AlertBorder->SetBrush(MCStyle::Rounded(bBright ? MCStyle::Hex(TEXT("DC2626")) : MCStyle::HelpFill(), MCStyle::HelpOutline(), 2.f, 10.f));
		AlertText->SetText(FText::FromString(FMCConfig::Format(CareStr(TEXT("wezwanie")), {
			{ TEXT("czas"), Session->GetHelpTime().ToString(TEXT("%H:%M:%S")) } })));
	}
	else
	{
		Blink = 0.f;
		AlertBorder->SetVisibility(ESlateVisibility::Collapsed);
	}

	EventsText->SetText(FText::FromString(FString::Join(Session->GetRecentLines(), TEXT("\n"))));
}

void UMCCaregiverPanelWidget::ReturnFocusToGame()
{
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void UMCCaregiverPanelWidget::OnAcknowledgeClicked()
{
	if (AMCCharacter* Character = OwnerCharacter.Get())
	{
		if (UMCInterfaceComponent* Logic = Character->GetUILogic())
		{
			Logic->NotifyCaregiverComing();
		}
	}
	ReturnFocusToGame();
}

void UMCCaregiverPanelWidget::OnExtendClicked()
{
	if (AMCCharacter* Character = OwnerCharacter.Get())
	{
		if (UMCSessionSubsystem* Session = Character->GetSession())
		{
			Session->ExtendLimit(5.f);
		}
		if (UMCInterfaceComponent* Logic = Character->GetUILogic())
		{
			Logic->ShowToast(CareText(TEXT("przedluzono")));
		}
	}
	ReturnFocusToGame();
}

void UMCCaregiverPanelWidget::OnCalibrateClicked()
{
	if (AMCCharacter* Character = OwnerCharacter.Get())
	{
		if (UMCInterfaceComponent* Logic = Character->GetUILogic())
		{
			Logic->HandleCalibrateButton();
		}
	}
	ReturnFocusToGame();
}

void UMCCaregiverPanelWidget::OnEndClicked()
{
	if (AMCCharacter* Character = OwnerCharacter.Get())
	{
		if (UMCInterfaceComponent* Logic = Character->GetUILogic())
		{
			Logic->HandleStopSessionButton();
		}
	}
	ReturnFocusToGame();
}
