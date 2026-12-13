#include "MCPanelWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "MCConfig.h"
#include "MCStyle.h"

namespace
{
	FText PanelText(const TCHAR* Key)
	{
		return FText::FromString(FMCConfig::Get().Str(FString(TEXT("teksty.")) + Key, FString(TEXT("[")) + Key + TEXT("]")));
	}

	constexpr float TileRadius = 26.f;
	constexpr float PanelRadius = 40.f;
	constexpr float FocusOutline = 8.f;
	constexpr float NormalOutline = 3.f;
}

// ---------------------------------------------------------------------------
// Budowa stałej części drzewa: panel, nagłówek, miejsce na treść, pasek podpowiedzi,
// komunikat u góry i napisy na dole.
// ---------------------------------------------------------------------------

TSharedRef<SWidget> UMCPanelWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		BuildStaticTree();
	}
	return Super::RebuildWidget();
}

void UMCPanelWidget::BuildStaticTree()
{
	RootOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = RootOverlay;

	// Panel główny
	PanelSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PanelSize"));
	PanelOverlaySlot = RootOverlay->AddChildToOverlay(PanelSize);
	PanelOverlaySlot->SetHorizontalAlignment(HAlign_Fill);
	PanelOverlaySlot->SetVerticalAlignment(VAlign_Fill);

	PanelBorder = MakeBorder(MCStyle::PanelBg(), MCStyle::PanelOutline(), 4.f, PanelRadius, FMargin(40.f, 30.f));
	PanelSize->SetContent(PanelBorder);

	UVerticalBox* PanelBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	PanelBorder->SetContent(PanelBox);

	// Nagłówek: po lewej powitanie / nazwa miejsca, po prawej godzina / status sesji
	HeaderRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UVerticalBoxSlot* HeaderSlot = PanelBox->AddChildToVerticalBox(HeaderRow))
	{
		HeaderSlot->SetPadding(FMargin(6.f, 0.f, 6.f, 20.f));
	}
	HeaderLeftText = MakeText(FText::GetEmpty(), 34, true, MCStyle::Text(), false, false);
	if (UHorizontalBoxSlot* S = HeaderRow->AddChildToHorizontalBox(HeaderLeftText))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetVerticalAlignment(VAlign_Center);
	}
	HeaderRightText = MakeText(FText::GetEmpty(), 28, true, MCStyle::Yellow(), false, false);
	if (UHorizontalBoxSlot* S = HeaderRow->AddChildToHorizontalBox(HeaderRightText))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	}

	// Treść ekranu (podmieniana w ShowScreen)
	ContentHost = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("ContentHost"));
	ContentHost->SetBrushColor(FLinearColor::Transparent);
	ContentHost->SetPadding(FMargin(0.f));
	ContentHost->SetHorizontalAlignment(HAlign_Fill);
	ContentHost->SetVerticalAlignment(VAlign_Fill);
	if (UVerticalBoxSlot* S = PanelBox->AddChildToVerticalBox(ContentHost))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	// Pasek podpowiedzi: stan rozpoznawania mowy | podpowiedź | dodatkowa informacja
	HintBorder = MakeBorder(MCStyle::Tile(), MCStyle::Tile(), 0.f, 20.f, FMargin(26.f, 14.f));
	if (UVerticalBoxSlot* S = PanelBox->AddChildToVerticalBox(HintBorder))
	{
		S->SetPadding(FMargin(0.f, 20.f, 0.f, 0.f));
	}
	UHorizontalBox* HintRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	HintBorder->SetContent(HintRow);

	VoiceText = MakeText(FText::GetEmpty(), 20, true, MCStyle::Muted(), false, false);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(VoiceText))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
	}
	HintText = MakeText(FText::GetEmpty(), 30, true, MCStyle::Text(), true, true);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintText))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetVerticalAlignment(VAlign_Center);
	}
	HintRightText = MakeText(FText::GetEmpty(), 22, true, MCStyle::Green(), false, false);
	if (UHorizontalBoxSlot* S = HintRow->AddChildToHorizontalBox(HintRightText))
	{
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(24.f, 0.f, 0.f, 0.f));
	}

	// Komunikat potwierdzenia (u góry)
	ToastBorder = MakeBorder(MCStyle::Navy(), MCStyle::Gold(), 4.f, 24.f, FMargin(34.f, 16.f));
	if (UOverlaySlot* S = RootOverlay->AddChildToOverlay(ToastBorder))
	{
		S->SetHorizontalAlignment(HAlign_Center);
		S->SetVerticalAlignment(VAlign_Top);
		S->SetPadding(FMargin(80.f, 6.f, 80.f, 0.f));
	}
	ToastText = MakeText(FText::GetEmpty(), 30, true, MCStyle::Text(), true, true);
	ToastBorder->SetContent(ToastText);
	ToastBorder->SetVisibility(ESlateVisibility::Collapsed);

	// Napisy lektora (na dole)
	SubtitleBorder = MakeBorder(FLinearColor(0.f, 0.f, 0.f, 0.88f), MCStyle::Yellow(), 3.f, 22.f, FMargin(36.f, 22.f));
	if (UOverlaySlot* S = RootOverlay->AddChildToOverlay(SubtitleBorder))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
		S->SetVerticalAlignment(VAlign_Bottom);
		S->SetPadding(FMargin(70.f, 0.f, 70.f, 150.f));
	}
	SubtitleText = MakeText(FText::GetEmpty(), 32, false, MCStyle::Text(), true, true);
	SubtitleBorder->SetContent(SubtitleText);
	SubtitleBorder->SetVisibility(ESlateVisibility::Collapsed);

	SetVoiceState(EMCVoiceState::Off);
}

