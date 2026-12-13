#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/PlatformProcess.h"
#include "MCTypes.h"
#include "MCSessionSubsystem.generated.h"

struct FMCVoiceLink;

DECLARE_MULTICAST_DELEGATE_TwoParams(FMCVoiceNativeEvent, FName /*Command*/, const FString& /*Text*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMCVoiceEvent, FName, Command, const FString&, Text);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMCStringEvent, const FString&, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMCFloatEvent, float, Value);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMCBoolEvent, bool, bValue);

/**
 * Stan sesji, który przetrwa zmianę poziomu (np. przejście do lasu kolegi):
 * czas sesji i limit (FR-42), wezwanie opiekuna, zakończenie sesji (FR-04),
 * dziennik sesji z wynikami ćwiczeń (FR-12) oraz połączenie UDP z usługą głosową.
 *
 * Zdarzenia BlueprintAssignable są punktem zaczepienia dla panelu opiekuna
 * i czatu głosowego, które powstaną w innych częściach projektu.
 */
UCLASS()
class MECHACAREUI_API UMCSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Sesja ---
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void StartNewSession();

	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void EndSession(const FString& Reason);

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	bool IsSessionActive() const { return bSessionActive; }

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	float GetSessionMinutes() const;

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	float GetLimitMinutes() const { return LimitMinutes; }

	void ExtendLimit(float Minutes);
	bool bBreakReminderShown = false;

	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void CallCaregiver(const FString& Source);

	/** Opiekun potwierdził wezwanie (przycisk w panelu opiekuna). */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void AcknowledgeHelp();

	bool IsHelpPending() const { return bHelpPending; }
	const FDateTime& GetHelpTime() const { return HelpTime; }
	const TArray<FString>& GetRecentLines() const { return RecentLines; }
	int32 GetVoiceCommandCount() const { return VoiceCommandCount; }
	int32 GetJoystickCommandCount() const { return JoystickCommandCount; }
	int32 GetExerciseCount() const { return ExerciseResults.Num(); }
	int32 GetExerciseCorrectCount() const { return ExerciseCorrect; }

	void LogEvent(const FString& Type, const FString& Value);
	void LogExercise(const FString& Type, const FString& Question, const FString& Answer, bool bCorrect, float Seconds);
	void CountCommand(bool bVoice);

	// --- Ustawienia trwające między poziomami ---
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void SetVolume(float InVolume);

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	float GetVolume() const { return Volume; }

	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void SetMicrophoneOn(bool bOn);

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	bool IsMicrophoneOn() const { return bMicOn; }

	bool bAmbientOn = true;

	/** Ekran do pokazania po wczytaniu nowego poziomu (np. "wycieczka" po wejściu do lasu). */
	FName PendingScreen = NAME_None;
	int32 PendingSceneIndex = INDEX_NONE;

	// --- Głos ---
	bool IsVoiceOnline() const;

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	EMCVoiceState GetVoiceState() const;

	/**
	 * Szybkie przejście na sterowanie głosem (przycisk GŁOS / klawisz V):
	 * gdy usługa nie działa - uruchamia ją (Python + Vosk z folderu Glos pluginu),
	 * gdy działa - wstrzymuje albo wznawia słuchanie.
	 * Zwraca klucz tekstu z mechacare.json do pokazania użytkownikowi.
	 */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	FString ToggleVoice();

	/** Prosi usługę głosową o przeczytanie tekstu (lektor, jeśli jest polski głos). */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void Speak(const FString& Text);

	FMCVoiceNativeEvent OnVoiceCommandNative;

	UPROPERTY(BlueprintAssignable, Category = "MechaCare")
	FMCVoiceEvent OnVoiceCommand;

	UPROPERTY(BlueprintAssignable, Category = "MechaCare")
	FMCStringEvent OnCaregiverCalled;

	UPROPERTY(BlueprintAssignable, Category = "MechaCare")
	FMCStringEvent OnSessionEnded;

	UPROPERTY(BlueprintAssignable, Category = "MechaCare")
	FMCFloatEvent OnVolumeChanged;

	UPROPERTY(BlueprintAssignable, Category = "MechaCare")
	FMCBoolEvent OnMicrophoneChanged;

private:
	bool TickVoice(float DeltaTime);
	void HandleVoiceMessage(const FString& Message);
	void SaveSessionLog();
	void ApplyVolume();

	FString LaunchVoiceService();
	void StopVoiceService();
	void SendListening();

	TSharedPtr<FMCVoiceLink> VoiceLink;
	FProcHandle VoiceProcess;
	double VoiceLaunchTime = -1000.0;
	bool bWantListening = true;
	bool bSidecarListening = false;
	FTSTicker::FDelegateHandle TickerHandle;
	double LastHeartbeat = -1000.0;
	bool bSidecarSpeaking = false;

	bool bSessionActive = false;
	FDateTime SessionStartTime;
	double SessionStartSeconds = 0.0;
	float LimitMinutes = 20.f;
	float Volume = 0.8f;
	bool bMicOn = true;
	int32 VoiceCommandCount = 0;
	int32 JoystickCommandCount = 0;
	int32 ExerciseCorrect = 0;
	bool bHelpPending = false;
	FDateTime HelpTime;
	TArray<FString> RecentLines;

	TArray<TSharedPtr<FJsonValue>> Events;
	TArray<TSharedPtr<FJsonValue>> ExerciseResults;
};
