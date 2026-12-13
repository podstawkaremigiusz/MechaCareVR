#include "MCWorldCardWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "MCStyle.h"

TSharedRef<SWidget> UMCWorldCardWidget::RebuildWidget()
{
	EnsureRoot();
	return Super::RebuildWidget();
}

void UMCWorldCardWidget::EnsureRoot()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("CardRoot"));
		WidgetTree->RootWidget = Root;
	}
}

void UMCWorldCardWidget::ShowImage(UTexture2D* Texture)
{
	EnsureRoot();
	if (!Root)
	{
		return;
	}
	Root->ClearChildren();
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Image->SetBrushFromTexture(Texture, false);
	if (UOverlaySlot* S = Root->AddChildToOverlay(Image))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}
}

void UMCWorldCardWidget::ShowCard(const FText& Title, const FText& Subtitle)
{
	EnsureRoot();
	if (!Root)
	{
		return;
	}
	Root->ClearChildren();

	UBorder* Plate = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Plate->SetBrush(MCStyle::Rounded(MCStyle::Hex(TEXT("1C1A17")), MCStyle::Hex(TEXT("B08D57")), 4.f, 10.f));
	Plate->SetBrushColor(FLinearColor::White);
	Plate->SetPadding(FMargin(24.f, 14.f));
	Plate->SetHorizontalAlignment(HAlign_Center);
	Plate->SetVerticalAlignment(VAlign_Center);
	if (UOverlaySlot* S = Root->AddChildToOverlay(Plate))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Fill);
	}

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Plate->SetContent(Box);

	UTextBlock* TitleText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	TitleText->SetText(Title);
	TitleText->SetFont(MCStyle::Font(34, true));
	TitleText->SetColorAndOpacity(FSlateColor(MCStyle::Hex(TEXT("F3E3C3"))));
	TitleText->SetJustification(ETextJustify::Center);
	TitleText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(TitleText))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
	}

	UTextBlock* SubText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	SubText->SetText(Subtitle);
	SubText->SetFont(MCStyle::Font(24, false));
	SubText->SetColorAndOpacity(FSlateColor(MCStyle::Hex(TEXT("CBB894"))));
	SubText->SetJustification(ETextJustify::Center);
	SubText->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(SubText))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetPadding(FMargin(0.f, 6.f, 0.f, 0.f));
	}
}
