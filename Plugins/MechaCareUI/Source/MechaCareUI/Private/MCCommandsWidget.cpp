#include "MCCommandsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "MCConfig.h"
#include "MCStyle.h"

namespace
{
	int32 CardFontSize(int32 Size)
	{
		const float TextScale = FMath::Clamp(static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.skala_tekstu"), 1.0)), 0.8f, 1.6f);
		return FMath::RoundToInt(Size * TextScale);
	}
}

TSharedRef<SWidget> UMCCommandsWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		UBorder* Frame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Frame->SetBrush(MCStyle::Rounded(MCStyle::PanelBg(), MCStyle::Teal(), 4.f, 28.f));
		Frame->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.93f));
		Frame->SetPadding(FMargin(24.f, 20.f));
		// Stała szerokość tekstu + ScaleBox: przy wielu komendach całość się zmniejsza, nic nie jest ucinane.
		UScaleBox* Fit = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Fit->SetStretch(EStretch::ScaleToFit);
		Fit->SetStretchDirection(EStretchDirection::DownOnly);
		USizeBox* Width = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Width->SetWidthOverride(560.f);
		Fit->SetContent(Width);
		Frame->SetContent(Fit);
		List = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Width->SetContent(List);
		WidgetTree->RootWidget = Frame;
		Fill(); // treść mogła przyjść, zanim widżet został zbudowany
	}
	return Super::RebuildWidget();
}

void UMCCommandsWidget::SetContent(const FText& Title, const TArray<FText>& Lines)
{
	PendingTitle = Title;
	PendingLines = Lines;
	Fill();
}

void UMCCommandsWidget::Fill()
{
	if (!List || !WidgetTree)
	{
		return;
	}
	List->ClearChildren();

	UTextBlock* Header = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Header->SetText(PendingTitle);
	Header->SetFont(MCStyle::Font(CardFontSize(34), true));
	Header->SetColorAndOpacity(FSlateColor(MCStyle::Yellow()));
	Header->SetAutoWrapText(true);
	if (UVerticalBoxSlot* S = List->AddChildToVerticalBox(Header))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	for (const FText& Line : PendingLines)
	{
		UTextBlock* Item = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Item->SetText(Line);
		Item->SetFont(MCStyle::Font(CardFontSize(28), false));
		Item->SetColorAndOpacity(FSlateColor(MCStyle::Text()));
		Item->SetAutoWrapText(true);
		if (UVerticalBoxSlot* S = List->AddChildToVerticalBox(Item))
		{
			S->SetPadding(FMargin(0.f, 4.f));
		}
	}
}
