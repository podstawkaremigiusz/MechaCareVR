#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MCVirtualPadWidget.generated.h"

class AMCCharacter;
class UButton;
class UTextBlock;

/**
 * Wirtualny joystick na ekranie komputera do testów "jak w VR" bez gogli i pada.
 * Strzałki/OK/Wróć działają jak prawdziwy joystick; SPACER uruchamia i zatrzymuje
 * marsz, a LEWO/PRAWO (przytrzymane) skręcają. GŁOS włącza sterowanie głosem.
 * Prawy przycisk myszy + ruch myszy = rozglądanie się (jak obrót głowy w goglach).
 */
UCLASS()
class MECHACAREUI_API UMCVirtualPadWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetOwnerCharacter(AMCCharacter* InCharacter) { OwnerCharacter = InCharacter; }
	void UpdateState(bool bWalkMode, bool bWalking, const FText& VoiceLabel);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void BuildTree();
	UButton* MakeButton(const FText& Label, float Width, float Height, const FLinearColor& Fill, UTextBlock** OutText = nullptr);
	void ReturnFocusToGame();

	UFUNCTION() void OnLeftPressed();
	UFUNCTION() void OnLeftReleased();
	UFUNCTION() void OnRightPressed();
	UFUNCTION() void OnRightReleased();
	UFUNCTION() void OnUpClicked();
	UFUNCTION() void OnDownClicked();
	UFUNCTION() void OnOkClicked();
	UFUNCTION() void OnWalkClicked();
	UFUNCTION() void OnBackClicked();
	UFUNCTION() void OnHelpClicked();
	UFUNCTION() void OnVoiceClicked();
	UFUNCTION() void OnViewClicked();

	TWeakObjectPtr<AMCCharacter> OwnerCharacter;

	UPROPERTY(Transient) TObjectPtr<UTextBlock> WalkText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> VoiceText;

	bool bLastWalkMode = false;
	bool bLastWalking = false;
};