// ---------------------------------------------------------------------------
// Pomocnicze
// ---------------------------------------------------------------------------

FSlateBrush UMCPanelWidget::RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth, float Radius)
{
	return MCStyle::Rounded(Fill, Outline, OutlineWidth, Radius);
}

UBorder* UMCPanelWidget::MakeBorder(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth, float Radius, const FMargin& InPadding)
{
	UBorder* Border = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Border->SetBrush(RoundedBrush(Fill, Outline, OutlineWidth, Radius));
	Border->SetBrushColor(FLinearColor::White);
	Border->SetPadding(InPadding);
	return Border;
}

UTextBlock* UMCPanelWidget::MakeText(const FText& InText, int32 Size, bool bBold, const FLinearColor& Color, bool bCenter, bool bWrap)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetText(InText);
	// Wspólne powiększenie wszystkich napisów dla seniorów (ustawienia.skala_tekstu).
	const float TextScale = FMath::Clamp(static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.skala_tekstu"), 1.0)), 0.8f, 1.6f);
	Text->SetFont(MCStyle::Font(FMath::RoundToInt(Size * TextScale), bBold));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetJustification(bCenter ? ETextJustify::Center : ETextJustify::Left);
	Text->SetAutoWrapText(bWrap);
	return Text;
}

UWidget* UMCPanelWidget::MakeTile(const FMCTileDef& Tile, int32 TitleSize, bool bCompact)
{
	const bool bHelp = Tile.Style == EMCTileStyle::Help;
	const bool bPrimary = Tile.Style == EMCTileStyle::Primary;

	const FLinearColor Fill = bHelp ? MCStyle::HelpFill() : (bPrimary ? MCStyle::Teal() : MCStyle::Tile());
	const FLinearColor Outline = bHelp ? MCStyle::HelpOutline() : (bPrimary ? MCStyle::Green() : MCStyle::TileOutline());

	UBorder* Border = MakeBorder(Fill, Outline, NormalOutline, TileRadius, FMargin(18.f, 14.f));
	Border->SetHorizontalAlignment(HAlign_Fill);
	Border->SetVerticalAlignment(VAlign_Center);

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Border->SetContent(Box);

	if (!Tile.Icon.IsNone())
	{
		// Kafle w rzędzie (niższe) mają mniejszą ikonę, w siatce menu - dużą.
		const float IconSize = FMath::RoundToFloat(TitleSize * (bCompact ? 1.35f : 1.8f));
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(MakeIcon(Tile.Icon, IconSize, bHelp ? MCStyle::HelpText() : MCStyle::Text())))
		{
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));
		}
	}

	UTextBlock* Title = MakeText(Tile.Title, TitleSize, true, MCStyle::Text(), true, true);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Title))
	{
		S->SetHorizontalAlignment(HAlign_Fill);
	}

	if (!Tile.Subtitle.IsEmpty())
	{
		UTextBlock* Sub = MakeText(Tile.Subtitle, FMath::Max(20, TitleSize - 14), false, bHelp ? MCStyle::HelpText() : MCStyle::SubText(), true, true);
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Sub))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 8.f, 0.f, 0.f));
		}
	}

	// Napis "ZAZNACZONE" tylko w dużych kaflach; w niskim rzędzie wystarcza złota ramka.
	UTextBlock* FocusLabel = nullptr;
	if (!bCompact)
	{
		FocusLabel = MakeText(PanelText(TEXT("ui.zaznaczone")), 20, true, MCStyle::Yellow(), true, true);
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(FocusLabel))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));
		}
		FocusLabel->SetVisibility(ESlateVisibility::Collapsed);
	}

	FMCTileRefs Refs;
	Refs.Border = Border;
	Refs.FocusLabel = FocusLabel;
	Refs.Style = Tile.Style;
	Tiles.Add(Refs);

	return Border;
}

UWidget* UMCPanelWidget::BuildTileRow(const TArray<FMCTileDef>& InTiles, int32 TitleSize)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 Index = 0; Index < InTiles.Num(); ++Index)
	{
		UWidget* TileWidget = MakeTile(InTiles[Index], TitleSize, true);
		if (UHorizontalBoxSlot* S = Row->AddChildToHorizontalBox(TileWidget))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetVerticalAlignment(VAlign_Fill);
			S->SetPadding(FMargin(Index == 0 ? 0.f : 10.f, 0.f, Index == InTiles.Num() - 1 ? 0.f : 10.f, 0.f));
		}
	}
	return Row;
}

UWidget* UMCPanelWidget::BuildMedia(const FMCScreenDef& Def)
{
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());

	UBorder* Frame = MakeBorder(MCStyle::Navy(), MCStyle::PanelOutline(), 3.f, 24.f, FMargin(10.f));
	Frame->SetHorizontalAlignment(HAlign_Fill);
	Frame->SetVerticalAlignment(VAlign_Fill);
	if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Frame))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	if (Def.MediaTexture)
	{
		UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
		Scale->SetStretch(EStretch::ScaleToFit);
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromTexture(Def.MediaTexture, true);
		Scale->SetContent(Image);
		Frame->SetContent(Scale);
	}
	else
	{
		Frame->SetHorizontalAlignment(HAlign_Center);
		Frame->SetVerticalAlignment(VAlign_Center);
		Frame->SetContent(MakeText(Def.MediaPlaceholder, 30, false, MCStyle::SubText(), true, true));
	}

	if (!Def.MediaCaption.IsEmpty() || !Def.MediaTag.IsEmpty())
	{
		UHorizontalBox* CaptionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(CaptionRow))
		{
			S->SetPadding(FMargin(4.f, 12.f, 4.f, 0.f));
		}
		if (UHorizontalBoxSlot* S = CaptionRow->AddChildToHorizontalBox(MakeText(Def.MediaCaption, 24, true, MCStyle::Text(), false, true)))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetVerticalAlignment(VAlign_Center);
		}
		if (UHorizontalBoxSlot* S = CaptionRow->AddChildToHorizontalBox(MakeText(Def.MediaTag, 20, true, MCStyle::Green(), false, false)))
		{
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
		}
	}
	return Box;
}

