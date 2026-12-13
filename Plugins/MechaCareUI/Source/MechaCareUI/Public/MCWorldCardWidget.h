#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MCWorldCardWidget.generated.h"

class UOverlay;
class UTexture2D;

/**
 * Widget wyświetlany w świecie przez UWidgetComponent:
 * - płótno obrazu w muzeum (sama tekstura),
 * - tabliczka pod obrazem (tytuł, autor, rok).
 */
UCLASS()
class MECHACAREUI_API UMCWorldCardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ShowImage(UTexture2D* Texture);
	void ShowCard(const FText& Title, const FText& Subtitle);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void EnsureRoot();

	UPROPERTY(Transient) TObjectPtr<UOverlay> Root;
};
