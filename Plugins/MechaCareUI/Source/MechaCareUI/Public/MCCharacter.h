#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "InputCoreTypes.h"
#include "MCTypes.h"
#include "MCCharacter.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UMCInterfaceComponent;
class UMCPanelWidget;
class UMCSessionSubsystem;
class UMCVirtualPadWidget;
class UMCCaregiverPanelWidget;
class UWidgetComponent;
struct FMCSpot;

/** Rodzaj krótkiego dźwięku potwierdzenia. */
enum class EMCChime : uint8
{
	Focus,
	Ok,
	Error
};

/** Przyciski wirtualnego joysticka. */
enum class EMCPadAction : uint8
{
	Ok,
	Back,
	Help,
	Walk,
	Voice,
	Calibrate
};

/**
 * Postać gracza dla MechaCare: gogle VR (albo zwykła kamera bez gogli),
 * panel interfejsu przed oczami, wolny i płynny ruch (NFR-03),
 * sterowanie jednym joystickiem z filtrem drżenia rąk (FR-02)
 * oraz tryb dla osoby leżącej (FR-03): CalibrateView() ustawia bieżące
 * położenie głowy jako "patrzenie przed siebie".
 *
 * Wystarczy ustawić AMCGameMode jako tryb gry (albo tę klasę jako Default Pawn).
 */
UCLASS()
class MECHACAREUI_API AMCCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMCCharacter();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/** Ustawia bieżącą pozycję głowy jako widok na wprost (opiekun po założeniu gogli). */
	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void CalibrateView();

	UFUNCTION(BlueprintCallable, Category = "MechaCare")
	void StopAllMovement();

	void StartWalk(int32 Direction);
	bool IsAutoWalking() const { return AutoWalkDir != 0; }
	void TurnBy(float Degrees);

	/** Spojrzenie bez obracania ciała (głos: "spójrz w lewo", "patrz prosto"). Kąty względem przodu. */
	void LookTowards(float Yaw, float Pitch);
	bool IsLookingAside() const { return !LookTarget.IsNearlyZero(1.f); }

	/** Podejście do ławki i usiadnięcie (niższy punkt widzenia); wstaje każdy ruch albo StandUp. */
	void SitAt(const FMCSpot& Spot);
	void StandUp();

	/** Natychmiastowy powrót wzroku na wprost (reset po zgubieniu kierunku). */
	void ResetLook();

	/** Ściąga komend głosowych z prawej strony widoku. */
	void SetCommandsCard(bool bVisible, const FText& Title, const TArray<FText>& Lines);
	bool IsSeated() const { return bSeated || bSitAfterGlide; }
	void TeleportToSpot(const FMCSpot& Spot);
	void GlideToSpot(const FMCSpot& Spot, float Seconds);

	// Wirtualny joystick (test na ekranie komputera)
	void PadTurn(int32 Direction, bool bPressed);
	void PadVertical(int32 Direction);
	void PadAction(EMCPadAction Action);
	void ChangeSpeed(int32 Step);
	void PlacePanel(EMCLayout Layout);
	void PlayChime(EMCChime Kind);
	void SetAmbientSound(bool bOn);

	bool IsLyingMode() const { return bLyingMode; }
	/** Kąt łóżka pokazujemy tylko w goglach (bez gogli nie ma pozycji głowy). */
	bool ShowsBedAngle() const { return bLyingMode && bHasHeadPose; }
	float GetBedAngleDeg() const { return BedAngleDeg; }

	UFUNCTION(BlueprintPure, Category = "MechaCare")
	UMCInterfaceComponent* GetUILogic() const;
	UMCSessionSubsystem* GetSession() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MechaCare")
	TObjectPtr<USceneComponent> VROrigin;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MechaCare")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MechaCare")
	TObjectPtr<UWidgetComponent> UIPanel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "MechaCare")
	TObjectPtr<UMCInterfaceComponent> UILogic;

