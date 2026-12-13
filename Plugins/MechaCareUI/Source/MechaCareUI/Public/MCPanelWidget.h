#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "MCTypes.h"
#include "MCPanelWidget.generated.h"

class UBorder;
class UHorizontalBox;
class UOverlay;
class UOverlaySlot;
class USizeBox;
class UTextBlock;
class UVerticalBox;

/** Referencje do elementów kafla potrzebne przy zmianie fokusu. */
struct FMCTileRefs
{
	TWeakObjectPtr<UBorder> Border;
	TWeakObjectPtr<UTextBlock> FocusLabel;
	EMCTileStyle Style = EMCTileStyle::Normal;
	float Scale = 1.f;
	float TargetScale = 1.f;
};

/**
 * Panel interfejsu wyświetlany w świecie VR (UWidgetComponent).
 * Całe drzewo widgetów jest budowane w C++ z opisu ekranu (FMCScreenDef),
 * więc nie potrzeba żadnych assetów .uasset.
 */
UCLASS()
class MECHACAREUI_API UMCPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowScreen(const FMCScreenDef& Def, int32 FocusIndex);
	void SetFocusIndex(int32 Index);
	int32 GetTileCount() const { return Tiles.Num(); }

	/** Indeks kafla pod punktem w pikselach panelu (z UWidgetComponent::GetLocalHitLocation) albo INDEX_NONE. */
	int32 HitTestTile(const FVector2D& LocalPixel) const;
	bool IsPanelPixel(const FVector2D& LocalPixel) const;

	void SetHeaderRight(const FText& InText);
	void SetVoiceState(EMCVoiceState State);

	/** Krótki komunikat u góry panelu (potwierdzenie komendy). */
	void ShowToast(const FText& InText, bool bWarning = false, float Seconds = 2.8f);

	/** Napisy na dole panelu (lektor, opis eksponatu). */
	void ShowSubtitle(const FText& InText, float Seconds);
	void HideSubtitle();

	/** Ćwiczenie oddechowe: rozmiar koła 0..1, napis fazy i licznik. */
	void SetBreath(float Size01, const FText& Phase, const FText& Counter);

	/** Wołane co klatkę przez komponent interfejsu (animacje i wygaszanie komunikatów). */
	void TickPanel(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildStaticTree();
	UWidget* BuildContent(const FMCScreenDef& Def);
	UWidget* BuildMedia(const FMCScreenDef& Def);
	UWidget* MakeTile(const FMCTileDef& Tile, int32 TitleSize, bool bCompact = false);
	UWidget* BuildTileRow(const TArray<FMCTileDef>& InTiles, int32 TitleSize);
	UWidget* MakeIcon(FName IconId, float Size, const FLinearColor& Ink);
	void IconShape(class UCanvasPanel* Canvas, float X, float Y, float W, float H, float Radius, const FLinearColor& Fill, float Angle = 0.f, const FLinearColor& Outline = FLinearColor::Transparent, float OutlineWidth = 0.f);

	UTextBlock* MakeText(const FText& InText, int32 Size, bool bBold, const FLinearColor& Color, bool bCenter, bool bWrap);
	UBorder* MakeBorder(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth, float Radius, const FMargin& InPadding);
	static FSlateBrush RoundedBrush(const FLinearColor& Fill, const FLinearColor& Outline, float OutlineWidth, float Radius);
	void ApplyTileVisual(int32 Index, bool bFocused);

	UPROPERTY(Transient) TObjectPtr<UOverlay> RootOverlay;
	UPROPERTY(Transient) TObjectPtr<USizeBox> PanelSize;
	UPROPERTY(Transient) TObjectPtr<UBorder> PanelBorder;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> HeaderRow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderLeftText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HeaderRightText;
	UPROPERTY(Transient) TObjectPtr<UBorder> ContentHost;
	UPROPERTY(Transient) TObjectPtr<UBorder> HintBorder;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VoiceText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HintText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HintRightText;
	UPROPERTY(Transient) TObjectPtr<UBorder> ToastBorder;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ToastText;
	UPROPERTY(Transient) TObjectPtr<UBorder> SubtitleBorder;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SubtitleText;
	UPROPERTY(Transient) TObjectPtr<USizeBox> BreathSize;
	UPROPERTY(Transient) TObjectPtr<UBorder> BreathCircle;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BreathPhase;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BreathCounter;

	UOverlaySlot* PanelOverlaySlot = nullptr;

	TArray<FMCTileRefs> Tiles;
	int32 FocusedIndex = INDEX_NONE;
	float ToastTimeLeft = 0.f;
	float SubtitleTimeLeft = 0.f;
	float FadeIn = 1.f;
	FName LastScreenId = NAME_None;
	EMCVoiceState VoiceState = EMCVoiceState::Off;
};
