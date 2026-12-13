#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MCCaregiverPanelWidget.generated.h"

class AMCCharacter;
class UBorder;
class UTextBlock;
class UVerticalBox;

/**
 * Panel opiekuna na monitorze komputera (w goglach go nie widać - gogle pokazują
 * tylko scenę, a ten widget jest na ekranie podglądu). Pokazuje stan sesji,
 * wezwania pomocy z przyciskiem potwierdzenia i ostatnie zdarzenia.
 * Klawisz P chowa i pokazuje panel.
 */
UCLASS()
class MECHACAREUI_API UMCCaregiverPanelWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetOwnerCharacter(AMCCharacter* InCharacter) { OwnerCharacter = InCharacter; }
	void Refresh(float DeltaSeconds);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();
	UTextBlock* AddLine(UVerticalBox* Box, int32 Size, bool bBold, const FLinearColor& Color, float TopPadding = 2.f);
	class UButton* AddButton(class UHorizontalBox* Row, const FText& Label, const FLinearColor& Fill);
	void ReturnFocusToGame();

	UFUNCTION() void OnAcknowledgeClicked();
	UFUNCTION() void OnExtendClicked();
	UFUNCTION() void OnCalibrateClicked();
	UFUNCTION() void OnEndClicked();

	TWeakObjectPtr<AMCCharacter> OwnerCharacter;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> SeniorText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TimeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ScreenText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VoiceText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> CountsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EventsText;
	UPROPERTY(Transient) TObjectPtr<UBorder> AlertBorder;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AlertText;

	float Blink = 0.f;
};
