#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"

/**
 * Paleta z prezentacji "Projekt interfejsu VR" (granat, turkus, złota ramka fokusu,
 * ceglasty przycisk pomocy). Kontrast tekstu do tła > 7:1 (NFR-08).
 */
namespace MCStyle
{
	inline FLinearColor Hex(const TCHAR* InHex) { return FLinearColor(FColor::FromHex(InHex)); }

	inline FLinearColor PanelBg()      { return Hex(TEXT("0F172A")); }
	inline FLinearColor PanelOutline() { return Hex(TEXT("334155")); }
	inline FLinearColor Tile()         { return Hex(TEXT("1E293B")); }
	inline FLinearColor TileOutline()  { return Hex(TEXT("475569")); }
	inline FLinearColor Teal()         { return Hex(TEXT("0D7A72")); }
	inline FLinearColor Gold()         { return Hex(TEXT("F59E0B")); }
	inline FLinearColor HelpFill()     { return Hex(TEXT("9A3412")); }
	inline FLinearColor HelpOutline()  { return Hex(TEXT("FDBA74")); }
	inline FLinearColor HelpText()     { return Hex(TEXT("FFEDD5")); }
	inline FLinearColor Yellow()       { return Hex(TEXT("FDE68A")); }
	inline FLinearColor Text()         { return Hex(TEXT("F8FAFC")); }
	inline FLinearColor SubText()      { return Hex(TEXT("CBD5E1")); }
	inline FLinearColor Green()        { return Hex(TEXT("34D399")); }
	inline FLinearColor Navy()         { return Hex(TEXT("0B1F3A")); }
	inline FLinearColor Muted()        { return Hex(TEXT("94A3B8")); }

	/** Zaokrąglony prostokąt z obramowaniem (kafle, panel, przyciski). */
	inline FSlateBrush Rounded(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth, float Radius)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::RoundedBox;
		Brush.TintColor = FSlateColor(Fill);
		Brush.OutlineSettings.CornerRadii = FVector4(Radius, Radius, Radius, Radius);
		Brush.OutlineSettings.Color = FSlateColor(Outline);
		Brush.OutlineSettings.Width = OutlineWidth;
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		return Brush;
	}

	/** Domyślna czcionka silnika (Roboto) ma polskie znaki. */
	inline FSlateFontInfo Font(int32 Size, bool bBold)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), Size);
	}
}