// ---------------------------------------------------------------------------
// Ikony rysowane z zaokrąglonych prostokątów (współrzędne 0..100)
// ---------------------------------------------------------------------------

void UMCPanelWidget::IconShape(UCanvasPanel* Canvas, float X, float Y, float W, float H, float Radius, const FLinearColor& Fill, float Angle, const FLinearColor& Outline, float OutlineWidth)
{
	UBorder* Shape = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Shape->SetBrush(RoundedBrush(Fill, Outline, OutlineWidth, Radius));
	Shape->SetBrushColor(FLinearColor::White);
	Shape->SetPadding(FMargin(0.f));
	if (!FMath::IsNearlyZero(Angle))
	{
		Shape->SetRenderTransformAngle(Angle);
	}
	if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Shape))
	{
		S->SetPosition(FVector2D(X, Y));
		S->SetSize(FVector2D(W, H));
	}
}

UWidget* UMCPanelWidget::MakeIcon(FName IconId, float Size, const FLinearColor& Ink)
{
	USizeBox* Holder = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Holder->SetWidthOverride(Size);
	Holder->SetHeightOverride(Size);
	UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Holder->SetContent(Canvas);

	const float K = Size / 100.f;
	const FLinearColor None = FLinearColor::Transparent;
	auto Q = [&](float X, float Y, float W, float H, float R, const FLinearColor& C, float Angle = 0.f)
	{
		IconShape(Canvas, X * K, Y * K, W * K, H * K, R * K, C, Angle);
	};
	auto Ring = [&](float X, float Y, float D, float Thick, const FLinearColor& C)
	{
		IconShape(Canvas, X * K, Y * K, D * K, D * K, D * 0.5f * K, None, 0.f, C, Thick * K);
	};

	const FLinearColor Green = MCStyle::Hex(TEXT("6BBF59"));
	const FLinearColor DarkGreen = MCStyle::Hex(TEXT("3F8F3A"));
	const FLinearColor Wood = MCStyle::Hex(TEXT("B07A45"));
	const FLinearColor Blue = MCStyle::Hex(TEXT("5AA9E6"));
	const FLinearColor LightBlue = MCStyle::Hex(TEXT("A8D8F5"));
	const FLinearColor Sun = MCStyle::Hex(TEXT("FCD34D"));
	const FLinearColor Gold = MCStyle::Gold();
	const FLinearColor Rust = MCStyle::HelpFill();
	const FLinearColor Soft = MCStyle::Hex(TEXT("5EEAD4"));
	const FString Id = IconId.ToString();

	if (Id == TEXT("drzewo") || Id == TEXT("las") || Id == TEXT("wycieczka"))
	{
		Q(44.f, 58.f, 12.f, 34.f, 3.f, Wood);
		Q(18.f, 6.f, 64.f, 62.f, 31.f, Green);
		Q(30.f, 16.f, 22.f, 20.f, 10.f, MCStyle::Hex(TEXT("8FD47C")));
	}
	else if (Id == TEXT("sosna"))
	{
		Q(45.f, 70.f, 10.f, 24.f, 2.f, Wood);
		Q(16.f, 50.f, 68.f, 22.f, 10.f, DarkGreen);
		Q(24.f, 30.f, 52.f, 22.f, 10.f, DarkGreen);
		Q(33.f, 10.f, 34.f, 22.f, 10.f, DarkGreen);
	}
	else if (Id == TEXT("park"))
	{
		Q(12.f, 34.f, 76.f, 10.f, 4.f, Wood);
		Q(12.f, 52.f, 76.f, 10.f, 4.f, Wood);
		Q(20.f, 62.f, 7.f, 26.f, 2.f, Ink);
		Q(73.f, 62.f, 7.f, 26.f, 2.f, Ink);
		Q(20.f, 22.f, 7.f, 30.f, 2.f, Ink);
		Q(73.f, 22.f, 7.f, 30.f, 2.f, Ink);
	}
	else if (Id == TEXT("jezioro"))
	{
		Q(60.f, 8.f, 26.f, 26.f, 13.f, Sun);
		Q(10.f, 44.f, 80.f, 11.f, 5.f, Blue);
		Q(20.f, 62.f, 62.f, 11.f, 5.f, LightBlue);
		Q(32.f, 80.f, 38.f, 9.f, 4.f, Blue);
	}
	else if (Id == TEXT("rozmowa"))
	{
		Q(6.f, 12.f, 60.f, 42.f, 18.f, Ink);
		Q(14.f, 46.f, 16.f, 16.f, 3.f, Ink, 45.f);
		Q(36.f, 44.f, 58.f, 40.f, 18.f, Soft);
		Q(70.f, 76.f, 14.f, 14.f, 3.f, Soft, 45.f);
	}
	else if (Id == TEXT("obraz") || Id == TEXT("muzeum"))
	{
		Q(10.f, 16.f, 80.f, 68.f, 4.f, Gold);
		Q(17.f, 23.f, 66.f, 30.f, 2.f, LightBlue);
		Q(17.f, 53.f, 66.f, 24.f, 2.f, Green);
		Q(58.f, 27.f, 14.f, 14.f, 7.f, Sun);
	}
	else if (Id == TEXT("pomoc"))
	{
		Q(10.f, 10.f, 80.f, 80.f, 40.f, Ink);
		Q(43.f, 24.f, 14.f, 52.f, 3.f, Rust);
		Q(24.f, 43.f, 52.f, 14.f, 3.f, Rust);
	}
	else if (Id == TEXT("oddech"))
	{
		Ring(6.f, 6.f, 88.f, 5.f, Ink);
		Ring(20.f, 20.f, 60.f, 4.f, Soft);
		Q(34.f, 34.f, 32.f, 32.f, 16.f, Soft);
	}
	else if (Id == TEXT("dzwiek") || Id == TEXT("glosniej"))
	{
		Q(10.f, 38.f, 18.f, 26.f, 3.f, Ink);
		Q(22.f, 28.f, 18.f, 46.f, 6.f, Ink);
		Q(52.f, 40.f, 8.f, 22.f, 4.f, Soft);
		Q(66.f, 30.f, 8.f, 42.f, 4.f, Soft);
		Q(80.f, 20.f, 8.f, 62.f, 4.f, Soft);
	}
	else if (Id == TEXT("ciszej"))
	{
		Q(10.f, 38.f, 18.f, 26.f, 3.f, Ink);
		Q(22.f, 28.f, 18.f, 46.f, 6.f, Ink);
		Q(52.f, 44.f, 8.f, 14.f, 4.f, Soft);
	}
	else if (Id == TEXT("menu"))
	{
		Q(27.f, 14.f, 46.f, 46.f, 4.f, Ink, 45.f);
		Q(22.f, 40.f, 56.f, 48.f, 4.f, Ink);
		Q(43.f, 62.f, 14.f, 26.f, 3.f, MCStyle::Tile());
	}
	else if (Id == TEXT("spacer"))
	{
		Q(22.f, 18.f, 20.f, 34.f, 10.f, Ink, -12.f);
		Q(24.f, 56.f, 14.f, 12.f, 6.f, Ink);
		Q(56.f, 38.f, 20.f, 34.f, 10.f, Ink, 12.f);
		Q(60.f, 76.f, 14.f, 12.f, 6.f, Ink);
	}
	else if (Id == TEXT("lektor"))
	{
		Q(12.f, 22.f, 76.f, 9.f, 4.f, Ink);
		Q(12.f, 42.f, 76.f, 9.f, 4.f, Ink);
		Q(12.f, 62.f, 50.f, 9.f, 4.f, Ink);
		Q(68.f, 58.f, 20.f, 20.f, 10.f, Soft);
	}
	else if (Id == TEXT("przybliz") || Id == TEXT("oddal"))
	{
		Ring(10.f, 10.f, 56.f, 8.f, Ink);
		Q(58.f, 52.f, 12.f, 40.f, 5.f, Ink, -45.f);
		Q(26.f, 34.f, 24.f, 8.f, 3.f, Soft);
		if (Id == TEXT("przybliz"))
		{
			Q(34.f, 26.f, 8.f, 24.f, 3.f, Soft);
		}
	}
	else if (Id == TEXT("nastepny"))
	{
		Q(26.f, 30.f, 50.f, 13.f, 6.f, Ink, 40.f);
		Q(26.f, 57.f, 50.f, 13.f, 6.f, Ink, -40.f);
	}
	else if (Id == TEXT("wroc"))
	{
		Q(24.f, 30.f, 50.f, 13.f, 6.f, Ink, -40.f);
		Q(24.f, 57.f, 50.f, 13.f, 6.f, Ink, 40.f);
	}
	else if (Id == TEXT("mikrofon") || Id == TEXT("mikrofon_wyl"))
	{
		Q(36.f, 8.f, 28.f, 50.f, 14.f, Ink);
		Ring(24.f, 26.f, 52.f, 6.f, Ink);
		Q(26.f, 26.f, 48.f, 28.f, 0.f, MCStyle::Tile());
		Q(46.f, 70.f, 8.f, 16.f, 2.f, Ink);
		Q(32.f, 84.f, 36.f, 7.f, 3.f, Ink);
		if (Id == TEXT("mikrofon_wyl"))
		{
			Q(6.f, 44.f, 88.f, 9.f, 4.f, MCStyle::Hex(TEXT("F87171")), -45.f);
		}
	}
	else if (Id == TEXT("zakoncz") || Id == TEXT("nie"))
	{
		Q(14.f, 44.f, 72.f, 13.f, 6.f, Ink, 45.f);
		Q(14.f, 44.f, 72.f, 13.f, 6.f, Ink, -45.f);
	}
	else if (Id == TEXT("tak"))
	{
		Q(14.f, 54.f, 34.f, 13.f, 6.f, Soft, 45.f);
		Q(32.f, 40.f, 58.f, 13.f, 6.f, Soft, -50.f);
	}
	else if (Id == TEXT("slonce") || Id == TEXT("start"))
	{
		for (int32 Ray = 0; Ray < 8; ++Ray)
		{
			const float A = Ray * 45.f;
			const float Rad = FMath::DegreesToRadians(A);
			Q(46.f + 38.f * FMath::Sin(Rad), 41.f - 38.f * FMath::Cos(Rad), 8.f, 18.f, 4.f, Sun, A);
		}
		Q(26.f, 26.f, 48.f, 48.f, 24.f, Sun);
	}
	else if (Id == TEXT("cwiczenie"))
	{
		UTextBlock* Mark = MakeText(FText::FromString(TEXT("?")), FMath::RoundToInt(Size * 0.55f), true, Ink, true, false);
		Q(8.f, 8.f, 84.f, 84.f, 42.f, MCStyle::Teal());
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Mark))
		{
			S->SetPosition(FVector2D(0.f, 0.f));
			S->SetSize(FVector2D(Size, Size));
		}
		Mark->SetJustification(ETextJustify::Center);
	}
	else if (Id == TEXT("joystick"))
	{
		// Podstawa, drążek i gałka.
		Q(14.f, 70.f, 72.f, 20.f, 10.f, Ink);
		Q(45.f, 34.f, 10.f, 40.f, 4.f, Ink);
		Q(32.f, 10.f, 36.f, 36.f, 18.f, Soft);
		Q(18.f, 52.f, 12.f, 6.f, 3.f, Gold, -30.f);
		Q(70.f, 52.f, 12.f, 6.f, 3.f, Gold, 30.f);
	}
	else if (Id == TEXT("przycisk"))
	{
		// Duży okrągły przycisk z dłonią (palec wskazujący).
		Q(10.f, 50.f, 80.f, 34.f, 17.f, Ink);
		Q(18.f, 38.f, 64.f, 30.f, 15.f, Rust);
		Q(44.f, 6.f, 13.f, 36.f, 6.f, MCStyle::Hex(TEXT("F2C9A0")));
	}
	else if (Id == TEXT("instrukcja"))
	{
		Q(14.f, 12.f, 72.f, 78.f, 8.f, Ink);
		Q(22.f, 22.f, 56.f, 60.f, 4.f, MCStyle::Tile());
		Q(30.f, 32.f, 40.f, 7.f, 3.f, Soft);
		Q(30.f, 48.f, 40.f, 7.f, 3.f, Soft);
		Q(30.f, 64.f, 26.f, 7.f, 3.f, Soft);
	}
	else if (Id == TEXT("lawka"))
	{
		Q(12.f, 30.f, 76.f, 10.f, 3.f, Wood);
		Q(12.f, 44.f, 76.f, 10.f, 3.f, Wood);
		Q(8.f, 58.f, 84.f, 12.f, 3.f, Wood);
		Q(16.f, 70.f, 8.f, 20.f, 2.f, Ink);
		Q(76.f, 70.f, 8.f, 20.f, 2.f, Ink);
	}
	else if (Id == TEXT("sciezka"))
	{
		// Ścieżka zwężająca się ku horyzontowi, z trawą po bokach.
		Q(8.f, 56.f, 84.f, 36.f, 6.f, Green);
		Q(40.f, 20.f, 20.f, 14.f, 3.f, Wood);
		Q(34.f, 34.f, 32.f, 20.f, 3.f, Wood);
		Q(26.f, 54.f, 48.f, 36.f, 3.f, Wood);
		Q(46.f, 8.f, 8.f, 8.f, 4.f, Gold);
	}
	else if (Id == TEXT("oko"))
	{
		Q(8.f, 30.f, 84.f, 40.f, 20.f, Ink);
		Q(34.f, 34.f, 32.f, 32.f, 16.f, Blue);
		Q(43.f, 43.f, 14.f, 14.f, 7.f, MCStyle::Tile());
	}
	else if (Id == TEXT("czas"))
	{
		Ring(10.f, 10.f, 80.f, 7.f, Ink);
		Q(46.f, 24.f, 8.f, 30.f, 4.f, Ink);
		Q(48.f, 46.f, 26.f, 8.f, 4.f, Soft);
	}
	return Holder;
}

