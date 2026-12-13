#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MCCommandsWidget.generated.h"

class UVerticalBox;

/** Ściąga komend głosowych z boku widoku (spacer ze sterowaniem głosem). */
UCLASS()
class MECHACAREUI_API UMCCommandsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetContent(const FText& Title, const TArray<FText>& Lines);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	void Fill();

	UPROPERTY() TObjectPtr<UVerticalBox> List;
	FText PendingTitle;
	TArray<FText> PendingLines;
};
