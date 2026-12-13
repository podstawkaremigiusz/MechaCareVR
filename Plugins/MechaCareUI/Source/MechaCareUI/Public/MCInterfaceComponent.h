#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MCTypes.h"
#include "MCInterfaceComponent.generated.h"

class AMCCharacter;
class AMCScenery;
class UMCPanelWidget;
class UMCSessionSubsystem;
struct FMCSpot;

// Treści wczytywane z mechacare.json (zwykłe struktury C++, bez refleksji).
struct FMCSceneInfo { FString Id; FString Name; FString Description; FString Map; };
struct FMCExhibitInfo { FString Title; FString Author; FString Year; FString Description; FString Texture; };
struct FMCAnswerInfo { FString Text; TArray<FString> Phrases; };
struct FMCExerciseInfo { FString Type; FString Place; FString Question; TArray<FMCAnswerInfo> Answers; int32 Correct = 0; };

/**
 * Logika interfejsu: które ekrany istnieją, co robią kafle, jak reagować
 * na komendy głosowe i na joystick. Wygląd jest w UMCPanelWidget,
 * ruch i wejście w AMCCharacter.
 *
 * Ekrany (identyfikatory):
 *  menu, wybor_sceny, wycieczka, wycieczka_menu, cwiczenie_propozycja,
 *  cwiczenie, cwiczenie_wynik, poczekalnia, muzeum, pomoc, przerwa, koniec
 */
UCLASS(ClassGroup = (MechaCare), meta = (BlueprintSpawnableComponent))
class MECHACAREUI_API UMCInterfaceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMCInterfaceComponent();

	void Init(AMCCharacter* InOwner, UMCPanelWidget* InPanel);
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// --- Wejście ---
	void HandleVoice(FName Command, const FString& Text);
	void HandleNavigate(int32 DX, int32 DY);
	void HandleConfirm();
	void HandleBack();
	void HandleHelpButton();
	void HandleCalibrateButton();
	void HandleStopSessionButton();
	void NotifyBlocked();
	void NotifyWalk(bool bStarted);
	void HoverTile(int32 Index);
	void ClickTile(int32 Index);

	/** Opiekun potwierdził wezwanie w swoim panelu: senior dostaje informację, że ktoś idzie. */
	void NotifyCaregiverComing();
	FString GetScreenLabel() const;
	FString GetPlaceLabel() const;

	/** Ćwiczenie oddechowe (kafel w menu spaceru albo komenda "oddech"). */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void StartBreathing();
	void ToggleWalk();

	/** Przycisk "ławka" na padzie/kontrolerze: usiądź na najbliższej ławce albo wstań. */
	void ToggleBench();

	/** Przycisk "patrz prosto" (wciśnięcie prawej gałki): wzrok na wprost. */
	void LookStraight();
	void HandleVoiceToggle();

	/** True, gdy joystick ma sterować ruchem w scenie (spacer bez otwartego menu). */
	bool IsWalkMode() const;

	// --- Dostęp z Blueprintów (np. ze sceny lasu kolegi) ---
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void ShowScreen(FName ScreenId);

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	FName GetCurrentScreen() const { return CurrentScreen; }

	/** Rozpoczyna ćwiczenie z pliku konfiguracji (-1 = następne po kolei). Można wołać z triggera w scenie. */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void StartExercise(int32 Index = -1);

	/** Dane rozmówcy z modułu AI / usługi sesji (zastępują wartości z pliku konfiguracji). */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void SetLoungeInfo(const FString& PartnerName, const FString& CommonTopic);

	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void StartTrip(int32 InSceneIndex);

	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void ShowToast(const FText& Text, bool bWarning = false);

private:
	void LoadContent();
	FMCScreenDef BuildDef(FName Id) const;
	void GoTo(FName Id, int32 FocusIndex = INDEX_NONE);
	void Refresh();
	void ActivateTile(const FMCTileDef& Tile);
	bool HandleScreenCommand(FName Command, const FString& Text);
	bool HandleBodyCommand(FName Command, const FString& Text);
	void OpenGuide();
	void BackToPath();
	void UpdateCommandsCard();
	FVector HomeLocation = FVector::ZeroVector;
	float HomeYaw = 0.f;
	bool bCommandsCardShown = false;
	FString CommandsCardSection;
	bool FindBenchSpot(FMCSpot& OutSpot) const;
	bool TileMatchesVoice(const FMCTileDef& Tile, FName Command, const FString& NormalizedText) const;
	void MoveFocus(int32 Step);
	void Feedback(const FString& Text);
	void NotUnderstood();
	void CallHelp(const FString& Source);
	void EndSession(const FString& Reason);
	void RestartSession();
	void AnswerExercise(int32 AnswerIndex);
	float ReadExhibit();
	void StartTour();
	void StopTour(bool bFinished);
	void UpdateTour();
	int32 MuseumCount() const;
	void ChangeVolume(float Delta);
	void ToggleAmbient();
	void Announce(const FString& Text);
	void AnnounceScreen();
	void UpdateHeader();
	FText TripStatusText() const;
	int32 FindScene(FName Command) const;

	// Sceny testowe (AMCScenery)
	bool EnsureWorld(FName WorldId);
	bool IsWorld(const TCHAR* WorldId) const;
	void MoveToExhibit(bool bGlide);
	void UpdateBreathing();
	static FName IconForTile(const FString& TileId);

	UPROPERTY() TObjectPtr<AMCCharacter> OwnerCharacter;
	UPROPERTY() TObjectPtr<UMCPanelWidget> Panel;
	UPROPERTY() TObjectPtr<UMCSessionSubsystem> Session;
	UPROPERTY() FMCScreenDef CurrentDef;
	UPROPERTY() TObjectPtr<AMCScenery> Scenery;
	bool bSceneryEnabled = false;

	FName CurrentScreen = NAME_None;
	FName HelpReturnScreen = NAME_None;
	FName GuideReturnScreen = NAME_None;
	int32 GuidePage = 0;
	bool bGuideShown = false;
	FName BreakReturnScreen = NAME_None;
	FName ExerciseReturnScreen = NAME_None;
	int32 Focus = 0;

	TArray<FMCSceneInfo> Scenes;
	TArray<FMCExhibitInfo> Exhibits;
	TArray<FMCExerciseInfo> Exercises;
	TArray<FString> LoungeTips;
	FString LoungePartner;
	FString LoungeTopic;

	int32 SceneIndex = 0;
	int32 MuseumIndex = 0;
	bool bMuseumZoom = false;
	int32 TipIndex = 0;
	int32 ExerciseIndex = 0;
	int32 NextExercise = 0;
	bool bLastAnswerCorrect = false;
	double ExerciseStartTime = 0.0;
	double TripStartTime = 0.0;
	bool bExerciseOffered = false;
	double EndScreenTime = 0.0;
	float HeaderTimer = 0.f;
	EMCVoiceState LastVoiceState = EMCVoiceState::Off;
	bool bTourActive = false;
	bool bTourReadNext = false;
	double TourNextTime = 0.0;
	double BreathStartTime = 0.0;
	int32 BreathPhaseKey = -100;
	FName BreathReturnScreen = NAME_None;
};
