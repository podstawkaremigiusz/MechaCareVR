#include "MCVirtualPadWidget.h"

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
#include "MCStyle.h"

namespace
{
	FText PadText(const TCHAR* Key)
	{
		return FText::FromString(FMCConfig::Get().Str(FString(TEXT("teksty.pad.")) + Key, Key));
	}
}

TSharedRef<SWidget> UMCVirtualPadWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildTree();
	}
	return Super::RebuildWidget();
}

UButton* UMCVirtualPadWidget::MakeButton(const FText& Label, float Width, float Height, const FLinearColor& Fill, UTextBlock** OutText)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	FButtonStyle Style;
	Style.SetNormal(MCStyle::Rounded(Fill, MCStyle::TileOutline(), 2.f, 14.f));
	Style.SetHovered(MCStyle::Rounded(Fill, MCStyle::Gold(), 3.f, 14.f));
	Style.SetPressed(MCStyle::Rounded(MCStyle::Teal(), MCStyle::Gold(), 3.f, 14.f));
	Style.SetNormalPadding(FMargin(4.f));
	Style.SetPressedPadding(FMargin(4.f));
	Button->SetStyle(Style);

	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(Label);
	Text->SetFont(MCStyle::Font(13, true));
	Text->SetColorAndOpacity(FSlateColor(MCStyle::Text()));
	Text->SetJustification(ETextJustify::Center);
	Text->SetAutoWrapText(true);
	Button->AddChild(Text);
	if (OutText)
	{
		*OutText = Text;
	}

	USizeBox* Size = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Size->SetWidthOverride(Width);
	Size->SetHeightOverride(Height);
	Size->SetContent(Button);
	return Button;
}

void UMCVirtualPadWidget::BuildTree()
{
	UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("PadRoot"));
	WidgetTree->RootWidget = Root;

	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Panel->SetBrush(MCStyle::Rounded(FLinearColor(0.02f, 0.03f, 0.06f, 0.78f), MCStyle::PanelOutline(), 2.f, 18.f));
	Panel->SetBrushColor(FLinearColor::White);
	Panel->SetPadding(FMargin(12.f));
	if (UOverlaySlot* S = Root->AddChildToOverlay(Panel))
	{
		S->SetHorizontalAlignment(HAlign_Right);
		S->SetVerticalAlignment(VAlign_Bottom);
		S->SetPadding(FMargin(0.f, 0.f, 24.f, 24.f));
	}

	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Panel->SetContent(Column);

	auto AddRow = [this, Column]() -> UHorizontalBox*
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Row))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 3.f));
		}
		return Row;
	};
	auto Add = [](UHorizontalBox* Row, UButton* Button)
	{
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(Button->GetParent()))
		{
			S->SetPadding(FMargin(3.f, 0.f));
		}
	};

	UTextBlock* Title = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Title->SetText(PadText(TEXT("tytul")));
	Title->SetFont(MCStyle::Font(12, true));
	Title->SetColorAndOpacity(FSlateColor(MCStyle::Yellow()));
	Title->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Title))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
	}

	const FLinearColor Normal = MCStyle::Tile();

	UHorizontalBox* Top = AddRow();
	UTextBlock* VoiceLabel = nullptr;
	UButton* Voice = MakeButton(PadText(TEXT("glos")), 104.f, 46.f, MCStyle::Teal(), &VoiceLabel);
	VoiceText = VoiceLabel;
	Voice->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnVoiceClicked);
	Add(Top, Voice);
	UButton* View = MakeButton(PadText(TEXT("widok")), 76.f, 46.f, Normal);
	View->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnViewClicked);
	Add(Top, View);
	UButton* Help = MakeButton(PadText(TEXT("pomoc")), 76.f, 46.f, MCStyle::HelpFill());
	Help->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnHelpClicked);
	Add(Top, Help);

	UHorizontalBox* UpRow = AddRow();
	UButton* Up = MakeButton(PadText(TEXT("gora")), 84.f, 46.f, Normal);
	Up->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnUpClicked);
	Add(UpRow, Up);

	UHorizontalBox* Middle = AddRow();
	UButton* Left = MakeButton(PadText(TEXT("lewo")), 84.f, 64.f, Normal);
	Left->OnPressed.AddDynamic(this, &UMCVirtualPadWidget::OnLeftPressed);
	Left->OnReleased.AddDynamic(this, &UMCVirtualPadWidget::OnLeftReleased);
	Add(Middle, Left);
	UButton* Ok = MakeButton(PadText(TEXT("ok")), 84.f, 64.f, MCStyle::Teal());
	Ok->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnOkClicked);
	Add(Middle, Ok);
	UButton* Right = MakeButton(PadText(TEXT("prawo")), 84.f, 64.f, Normal);
	Right->OnPressed.AddDynamic(this, &UMCVirtualPadWidget::OnRightPressed);
	Right->OnReleased.AddDynamic(this, &UMCVirtualPadWidget::OnRightReleased);
	Add(Middle, Right);

	UHorizontalBox* DownRow = AddRow();
	UButton* Down = MakeButton(PadText(TEXT("dol")), 84.f, 46.f, Normal);
	Down->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnDownClicked);
	Add(DownRow, Down);

	UHorizontalBox* Bottom = AddRow();
	UTextBlock* WalkLabel = nullptr;
	UButton* Walk = MakeButton(PadText(TEXT("spacer_idz")), 170.f, 52.f, MCStyle::Teal(), &WalkLabel);
	WalkText = WalkLabel;
	Walk->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnWalkClicked);
	Add(Bottom, Walk);
	UButton* Back = MakeButton(PadText(TEXT("wroc")), 84.f, 52.f, Normal);
	Back->OnClicked.AddDynamic(this, &UMCVirtualPadWidget::OnBackClicked);
	Add(Bottom, Back);

	UTextBlock* Hint = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Hint->SetText(PadText(TEXT("mysz")));
	Hint->SetFont(MCStyle::Font(10, false));
	Hint->SetColorAndOpacity(FSlateColor(MCStyle::SubText()));
	Hint->SetJustification(ETextJustify::Center);
	if (UVerticalBoxSlot* S = Column->AddChildToVerticalBox(Hint))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
}