private:
	void LoadSettings();
	void PollInput(float DeltaSeconds);
	void UpdateMovement(float DeltaSeconds);
	void OnVoice(FName Command, const FString& Text);
	void UpdateDesktopTools(float DeltaSeconds);
	void UpdateGlide(float DeltaSeconds);
	void UpdateView(float DeltaSeconds);
	void ApplyViewOrigin();
	void CreateVirtualController();
	void UpdateVirtualController(bool bVisible, const FVector& Target, bool bOnPanel, bool bOnTile, float DeltaSeconds, USceneComponent* Hand);
	void CreateMotionControllers();
	USceneComponent* GetTrackedHand() const;
	UMaterialInstanceDynamic* MakeColor(const FLinearColor& Color);
	FVector EyeLocalPosition() const;

	TArray<FKey> LoadKeys(const FString& Name) const;
	bool AnyJustPressed(const TArray<FKey>& Keys) const;
	bool AnyDown(const TArray<FKey>& Keys) const;
	float AxisValue(const TArray<FKey>& Keys) const;
	float ApplyDeadZone(float Value) const;

	UPROPERTY() TObjectPtr<UMCPanelWidget> Panel;
	UPROPERTY() TObjectPtr<UMCSessionSubsystem> Session;
	UPROPERTY() TObjectPtr<UMCVirtualPadWidget> VirtualPad;
	UPROPERTY() TObjectPtr<UMCCaregiverPanelWidget> CaregiverPanel;

	// Kontrolery gogli (UMotionControllerComponent, jeśli silnik go ma)
	UPROPERTY() TObjectPtr<USceneComponent> RightHand;
	UPROPERTY() TObjectPtr<USceneComponent> LeftHand;
	bool bLeftHandActive = false;
	float CaregiverTimer = 0.f;

	// Wirtualny kontroler VR sterowany myszą (test bez gogli)
	UPROPERTY() TObjectPtr<USceneComponent> CtrlRoot;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> CtrlTrigger;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> CtrlLaser;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> CtrlDot;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatLaser;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatLaserActive;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatTrigger;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatTriggerPressed;
	float TriggerFlash = 0.f;

	FDelegateHandle VoiceHandle;
	FTimerHandle CalibrateTimer;

	// Klawisze z mechacare.json -> "klawisze"
	TArray<FKey> KeysOk, KeysBack, KeysHelp, KeysCalibrate, KeysStop, KeysVoice, KeysWalk, KeysCaregiver;
	TArray<FKey> KeysLeftHand, KeysRightHand;
	TArray<FKey> KeysAxisX, KeysAxisY, KeysLeft, KeysRight, KeysUp, KeysDown;
	TArray<FKey> KeysViewX, KeysViewY, KeysBench, KeysLookReset;
	void UpdateStickLook(float DeltaSeconds);
	void PlaceCommandsCard();
	void FollowCommandsCard(float DeltaSeconds, bool bSnap);
	FRotator CardViewRot = FRotator::ZeroRotator;
	bool bCardSnap = true;
	UPROPERTY() TObjectPtr<UWidgetComponent> CommandsCard;
	bool bViewSnapArmedX = true;
	bool bVoiceLook = false; // spojrzenie z komendy głosowej wraca przed siebie przy ruszeniu
	bool bViewSnapArmedY = true;

	// Ustawienia
	bool bLyingMode = true;
	bool bWalkTowardsGaze = false;
	float EyeHeight = 160.f;
	float PanelDistance = 190.f;
	float PanelScale = 0.1f;
	float SpeedCmS = 60.f;
	float SpeedMin = 30.f;
	float SpeedMax = 110.f;
	float SpeedStep = 20.f;
	float TurnRateDegS = 15.f;
	float DeadZone = 0.45f;
	float HoldTime = 0.25f;
	float RepeatTime = 0.9f;
	float ConfirmLockout = 0.6f;

	// Stan
	float BedAngleDeg = 90.f;
	FQuat CalibComp = FQuat::Identity;
	FVector CalibHeadPos = FVector::ZeroVector;
	EMCLayout PanelLayout = EMCLayout::Grid;
	FRotator LookTarget = FRotator::ZeroRotator;
	FRotator LookCurrent = FRotator::ZeroRotator;
	bool bLookAnim = false;
	float LookSpeedDegS = 30.f;
	bool bSeated = false;
	bool bSitAfterGlide = false;
	float SeatBlend = 0.f;
	FVector SeatOffset = FVector(-40.f, 0.f, -45.f);
	bool bHasHeadPose = false;
	bool bPadCreated = false;
	int32 LastHoverTile = INDEX_NONE;
	int32 AutoWalkDir = 0;
	int32 PadTurnDir = 0;
	float LastStickY = 0.f;
	FRotator DesktopLook = FRotator::ZeroRotator;
	bool bGliding = false;
	float GlideTime = 0.f;
	float GlideDuration = 1.f;
	FVector GlideFrom = FVector::ZeroVector;
	FVector GlideTo = FVector::ZeroVector;
	float GlideYawFrom = 0.f;
	float GlideYawTo = 0.f;
	float TurnRemaining = 0.f;
	float CurrentTurnRate = 0.f;
	float StickForward = 0.f;
	float StickTurn = 0.f;
	float BlockedTime = 0.f;
	FIntPoint NavDir = FIntPoint::ZeroValue;
	float NavHeld = 0.f;
	bool bNavFired = false;
	double LastConfirmTime = -100.0;
};
