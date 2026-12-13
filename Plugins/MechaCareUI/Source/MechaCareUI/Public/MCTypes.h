#pragma once

#include "CoreMinimal.h"
#include "MCTypes.generated.h"

class UTexture2D;

/** Wygląd kafla: zwykły, wyróżniony (stan "włączone") albo pomoc (ceglasty). */
UENUM(BlueprintType)
enum class EMCTileStyle : uint8
{
	Normal,
	Primary,
	Help
};

/** Układ ekranu na panelu. */
UENUM(BlueprintType)
enum class EMCLayout : uint8
{
	Grid,       // kafle w siatce (menu główne, wybór sceny, odpowiedzi)
	Row,        // jeden rząd kafli na dole widoku (pauza w wycieczce)
	MediaSide,  // obraz po lewej, kafle po prawej (poczekalnia, muzeum)
	MediaFull,  // duży obraz + rząd kafli (przybliżenie w muzeum)
	Message,    // duży komunikat + kafle (pomoc, przerwa, koniec)
	Strip,      // cienki pasek na dole (spacer)
	Breath,     // ćwiczenie oddechowe: pulsujące koło + kafle
	Guide       // instrukcja: duże karty z obrazkiem i krótkim opisem
};

/** Stan sterowania głosem widoczny na pasku podpowiedzi. */
UENUM(BlueprintType)
enum class EMCVoiceState : uint8
{
	Off,        // usługa nie działa
	Starting,   // uruchamiamy usługę, czekamy na pierwszy sygnał
	Listening,  // słucha komend
	Paused      // działa, ale słuchanie wstrzymane (przycisk GŁOS / V)
};

USTRUCT(BlueprintType)
struct MECHACAREUI_API FMCTileDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText Title;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText Subtitle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	EMCTileStyle Style = EMCTileStyle::Normal;

	/** Ikona rysowana z kształtów (np. "drzewo", "rozmowa", "obraz", "pomoc"); puste = bez ikony. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FName Icon;

	/** W układzie MediaSide kafel zajmuje cały rząd. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	bool bFullRow = false;

	/** Identyfikatory komend z usługi głosowej, które aktywują ten kafel. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	TArray<FName> VoiceCommands;

	/** Dodatkowe frazy porównywane z surowym tekstem (np. odpowiedzi w ćwiczeniach). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	TArray<FString> VoicePhrases;
};

/** Karta instrukcji (obrazek, nagłówek, 1-3 krótkie linie). */
struct FMCGuideCard
{
	FName Icon;
	FText Title;
	FText Body;
};

USTRUCT(BlueprintType)
struct MECHACAREUI_API FMCScreenDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	EMCLayout Layout = EMCLayout::Grid;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	int32 Columns = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText HeaderLeft;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText HeaderRight;

	/** Duży tytuł (układ Message). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText Title;

	/** Treść pod tytułem (układ Message). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText Hint;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText HintRight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText MediaCaption;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText MediaTag;

	/** Napis na zastępczym polu, gdy nie ma tekstury. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	FText MediaPlaceholder;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	TObjectPtr<UTexture2D> MediaTexture = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	TArray<FMCTileDef> Tiles;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "MechaCare")
	int32 DefaultFocus = 0;

	/** Karty instrukcji (układ Guide). */
	TArray<FMCGuideCard> GuideCards;
};