void UMCVirtualPadWidget::UpdateState(bool bWalkMode, bool bWalking, const FText& VoiceLabel)
{
	if (VoiceText)
	{
		VoiceText->SetText(VoiceLabel);
	}
	if (WalkText && (bWalkMode != bLastWalkMode || bWalking != bLastWalking))
	{
		bLastWalkMode = bWalkMode;
		bLastWalking = bWalking;
		WalkText->SetText(PadText(bWalking ? TEXT("spacer_stop") : TEXT("spacer_idz")));
	}
}

void UMCVirtualPadWidget::ReturnFocusToGame()
{
	// Po kliknięciu klawiatura ma dalej sterować grą, a nie przyciskiem.
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
	}
}

void UMCVirtualPadWidget::OnLeftPressed()   { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadTurn(-1, true); } }
void UMCVirtualPadWidget::OnLeftReleased()  { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadTurn(-1, false); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnRightPressed()  { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadTurn(1, true); } }
void UMCVirtualPadWidget::OnRightReleased() { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadTurn(1, false); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnUpClicked()     { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadVertical(1); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnDownClicked()   { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadVertical(-1); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnOkClicked()     { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadAction(EMCPadAction::Ok); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnWalkClicked()   { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadAction(EMCPadAction::Walk); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnBackClicked()   { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadAction(EMCPadAction::Back); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnHelpClicked()   { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadAction(EMCPadAction::Help); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnVoiceClicked()  { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadAction(EMCPadAction::Voice); } ReturnFocusToGame(); }
void UMCVirtualPadWidget::OnViewClicked()   { if (OwnerCharacter.IsValid()) { OwnerCharacter->PadAction(EMCPadAction::Calibrate); } ReturnFocusToGame(); }