// ---------------------------------------------------------------------------
// Treść zależna od układu
// ---------------------------------------------------------------------------

UWidget* UMCPanelWidget::BuildContent(const FMCScreenDef& Def)
{
	switch (Def.Layout)
	{
	case EMCLayout::Grid:
	{
		UUniformGridPanel* Grid = WidgetTree->ConstructWidget<UUniformGridPanel>(UUniformGridPanel::StaticClass());
		Grid->SetSlotPadding(FMargin(10.f));
		const int32 Columns = FMath::Max(1, Def.Columns);
		for (int32 Index = 0; Index < Def.Tiles.Num(); ++Index)
		{
			UWidget* TileWidget = MakeTile(Def.Tiles[Index], 40);
			if (UUniformGridSlot* S = Grid->AddChildToUniformGrid(TileWidget, Index / Columns, Index % Columns))
			{
				S->SetHorizontalAlignment(HAlign_Fill);
				S->SetVerticalAlignment(VAlign_Fill);
			}
		}
		return Grid;
	}

	case EMCLayout::Row:
		return BuildTileRow(Def.Tiles, 30);

	case EMCLayout::MediaSide:
	{
		UHorizontalBox* Split = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		if (UHorizontalBoxSlot* S = Split->AddChildToHorizontalBox(BuildMedia(Def)))
		{
			FSlateChildSize Size(ESlateSizeRule::Fill);
			Size.Value = 1.15f;
			S->SetSize(Size);
			S->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
		}

		UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UHorizontalBoxSlot* S = Split->AddChildToHorizontalBox(Right))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		// Kafle z bFullRow zajmują cały rząd, pozostałe układane parami.
		int32 Index = 0;
		bool bFirstRow = true;
		while (Index < Def.Tiles.Num())
		{
			TArray<FMCTileDef> RowTiles;
			RowTiles.Add(Def.Tiles[Index]);
			if (!Def.Tiles[Index].bFullRow && Def.Tiles.IsValidIndex(Index + 1) && !Def.Tiles[Index + 1].bFullRow)
			{
				RowTiles.Add(Def.Tiles[Index + 1]);
			}
			Index += RowTiles.Num();

			if (UVerticalBoxSlot* S = Right->AddChildToVerticalBox(BuildTileRow(RowTiles, 28)))
			{
				S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				S->SetPadding(FMargin(0.f, bFirstRow ? 0.f : 16.f, 0.f, 0.f));
			}
			bFirstRow = false;
		}
		return Split;
	}

	case EMCLayout::MediaFull:
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(BuildMedia(Def)))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		USizeBox* RowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		RowSize->SetHeightOverride(150.f);
		RowSize->SetContent(BuildTileRow(Def.Tiles, 28));
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(RowSize))
		{
			S->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
		}
		return Box;
	}

	case EMCLayout::Message:
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(MakeText(Def.Title, 52, true, MCStyle::Yellow(), true, true)))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(40.f, 30.f, 40.f, 0.f));
		}
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(MakeText(Def.Body, 34, false, MCStyle::Text(), true, true)))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetVerticalAlignment(VAlign_Center);
			S->SetPadding(FMargin(60.f, 20.f, 60.f, 20.f));
		}
		if (Def.Tiles.Num() > 0)
		{
			USizeBox* RowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			RowSize->SetHeightOverride(200.f);
			RowSize->SetContent(BuildTileRow(Def.Tiles, 34));
			Box->AddChildToVerticalBox(RowSize);
		}
		return Box;
	}

	case EMCLayout::Guide:
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(MakeText(Def.Title, 50, true, MCStyle::Yellow(), true, true)))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(20.f, 6.f, 20.f, 16.f));
		}
		UHorizontalBox* Cards = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 Index = 0; Index < Def.GuideCards.Num(); ++Index)
		{
			const FMCGuideCard& Card = Def.GuideCards[Index];
			UBorder* CardBorder = MakeBorder(MCStyle::Tile(), MCStyle::TileOutline(), NormalOutline, TileRadius, FMargin(16.f, 14.f));
			// Treść karty ma stałą szerokość (zawijanie tekstu), a ScaleBox zmniejsza ją,
			// gdy się nie mieści - tekst nigdy nie wychodzi poza kartę.
			UScaleBox* CardScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass());
			CardScale->SetStretch(EStretch::ScaleToFit);
			CardScale->SetStretchDirection(EStretchDirection::DownOnly);
			USizeBox* CardWidth = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			CardWidth->SetWidthOverride(500.f);
			CardScale->SetContent(CardWidth);
			CardBorder->SetContent(CardScale);
			UVerticalBox* CardBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			CardWidth->SetContent(CardBox);
			if (UVerticalBoxSlot* S = CardBox->AddChildToVerticalBox(MakeIcon(Card.Icon, 100.f, MCStyle::Text())))
			{
				S->SetHorizontalAlignment(HAlign_Center);
				S->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
			}
			if (UVerticalBoxSlot* S = CardBox->AddChildToVerticalBox(MakeText(Card.Title, 34, true, MCStyle::Yellow(), true, true)))
			{
				S->SetHorizontalAlignment(HAlign_Fill);
				S->SetPadding(FMargin(0.f, 0.f, 0.f, 10.f));
			}
			if (UVerticalBoxSlot* S = CardBox->AddChildToVerticalBox(MakeText(Card.Body, 28, false, MCStyle::Text(), true, true)))
			{
				S->SetHorizontalAlignment(HAlign_Fill);
			}
			if (UHorizontalBoxSlot* S = Cards->AddChildToHorizontalBox(CardBorder))
			{
				S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				S->SetVerticalAlignment(VAlign_Fill);
				S->SetPadding(FMargin(Index == 0 ? 0.f : 10.f, 0.f, Index == Def.GuideCards.Num() - 1 ? 0.f : 10.f, 0.f));
			}
		}
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(Cards))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}
		if (Def.Tiles.Num() > 0)
		{
			USizeBox* RowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			RowSize->SetHeightOverride(160.f);
			RowSize->SetContent(BuildTileRow(Def.Tiles, 34));
			if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(RowSize))
			{
				S->SetPadding(FMargin(0.f, 18.f, 0.f, 0.f));
			}
		}
		return Box;
	}

	case EMCLayout::Breath:
	{
		UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(MakeText(Def.Title, 40, true, MCStyle::Yellow(), true, true)))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
		}

		BreathSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		BreathSize->SetWidthOverride(230.f);
		BreathSize->SetHeightOverride(230.f);
		BreathCircle = MakeBorder(MCStyle::Navy(), MCStyle::Green(), 6.f, 100.f, FMargin(0.f));
		BreathCircle->SetHorizontalAlignment(HAlign_Center);
		BreathCircle->SetVerticalAlignment(VAlign_Center);
		BreathPhase = MakeText(FText::GetEmpty(), 34, true, MCStyle::Text(), true, false);
		BreathCircle->SetContent(BreathPhase);
		BreathSize->SetContent(BreathCircle);
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(BreathSize))
		{
			S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			S->SetHorizontalAlignment(HAlign_Center);
			S->SetVerticalAlignment(VAlign_Center);
		}

		BreathCounter = MakeText(Def.Body, 28, false, MCStyle::SubText(), true, true);
		if (UVerticalBoxSlot* S = Box->AddChildToVerticalBox(BreathCounter))
		{
			S->SetHorizontalAlignment(HAlign_Fill);
			S->SetPadding(FMargin(0.f, 6.f, 0.f, 12.f));
		}
		if (Def.Tiles.Num() > 0)
		{
			USizeBox* RowSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			RowSize->SetHeightOverride(150.f);
			RowSize->SetContent(BuildTileRow(Def.Tiles, 30));
			Box->AddChildToVerticalBox(RowSize);
		}
		return Box;
	}

	case EMCLayout::Strip:
	default:
		return nullptr;
	}
}

// ---------------------------------------------------------------------------
// API
// ---------------------------------------------------------------------------

void UMCPanelWidget::ShowScreen(const FMCScreenDef& Def, int32 FocusIndex)
{
	if (!WidgetTree || !WidgetTree->RootWidget)
	{
		BuildStaticTree();
	}

	Tiles.Reset();
	FocusedIndex = INDEX_NONE;
	BreathSize = nullptr;
	BreathCircle = nullptr;
	BreathPhase = nullptr;
	BreathCounter = nullptr;

	// Nowy ekran łagodnie się pojawia (bez gwałtownych zmian obrazu w goglach).
	if (Def.Id != LastScreenId)
	{
		LastScreenId = Def.Id;
		FadeIn = 0.f;
		PanelBorder->SetRenderOpacity(0.f);
	}

	HeaderLeftText->SetText(Def.HeaderLeft);
	HeaderRightText->SetText(Def.HeaderRight);
	HeaderRow->SetVisibility(Def.HeaderLeft.IsEmpty() && Def.HeaderRight.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	// Wysokość i położenie panelu: menu na środku, pasek i rząd przycisków nisko w polu widzenia.
	switch (Def.Layout)
	{
	case EMCLayout::Strip:
		PanelSize->ClearHeightOverride();
		PanelOverlaySlot->SetVerticalAlignment(VAlign_Bottom);
		break;
	case EMCLayout::Row:
		PanelSize->SetHeightOverride(490.f);
		PanelOverlaySlot->SetVerticalAlignment(VAlign_Bottom);
		break;
	default:
		PanelSize->ClearHeightOverride();
		PanelOverlaySlot->SetVerticalAlignment(VAlign_Fill);
		break;
	}

	ContentHost->ClearChildren();
	if (UWidget* Content = BuildContent(Def))
	{
		ContentHost->SetContent(Content);
		ContentHost->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	else
	{
		ContentHost->SetVisibility(ESlateVisibility::Collapsed);
	}

	HintText->SetText(Def.Hint);
	HintRightText->SetText(Def.HintRight);
	HintBorder->SetVisibility(Def.Hint.IsEmpty() && Def.HintRight.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);

	HideSubtitle();
	SetFocusIndex(FocusIndex);
}

void UMCPanelWidget::ApplyTileVisual(int32 Index, bool bFocused)
{
	if (!Tiles.IsValidIndex(Index))
	{
		return;
	}
	FMCTileRefs& Refs = Tiles[Index];
	UBorder* Border = Refs.Border.Get();
	if (!Border)
	{
		return;
	}

	const bool bHelp = Refs.Style == EMCTileStyle::Help;
	const bool bPrimary = Refs.Style == EMCTileStyle::Primary;

	FLinearColor Fill = bHelp ? MCStyle::HelpFill() : (bPrimary ? MCStyle::Teal() : MCStyle::Tile());
	FLinearColor Outline = bHelp ? MCStyle::HelpOutline() : (bPrimary ? MCStyle::Green() : MCStyle::TileOutline());
	float Width = NormalOutline;

	if (bFocused)
	{
		// Złota ramka fokusu; zwykły kafel dodatkowo podświetlony na turkusowo (jak na makiecie).
		Outline = MCStyle::Gold();
		Width = FocusOutline;
		if (!bHelp && !bPrimary)
		{
			Fill = MCStyle::Teal();
		}
	}

	Border->SetBrush(RoundedBrush(Fill, Outline, Width, TileRadius));
	Refs.TargetScale = bFocused ? 1.045f : 1.f;
	if (UTextBlock* Label = Refs.FocusLabel.Get())
	{
		Label->SetVisibility(bFocused ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UMCPanelWidget::SetFocusIndex(int32 Index)
{
	if (Tiles.Num() == 0)
	{
		FocusedIndex = INDEX_NONE;
		return;
	}
	Index = FMath::Clamp(Index, 0, Tiles.Num() - 1);
	if (FocusedIndex != INDEX_NONE)
	{
		ApplyTileVisual(FocusedIndex, false);
	}
	FocusedIndex = Index;
	ApplyTileVisual(FocusedIndex, true);
}

int32 UMCPanelWidget::HitTestTile(const FVector2D& LocalPixel) const
{
	if (!RootOverlay)
	{
		return INDEX_NONE;
	}
	const FGeometry RootGeometry = RootOverlay->GetCachedGeometry();
	for (int32 Index = 0; Index < Tiles.Num(); ++Index)
	{
		const UBorder* Border = Tiles[Index].Border.Get();
		if (!Border || !Border->IsVisible())
		{
			continue;
		}
		const FGeometry TileGeometry = Border->GetCachedGeometry();
		const FVector2D AbsTopLeft(TileGeometry.GetAbsolutePosition());
		const FVector2D AbsSize(TileGeometry.GetAbsoluteSize());
		const FVector2D TopLeft(RootGeometry.AbsoluteToLocal(AbsTopLeft));
		const FVector2D BottomRight(RootGeometry.AbsoluteToLocal(AbsTopLeft + AbsSize));
		if (LocalPixel.X >= TopLeft.X && LocalPixel.X <= BottomRight.X && LocalPixel.Y >= TopLeft.Y && LocalPixel.Y <= BottomRight.Y)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool UMCPanelWidget::IsPanelPixel(const FVector2D& LocalPixel) const
{
	if (!RootOverlay || !PanelBorder)
	{
		return false;
	}
	const FGeometry RootGeometry = RootOverlay->GetCachedGeometry();
	const FGeometry PanelGeometry = PanelBorder->GetCachedGeometry();
	const FVector2D AbsTopLeft(PanelGeometry.GetAbsolutePosition());
	const FVector2D AbsSize(PanelGeometry.GetAbsoluteSize());
	const FVector2D TopLeft(RootGeometry.AbsoluteToLocal(AbsTopLeft));
	const FVector2D BottomRight(RootGeometry.AbsoluteToLocal(AbsTopLeft + AbsSize));
	return LocalPixel.X >= TopLeft.X && LocalPixel.X <= BottomRight.X && LocalPixel.Y >= TopLeft.Y && LocalPixel.Y <= BottomRight.Y;
}

void UMCPanelWidget::SetHeaderRight(const FText& InText)
{
	if (HeaderRightText)
	{
		HeaderRightText->SetText(InText);
	}
}

void UMCPanelWidget::SetVoiceState(EMCVoiceState State)
{
	VoiceState = State;
	if (!VoiceText)
	{
		return;
	}
	const TCHAR* Key = TEXT("ui.glos_wylaczony");
	FLinearColor Color = MCStyle::Muted();
	switch (State)
	{
	case EMCVoiceState::Listening: Key = TEXT("ui.glos_aktywny");    Color = MCStyle::Green();  break;
	case EMCVoiceState::Paused:    Key = TEXT("ui.glos_wstrzymany"); Color = MCStyle::Yellow(); break;
	case EMCVoiceState::Starting:  Key = TEXT("ui.glos_start");      Color = MCStyle::Yellow(); break;
	default: break;
	}
	VoiceText->SetText(PanelText(Key));
	VoiceText->SetColorAndOpacity(FSlateColor(Color));
}

void UMCPanelWidget::ShowToast(const FText& InText, bool bWarning, float Seconds)
{
	if (!ToastBorder)
	{
		return;
	}
	ToastText->SetText(InText);
	ToastBorder->SetBrush(RoundedBrush(bWarning ? MCStyle::HelpFill() : MCStyle::Navy(), bWarning ? MCStyle::HelpOutline() : MCStyle::Gold(), 4.f, 24.f));
	ToastBorder->SetRenderOpacity(1.f);
	ToastBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	ToastTimeLeft = Seconds;
}

void UMCPanelWidget::ShowSubtitle(const FText& InText, float Seconds)
{
	if (!SubtitleBorder)
	{
		return;
	}
	SubtitleText->SetText(InText);
	SubtitleBorder->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	SubtitleTimeLeft = Seconds;
}

void UMCPanelWidget::HideSubtitle()
{
	SubtitleTimeLeft = 0.f;
	if (SubtitleBorder)
	{
		SubtitleBorder->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UMCPanelWidget::SetBreath(float Size01, const FText& Phase, const FText& Counter)
{
	if (!BreathSize || !BreathCircle)
	{
		return;
	}
	const float Alpha = FMath::Clamp(Size01, 0.f, 1.f);
	const float Pixels = 230.f + 320.f * Alpha;
	BreathSize->SetWidthOverride(Pixels);
	BreathSize->SetHeightOverride(Pixels);
	const FLinearColor Fill = FMath::Lerp(MCStyle::Navy(), MCStyle::Teal(), Alpha);
	BreathCircle->SetBrush(RoundedBrush(Fill, MCStyle::Green(), 6.f, Pixels * 0.5f));
	if (BreathPhase)
	{
		BreathPhase->SetText(Phase);
	}
	if (BreathCounter)
	{
		BreathCounter->SetText(Counter);
	}
}

void UMCPanelWidget::TickPanel(float DeltaSeconds)
{
	if (FadeIn < 1.f && PanelBorder)
	{
		FadeIn = FMath::Min(1.f, FadeIn + DeltaSeconds / 0.3f);
		PanelBorder->SetRenderOpacity(FadeIn);
	}

	for (FMCTileRefs& Refs : Tiles)
	{
		if (!FMath::IsNearlyEqual(Refs.Scale, Refs.TargetScale, 0.001f))
		{
			Refs.Scale = FMath::FInterpTo(Refs.Scale, Refs.TargetScale, DeltaSeconds, 12.f);
			if (UBorder* Border = Refs.Border.Get())
			{
				Border->SetRenderScale(FVector2D(Refs.Scale, Refs.Scale));
			}
		}
	}

	if (ToastTimeLeft > 0.f && ToastBorder)
	{
		ToastTimeLeft -= DeltaSeconds;
		// Ostatnie pół sekundy: łagodne wygaszenie zamiast nagłego zniknięcia.
		ToastBorder->SetRenderOpacity(FMath::Clamp(ToastTimeLeft / 0.5f, 0.f, 1.f));
		if (ToastTimeLeft <= 0.f)
		{
			ToastBorder->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	if (SubtitleTimeLeft > 0.f)
	{
		SubtitleTimeLeft -= DeltaSeconds;
		if (SubtitleTimeLeft <= 0.f)
		{
			HideSubtitle();
		}
	}
}
