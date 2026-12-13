#include "MCCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MCConfig.h"
#include "MCInterfaceComponent.h"
#include "MCPanelWidget.h"
#include "MCScenery.h"
#include "MCVirtualPadWidget.h"
#include "MCCaregiverPanelWidget.h"
#include "MCCommandsWidget.h"

// Kontrolery gogli: klasa UMotionControllerComponent jest w module HeadMountedDisplay.
// Jeśli w tej wersji silnika jej nie ma, laser działa tylko z myszą.
#if __has_include("MotionControllerComponent.h")
#include "MotionControllerComponent.h"
#define MC_WITH_MOTION_CONTROLLERS 1
#else
#define MC_WITH_MOTION_CONTROLLERS 0
#endif
#include "MCSessionSubsystem.h"
#include "MCStyle.h"
#include "Sound/AmbientSound.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

AMCCharacter::AMCCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);

	VROrigin = CreateDefaultSubobject<USceneComponent>(TEXT("VROrigin"));
	VROrigin->SetupAttachment(GetCapsuleComponent());
	VROrigin->SetRelativeLocation(FVector(0.f, 0.f, -88.f));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(VROrigin);
	Camera->bLockToHmd = true;
	Camera->bUsePawnControlRotation = false;

	UIPanel = CreateDefaultSubobject<UWidgetComponent>(TEXT("UIPanel"));
	UIPanel->SetupAttachment(GetCapsuleComponent());
	UIPanel->SetWidgetSpace(EWidgetSpace::World);
	UIPanel->SetWidgetClass(UMCPanelWidget::StaticClass());
	UIPanel->SetDrawSize(FVector2D(1800.f, 1150.f));
	UIPanel->SetPivot(FVector2D(0.5f, 0.5f));
	UIPanel->SetBlendMode(EWidgetBlendMode::Transparent);
	UIPanel->SetTwoSided(false);
	UIPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UIPanel->SetGenerateOverlapEvents(false);
	UIPanel->SetCastShadow(false);

	UILogic = CreateDefaultSubobject<UMCInterfaceComponent>(TEXT("UILogic"));

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = false;
		Move->MaxWalkSpeed = 60.f;
		Move->MaxAcceleration = 80.f;              // ok. 1 s do pełnej prędkości: brak szarpnięć
		Move->BrakingDecelerationWalking = 160.f;  // łagodne hamowanie
		Move->GroundFriction = 4.f;
	}
}

UMCInterfaceComponent* AMCCharacter::GetUILogic() const
{
	return UILogic;
}

UMCSessionSubsystem* AMCCharacter::GetSession() const
{
	return Session;
}

void AMCCharacter::CreateMotionControllers()
{
#if MC_WITH_MOTION_CONTROLLERS
	// Źródła "...Aim" w OpenXR dają kierunek wskazywania (jak promień z kontrolera Quest).
	auto MakeHand = [this](const TCHAR* Name, const TCHAR* Source) -> USceneComponent*
	{
		UMotionControllerComponent* Hand = NewObject<UMotionControllerComponent>(this, Name);
		Hand->SetupAttachment(VROrigin);
		Hand->SetTrackingMotionSource(FName(Source));
		Hand->RegisterComponent();
		return Hand;
	};
	RightHand = MakeHand(TEXT("RightHandAim"), TEXT("RightAim"));
	LeftHand = MakeHand(TEXT("LeftHandAim"), TEXT("LeftAim"));
#endif
}

USceneComponent* AMCCharacter::GetTrackedHand() const
{
#if MC_WITH_MOTION_CONTROLLERS
	const UMotionControllerComponent* Right = Cast<UMotionControllerComponent>(RightHand.Get());
	const UMotionControllerComponent* Left = Cast<UMotionControllerComponent>(LeftHand.Get());
	const bool bRight = Right && Right->IsTracked();
	const bool bLeft = Left && Left->IsTracked();
	if (bLeftHandActive && bLeft)
	{
		return LeftHand;
	}
	if (bRight)
	{
		return RightHand;
	}
	if (bLeft)
	{
		return LeftHand;
	}
#endif
	return nullptr;
}

void AMCCharacter::LoadSettings()
{
	const FMCConfig& Cfg = FMCConfig::Get();
	bLyingMode       = Cfg.Bool(TEXT("ustawienia.tryb_lezacy"), true);
	LookSpeedDegS    = static_cast<float>(Cfg.Num(TEXT("ustawienia.spojrzenie_predkosc_st_s"), 30.0));
	bWalkTowardsGaze = Cfg.Bool(TEXT("ustawienia.idz_tam_gdzie_patrze"), false);
	EyeHeight        = static_cast<float>(Cfg.Num(TEXT("ustawienia.wysokosc_oczu_cm"), 160.0));
	PanelDistance    = static_cast<float>(Cfg.Num(TEXT("ustawienia.odleglosc_panelu_cm"), 190.0));
	PanelScale       = static_cast<float>(Cfg.Num(TEXT("ustawienia.skala_panelu"), 0.1));
	SpeedCmS         = static_cast<float>(Cfg.Num(TEXT("ustawienia.predkosc_cm_s"), 60.0));
	SpeedMin         = static_cast<float>(Cfg.Num(TEXT("ustawienia.predkosc_min_cm_s"), 30.0));
	SpeedMax         = static_cast<float>(Cfg.Num(TEXT("ustawienia.predkosc_max_cm_s"), 110.0));
	SpeedStep        = static_cast<float>(Cfg.Num(TEXT("ustawienia.zmiana_predkosci_cm_s"), 20.0));
	TurnRateDegS     = static_cast<float>(Cfg.Num(TEXT("ustawienia.obrot_st_s"), 15.0));
	DeadZone         = static_cast<float>(Cfg.Num(TEXT("ustawienia.martwa_strefa_joysticka"), 0.45));
	HoldTime         = static_cast<float>(Cfg.Num(TEXT("ustawienia.przytrzymanie_s"), 0.25));
	RepeatTime       = static_cast<float>(Cfg.Num(TEXT("ustawienia.powtarzanie_s"), 0.9));
	ConfirmLockout   = static_cast<float>(Cfg.Num(TEXT("ustawienia.blokada_przycisku_s"), 0.6));

	KeysOk        = LoadKeys(TEXT("ok"));
	KeysBack      = LoadKeys(TEXT("wroc"));
	KeysHelp      = LoadKeys(TEXT("pomoc"));
	KeysCalibrate = LoadKeys(TEXT("ustaw_widok"));
	KeysStop      = LoadKeys(TEXT("stop_sesja"));
	KeysVoice     = LoadKeys(TEXT("glos"));
	KeysWalk      = LoadKeys(TEXT("spacer"));
	KeysCaregiver = LoadKeys(TEXT("panel_opiekuna"));
	KeysLeftHand  = LoadKeys(TEXT("reka_lewa"));
	KeysRightHand = LoadKeys(TEXT("reka_prawa"));
	KeysAxisX     = LoadKeys(TEXT("os_x"));
	KeysAxisY     = LoadKeys(TEXT("os_y"));
	KeysViewX     = LoadKeys(TEXT("widok_x"));
	KeysViewY     = LoadKeys(TEXT("widok_y"));
	KeysBench     = LoadKeys(TEXT("lawka"));
	KeysLookReset = LoadKeys(TEXT("patrz_prosto"));
	KeysLeft      = LoadKeys(TEXT("lewo"));
	KeysRight     = LoadKeys(TEXT("prawo"));
	KeysUp        = LoadKeys(TEXT("gora"));
	KeysDown      = LoadKeys(TEXT("dol"));
}

TArray<FKey> AMCCharacter::LoadKeys(const FString& Name) const
{
	TArray<FKey> Keys;
	for (const FString& KeyName : FMCConfig::Get().StrArray(TEXT("klawisze.") + Name))
	{
		const FKey Key(*KeyName);
		if (Key.IsValid())
		{
			Keys.Add(Key);
		}
		else
		{
			UE_LOG(LogMechaCare, Warning, TEXT("Nieznany klawisz \"%s\" w klawisze.%s"), *KeyName, *Name);
		}
	}
	return Keys;
}

void AMCCharacter::BeginPlay()
{
	Super::BeginPlay();

	LoadSettings();

	if (UGameInstance* GI = GetGameInstance())
	{
		Session = GI->GetSubsystem<UMCSessionSubsystem>();
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = SpeedCmS;
	}

	UIPanel->SetRelativeScale3D(FVector(PanelScale));
	const FString MaterialPath = FMCConfig::Get().Str(TEXT("ustawienia.material_panelu"));
	if (!MaterialPath.IsEmpty())
	{
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath))
		{
			UIPanel->SetMaterial(0, Material);
		}
	}
	UIPanel->InitWidget();
	Panel = Cast<UMCPanelWidget>(UIPanel->GetUserWidgetObject());

	// Pierwsza kalibracja od razu, druga po sekundzie, gdy gogle podają już pozycję głowy.
	CalibrateView();
	GetWorldTimerManager().SetTimer(CalibrateTimer, this, &AMCCharacter::CalibrateView, 1.0f, false);

	if (Session)
	{
		VoiceHandle = Session->OnVoiceCommandNative.AddUObject(this, &AMCCharacter::OnVoice);
	}

	CreateMotionControllers();
	UILogic->Init(this, Panel);

	// Stan dźwięków otoczenia przenosi się między poziomami.
	if (Session && !Session->bAmbientOn)
	{
		FTimerHandle AmbientTimer;
		GetWorldTimerManager().SetTimer(AmbientTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			SetAmbientSound(false);
		}), 0.5f, false);
	}
}

void AMCCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Session)
	{
		Session->OnVoiceCommandNative.Remove(VoiceHandle);
	}
	Super::EndPlay(EndPlayReason);
}

// ---------------------------------------------------------------------------
// Widok i panel
// ---------------------------------------------------------------------------

FVector AMCCharacter::EyeLocalPosition() const
{
	// Na ławce oczy są niżej i trochę z tyłu (nad siedziskiem).
	return FVector(0.f, 0.f, EyeHeight - GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()) + SeatOffset * SeatBlend;
}

void AMCCharacter::CalibrateView()
{
	if (!Camera || !VROrigin)
	{
		return;
	}

	// Przy bLockToHmd względna transformacja kamery = pozycja gogli w przestrzeni śledzenia.
	// Bez gogli kamera stoi w zerze, więc te same obliczenia dają zwykły widok na wprost.
	const bool bStereo = GEngine && GEngine->IsStereoscopic3D();
	if (!bStereo)
	{
		// Bez gogli kalibracja = patrzenie prosto przed siebie.
		DesktopLook = FRotator::ZeroRotator;
		Camera->SetRelativeRotation(DesktopLook);
	}
	LookTarget = FRotator::ZeroRotator;
	LookCurrent = FRotator::ZeroRotator;
	bLookAnim = false;

	const FQuat Head = Camera->GetRelativeRotation().Quaternion();
	const FVector HeadPos = Camera->GetRelativeLocation();

	// W goglach pozycja głowy nigdy nie jest dokładnie zerowa.
	bHasHeadPose = !HeadPos.IsNearlyZero(0.5);

	const FRotator HeadRot = Head.Rotator();
	// Osoba leżąca płasko patrzy w sufit (pitch 90), przy oparciu uniesionym o 35 st. pitch to ok. 55.
	BedAngleDeg = FMath::Clamp(90.f - static_cast<float>(HeadRot.Pitch), 0.f, 90.f);

	// Tryb leżący: kompensujemy cały obrót głowy (także pochylenie), więc wygodna pozycja
	// na łóżku = patrzenie przed siebie w lesie. Tryb siedzący: tylko obrót w poziomie.
	CalibComp = bLyingMode
		? Head.Inverse()
		: FRotator(0.f, HeadRot.Yaw, 0.f).Quaternion().Inverse();
	CalibHeadPos = HeadPos;
	ApplyViewOrigin();
}

void AMCCharacter::ApplyViewOrigin()
{
	if (!VROrigin)
	{
		return;
	}
	// W goglach "spójrz w lewo" obraca cały świat wokół oczu (powoli), bez gogli robi to kamera.
	const FQuat Look = FRotator(LookCurrent.Pitch, LookCurrent.Yaw, 0.f).Quaternion();
	const FQuat Rotation = Look * CalibComp;
	const FVector OriginPos = EyeLocalPosition() - Rotation.RotateVector(CalibHeadPos);
	VROrigin->SetRelativeLocationAndRotation(OriginPos, Rotation);
	PlacePanel(PanelLayout);
}

void AMCCharacter::UpdateStickLook(float DeltaSeconds)
{
	const float VX = ApplyDeadZone(FMath::Clamp(AxisValue(KeysViewX), -1.f, 1.f));
	const float VY = ApplyDeadZone(FMath::Clamp(AxisValue(KeysViewY), -1.f, 1.f));
	const bool bStereo = GEngine && GEngine->IsStereoscopic3D();
	if (bStereo)
	{
		// W goglach obrót skokowy (mniej zawrotów głowy): wychylenie = 30 st. w bok albo 15 st. w pionie.
		const FMCConfig& Cfg = FMCConfig::Get();
		const float SnapYaw = static_cast<float>(Cfg.Num(TEXT("ustawienia.obrot_widoku_vr_st"), 30.0));
		const float SnapPitch = static_cast<float>(Cfg.Num(TEXT("ustawienia.pochylenie_widoku_vr_st"), 15.0));
		bool bSnapped = false;
		if (FMath::Abs(VX) > 0.7f && bViewSnapArmedX)
		{
			LookTarget.Yaw = FMath::Clamp(static_cast<float>(LookTarget.Yaw) + FMath::Sign(VX) * SnapYaw, -150.f, 150.f);
			bViewSnapArmedX = false;
			bSnapped = true;
		}
		else if (FMath::Abs(VX) < 0.3f)
		{
			bViewSnapArmedX = true;
		}
		if (FMath::Abs(VY) > 0.7f && bViewSnapArmedY)
		{
			LookTarget.Pitch = FMath::Clamp(static_cast<float>(LookTarget.Pitch) + FMath::Sign(VY) * SnapPitch, -45.f, 45.f);
			bViewSnapArmedY = false;
			bSnapped = true;
		}
		else if (FMath::Abs(VY) < 0.3f)
		{
			bViewSnapArmedY = true;
		}
		if (bSnapped)
		{
			bVoiceLook = false;
			LookCurrent = LookTarget;
			bLookAnim = false;
			ApplyViewOrigin();
		}
		return;
	}

	if (FMath::IsNearlyZero(VX) && FMath::IsNearlyZero(VY))
	{
		return;
	}
	// Bez gogli: płynne rozglądanie się prawą gałką pada.
	const float Rate = static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.obrot_widoku_st_s"), 80.0));
	bLookAnim = false;
	bVoiceLook = false;
	DesktopLook.Yaw = FMath::Clamp(static_cast<float>(DesktopLook.Yaw) + VX * Rate * DeltaSeconds, -170.f, 170.f);
	DesktopLook.Pitch = FMath::Clamp(static_cast<float>(DesktopLook.Pitch) + VY * Rate * 0.7f * DeltaSeconds, -75.f, 75.f);
	LookTarget = DesktopLook;
	if (Camera)
	{
		Camera->SetRelativeRotation(DesktopLook);
	}
}

void AMCCharacter::ResetLook()
{
	LookTarget = FRotator::ZeroRotator;
	LookCurrent = FRotator::ZeroRotator;
	bLookAnim = false;
	const bool bStereo = GEngine && GEngine->IsStereoscopic3D();
	if (!bStereo && Camera)
	{
		DesktopLook = FRotator::ZeroRotator;
		Camera->SetRelativeRotation(DesktopLook);
	}
	ApplyViewOrigin();
}

void AMCCharacter::SetCommandsCard(bool bVisible, const FText& Title, const TArray<FText>& Lines)
{
	if (!bVisible)
	{
		if (CommandsCard)
		{
			CommandsCard->SetVisibility(false);
		}
		return;
	}
	if (!CommandsCard)
	{
		CommandsCard = NewObject<UWidgetComponent>(this, TEXT("CommandsCard"));
		CommandsCard->SetupAttachment(GetCapsuleComponent());
		CommandsCard->SetWidgetSpace(EWidgetSpace::World);
		CommandsCard->SetWidgetClass(UMCCommandsWidget::StaticClass());
		CommandsCard->SetDrawSize(FVector2D(640.f, 900.f));
		CommandsCard->SetPivot(FVector2D(0.5f, 0.5f));
		CommandsCard->SetBlendMode(EWidgetBlendMode::Transparent);
		CommandsCard->SetTwoSided(false);
		CommandsCard->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		CommandsCard->SetGenerateOverlapEvents(false);
		CommandsCard->SetCastShadow(false);
		// Ściąga podąża za wzrokiem, więc jej położenie liczymy sami (w świecie, nie względem ciała).
		CommandsCard->SetUsingAbsoluteLocation(true);
		CommandsCard->SetUsingAbsoluteRotation(true);
		CommandsCard->RegisterComponent();
		CommandsCard->InitWidget();
		CommandsCard->SetRelativeScale3D(FVector(PanelScale));
	}
	if (UMCCommandsWidget* Widget = Cast<UMCCommandsWidget>(CommandsCard->GetUserWidgetObject()))
	{
		Widget->SetContent(Title, Lines);
	}
	bCardSnap = !CommandsCard->IsVisible();
	PlaceCommandsCard();
	CommandsCard->SetVisibility(true);
}

void AMCCharacter::PlaceCommandsCard()
{
	FollowCommandsCard(0.f, true);
}

void AMCCharacter::FollowCommandsCard(float DeltaSeconds, bool bSnap)
{
	if (!CommandsCard || !Camera || (!bSnap && !CommandsCard->IsVisible()))
	{
		return;
	}
	// Ściąga wisi po prawej stronie tego, na co patrzymy, i płynnie (z lekkim opóźnieniem)
	// podąża za obrotem głowy / widoku - bez szarpania w goglach.
	const FVector Eye = Camera->GetComponentLocation();
	FRotator View = Camera->GetComponentRotation();
	View.Roll = 0.f;
	View.Pitch = FMath::Clamp(static_cast<float>(View.Pitch), -50.f, 50.f);
	if (bSnap || bCardSnap)
	{
		CardViewRot = View;
		bCardSnap = false;
	}
	else
	{
		CardViewRot = FMath::RInterpTo(CardViewRot, View, DeltaSeconds, 4.f);
	}
	const FVector Location = Eye + CardViewRot.RotateVector(FVector(PanelDistance * 0.85f, PanelDistance * 0.42f, -10.f));
	CommandsCard->SetWorldLocationAndRotation(Location, (Eye - Location).Rotation());
}

void AMCCharacter::LookTowards(float Yaw, float Pitch)
{
	LookTarget = FRotator(FMath::Clamp(Pitch, -60.f, 60.f), FMath::Clamp(Yaw, -150.f, 150.f), 0.f);
	bLookAnim = true;
	bVoiceLook = true;
}

void AMCCharacter::SitAt(const FMCSpot& Spot)
{
	const float Distance = static_cast<float>(FVector::Dist2D(GetActorLocation(), Spot.Location));
	GlideToSpot(Spot, FMath::Clamp(Distance / 110.f, 1.5f, 12.f));
	bSitAfterGlide = true;
	LookTowards(0.f, 0.f);
}

void AMCCharacter::StandUp()
{
	bSeated = false;
	bSitAfterGlide = false;
}

void AMCCharacter::UpdateView(float DeltaSeconds)
{
	bool bChanged = false;

	const float SeatTarget = bSeated ? 1.f : 0.f;
	if (!FMath::IsNearlyEqual(SeatBlend, SeatTarget))
	{
		// Siadanie i wstawanie trwa ok. 1,5 s, z łagodnym końcem.
		SeatBlend = FMath::FInterpConstantTo(SeatBlend, SeatTarget, DeltaSeconds, 0.7f);
		bChanged = true;
	}

	if (bLookAnim)
	{
		const bool bStereo = GEngine && GEngine->IsStereoscopic3D();
		if (bStereo)
		{
			LookCurrent = FMath::RInterpConstantTo(LookCurrent, LookTarget, DeltaSeconds, LookSpeedDegS);
			bLookAnim = !LookCurrent.Equals(LookTarget, 0.1f);
			bChanged = true;
		}
		else if (Camera)
		{
			if (!LookCurrent.IsNearlyZero())
			{
				LookCurrent = FRotator::ZeroRotator;
				bChanged = true;
			}
			DesktopLook = FMath::RInterpConstantTo(DesktopLook, LookTarget, DeltaSeconds, LookSpeedDegS * 1.5f);
			Camera->SetRelativeRotation(DesktopLook);
			bLookAnim = !DesktopLook.Equals(LookTarget, 0.1f);
		}
	}

	if (bChanged)
	{
		ApplyViewOrigin();
	}
}

void AMCCharacter::PlacePanel(EMCLayout Layout)
{
	if (!UIPanel)
	{
		return;
	}
	const FMCConfig& Cfg = FMCConfig::Get();

	float Down = static_cast<float>(Cfg.Num(TEXT("ustawienia.panel_obnizenie_cm"), 5.0));
	if (Layout == EMCLayout::Strip)
	{
		Down = static_cast<float>(Cfg.Num(TEXT("ustawienia.pasek_obnizenie_cm"), 30.0));
	}
	else if (Layout == EMCLayout::Row)
	{
		Down = static_cast<float>(Cfg.Num(TEXT("ustawienia.rzad_obnizenie_cm"), 18.0));
	}

	PanelLayout = Layout;
	PlaceCommandsCard();
	const FVector Eye = EyeLocalPosition();
	const FVector Location = Eye + FVector(PanelDistance, 0.f, -Down);
	// Oś X widgetu skierowana do oczu: panel zawsze zwrócony przodem do użytkownika.
	const FRotator Rotation = (Eye - Location).Rotation();
	UIPanel->SetRelativeLocationAndRotation(Location, Rotation);

	const bool bShowStrip = Cfg.Bool(TEXT("ustawienia.pasek_podczas_spaceru"), true);
	UIPanel->SetVisibility(Layout != EMCLayout::Strip || bShowStrip);
}

// ---------------------------------------------------------------------------
// Ruch (wolny i płynny, NFR-03)
// ---------------------------------------------------------------------------

void AMCCharacter::StartWalk(int32 Direction)
{
	AutoWalkDir = FMath::Clamp(Direction, -1, 1);
	BlockedTime = 0.f;
	if (AutoWalkDir != 0)
	{
		// Ruszamy: wstajemy z ławki i wracamy wzrokiem przed siebie.
		StandUp();
		if (bVoiceLook && IsLookingAside())
		{
			LookTowards(0.f, 0.f);
		}
	}
}

void AMCCharacter::StopAllMovement()
{
	AutoWalkDir = 0;
	PadTurnDir = 0;
	TurnRemaining = 0.f;
	CurrentTurnRate = 0.f;
	StickForward = 0.f;
	StickTurn = 0.f;
	BlockedTime = 0.f;
}

void AMCCharacter::TurnBy(float Degrees)
{
	TurnRemaining = Degrees;
}

void AMCCharacter::ChangeSpeed(int32 Step)
{
	SpeedCmS = FMath::Clamp(SpeedCmS + Step * SpeedStep, SpeedMin, SpeedMax);
}

void AMCCharacter::UpdateMovement(float DeltaSeconds)
{
	if (bGliding || !UILogic || !UILogic->IsWalkMode())
	{
		return;
	}

	// Kierunek marszu: przód ciała (domyślnie) albo kierunek patrzenia.
	FVector Forward = GetActorForwardVector();
	if (bWalkTowardsGaze && Camera)
	{
		FVector Gaze = Camera->GetForwardVector();
		Gaze.Z = 0.f;
		if (Gaze.Normalize())
		{
			Forward = Gaze;
		}
	}

	// Spacer automatyczny: joystick/przycisk/głos tylko go włącza i wyłącza (FR-02).
	const float Input = static_cast<float>(AutoWalkDir);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = Input < 0.f ? SpeedCmS * 0.6f : SpeedCmS; // do tyłu wolniej
	}
	if (!FMath::IsNearlyZero(Input))
	{
		AddMovementInput(Forward, Input);
	}

	// Spacer przy przeszkodzie: zatrzymaj i poinformuj zamiast "pchać" w ścianę.
	if (AutoWalkDir != 0)
	{
		BlockedTime = GetVelocity().Size2D() < 5.f ? BlockedTime + DeltaSeconds : 0.f;
		if (BlockedTime > 1.5f)
		{
			AutoWalkDir = 0;
			BlockedTime = 0.f;
			UILogic->NotifyBlocked();
		}
	}

	// Obrót: joystick albo zadany kąt z komendy, zawsze z łagodnym rozpędzaniem i hamowaniem.
	const float TurnInput = FMath::Clamp(StickTurn + static_cast<float>(PadTurnDir), -1.f, 1.f);
	float TargetRate = TurnInput * TurnRateDegS;
	if (!FMath::IsNearlyZero(TurnInput))
	{
		TurnRemaining = 0.f;
	}
	else if (!FMath::IsNearlyZero(TurnRemaining))
	{
		const float Ease = FMath::Clamp(FMath::Abs(TurnRemaining) / 20.f, 0.25f, 1.f);
		TargetRate = FMath::Sign(TurnRemaining) * TurnRateDegS * Ease;
	}
	CurrentTurnRate = FMath::FInterpTo(CurrentTurnRate, TargetRate, DeltaSeconds, 4.f);

	float Delta = CurrentTurnRate * DeltaSeconds;
	if (!FMath::IsNearlyZero(TurnRemaining) && FMath::Sign(Delta) == FMath::Sign(TurnRemaining))
	{
		if (FMath::Abs(Delta) >= FMath::Abs(TurnRemaining))
		{
			Delta = TurnRemaining;
			TurnRemaining = 0.f;
			CurrentTurnRate = 0.f;
		}
		else
		{
			TurnRemaining -= Delta;
		}
	}
	if (!FMath::IsNearlyZero(Delta))
	{
		AddActorWorldRotation(FRotator(0.f, Delta, 0.f));
	}
}

// ---------------------------------------------------------------------------
// Wejście: jeden joystick + duży przycisk (FR-02), klawiatura do testów
// ---------------------------------------------------------------------------

bool AMCCharacter::AnyJustPressed(const TArray<FKey>& Keys) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return false;
	}
	for (const FKey& Key : Keys)
	{
		if (PC->WasInputKeyJustPressed(Key))
		{
			return true;
		}
	}
	return false;
}

bool AMCCharacter::AnyDown(const TArray<FKey>& Keys) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return false;
	}
	for (const FKey& Key : Keys)
	{
		if (PC->IsInputKeyDown(Key))
		{
			return true;
		}
	}
	return false;
}

float AMCCharacter::AxisValue(const TArray<FKey>& Keys) const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return 0.f;
	}
	float Value = 0.f;
	for (const FKey& Key : Keys)
	{
		const float V = PC->GetInputAnalogKeyState(Key);
		if (FMath::Abs(V) > FMath::Abs(Value))
		{
			Value = V;
		}
	}
	return Value;
}

float AMCCharacter::ApplyDeadZone(float Value) const
{
	const float Abs = FMath::Abs(Value);
	if (Abs < DeadZone)
	{
		return 0.f;
	}
	return FMath::Sign(Value) * FMath::Clamp((Abs - DeadZone) / FMath::Max(0.01f, 1.f - DeadZone), 0.f, 1.f);
}

void AMCCharacter::PollInput(float DeltaSeconds)
{
	if (!UILogic || !GetController())
	{
		return;
	}

	auto Count = [this]() { if (Session) { Session->CountCommand(false); } };

	// Przyciski
	if (AnyJustPressed(KeysStop))      { Count(); UILogic->HandleStopSessionButton(); }
	if (AnyJustPressed(KeysCalibrate)) { Count(); UILogic->HandleCalibrateButton(); }
	if (AnyJustPressed(KeysHelp))      { Count(); UILogic->HandleHelpButton(); }
	if (AnyJustPressed(KeysBack))      { Count(); UILogic->HandleBack(); }
	if (AnyJustPressed(KeysVoice))     { Count(); UILogic->HandleVoiceToggle(); }
	if (AnyJustPressed(KeysWalk))      { Count(); UILogic->ToggleWalk(); }
	if (AnyJustPressed(KeysBench))     { Count(); UILogic->ToggleBench(); }
	if (AnyJustPressed(KeysLookReset)) { Count(); UILogic->LookStraight(); }
	if (AnyJustPressed(KeysOk))
	{
		// Drżenie rąk często daje podwójne naciśnięcie: drugie w krótkim czasie ignorujemy.
		const double Time = GetWorld()->GetRealTimeSeconds();
		if (Time - LastConfirmTime > ConfirmLockout)
		{
			LastConfirmTime = Time;
			Count();
			UILogic->HandleConfirm();
		}
	}

	// Prawa gałka (pad, prawy kontroler VR): rozglądanie się, niezależnie od kierunku marszu.
	UpdateStickLook(DeltaSeconds);

	// Osie: lewa gałka / joystick + strzałki
	float AX = AxisValue(KeysAxisX) + (AnyDown(KeysRight) ? 1.f : 0.f) - (AnyDown(KeysLeft) ? 1.f : 0.f);
	float AY = AxisValue(KeysAxisY) + (AnyDown(KeysUp) ? 1.f : 0.f) - (AnyDown(KeysDown) ? 1.f : 0.f);
	AX = FMath::Clamp(AX, -1.f, 1.f);
	AY = FMath::Clamp(AY, -1.f, 1.f);

	if (UILogic->IsWalkMode())
	{
		// Wychylenie w przód = rusz (dalej idzie samo), w tył = stop, na boki = skręt.
		const float StickY = ApplyDeadZone(AY);
		if (StickY > 0.3f && LastStickY <= 0.3f && AutoWalkDir == 0)
		{
			Count();
			StartWalk(1);
			UILogic->NotifyWalk(true);
		}
		else if (StickY < -0.3f && LastStickY >= -0.3f && AutoWalkDir != 0)
		{
			Count();
			AutoWalkDir = 0;
			UILogic->NotifyWalk(false);
		}
		LastStickY = StickY;
		StickForward = 0.f;
		StickTurn = ApplyDeadZone(AX);
		NavDir = FIntPoint::ZeroValue;
		NavHeld = 0.f;
		bNavFired = false;
		return;
	}
	StickForward = 0.f;
	StickTurn = 0.f;
	LastStickY = 0.f;

	// Nawigacja po kaflach: kierunek musi być przytrzymany chwilę (filtr drżenia),
	// potem powtarza się powoli. Strzałki na klawiaturze działają od razu.
	FIntPoint Dir = FIntPoint::ZeroValue;
	if (FMath::Abs(AX) >= DeadZone || FMath::Abs(AY) >= DeadZone)
	{
		if (FMath::Abs(AX) >= FMath::Abs(AY))
		{
			Dir.X = AX > 0.f ? 1 : -1;
		}
		else
		{
			Dir.Y = AY > 0.f ? 1 : -1;
		}
	}

	const bool bKeyEdge = AnyJustPressed(KeysLeft) || AnyJustPressed(KeysRight) || AnyJustPressed(KeysUp) || AnyJustPressed(KeysDown);

	if (Dir != NavDir)
	{
		NavDir = Dir;
		NavHeld = 0.f;
		bNavFired = false;
		if (Dir != FIntPoint::ZeroValue && bKeyEdge)
		{
			Count();
			UILogic->HandleNavigate(Dir.X, Dir.Y);
			bNavFired = true;
		}
		return;
	}

	if (Dir == FIntPoint::ZeroValue)
	{
		return;
	}

	NavHeld += DeltaSeconds;
	if ((!bNavFired && NavHeld >= HoldTime) || (bNavFired && NavHeld >= RepeatTime))
	{
		Count();
		UILogic->HandleNavigate(Dir.X, Dir.Y);
		bNavFired = true;
		NavHeld = 0.f;
	}
}

void AMCCharacter::OnVoice(FName Command, const FString& Text)
{
	if (UILogic)
	{
		UILogic->HandleVoice(Command, Text);
	}
}

void AMCCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateDesktopTools(DeltaSeconds);
	PollInput(DeltaSeconds);
	UpdateGlide(DeltaSeconds);
	UpdateView(DeltaSeconds);
	FollowCommandsCard(DeltaSeconds, false);
	UpdateMovement(DeltaSeconds);
}

// ---------------------------------------------------------------------------
// Przejścia (scena, obrazy w muzeum)
// ---------------------------------------------------------------------------

void AMCCharacter::TeleportToSpot(const FMCSpot& Spot)
{
	StopAllMovement();
	bGliding = false;
	StandUp();
	SetActorLocationAndRotation(Spot.Location, FRotator(0.f, Spot.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
}

void AMCCharacter::GlideToSpot(const FMCSpot& Spot, float Seconds)
{
	StopAllMovement();
	StandUp();
	bGliding = true;
	GlideTime = 0.f;
	GlideDuration = FMath::Max(0.2f, Seconds);
	GlideFrom = GetActorLocation();
	GlideTo = Spot.Location;
	GlideTo.Z = GlideFrom.Z;
	GlideYawFrom = static_cast<float>(GetActorRotation().Yaw);
	GlideYawTo = GlideYawFrom + static_cast<float>(FRotator::NormalizeAxis(Spot.Yaw - GlideYawFrom));
}

void AMCCharacter::UpdateGlide(float DeltaSeconds)
{
	if (!bGliding)
	{
		return;
	}
	GlideTime += DeltaSeconds;
	const float Alpha = FMath::Clamp(GlideTime / GlideDuration, 0.f, 1.f);
	const float Eased = FMath::SmoothStep(0.f, 1.f, Alpha); // łagodny start i koniec ruchu
	SetActorLocationAndRotation(FMath::Lerp(GlideFrom, GlideTo, static_cast<double>(Eased)),
		FRotator(0.f, FMath::Lerp(GlideYawFrom, GlideYawTo, Eased), 0.f));
	if (Alpha >= 1.f)
	{
		bGliding = false;
		if (bSitAfterGlide)
		{
			bSitAfterGlide = false;
			bSeated = true;
		}
	}
}

// ---------------------------------------------------------------------------
// Test na komputerze: wirtualny joystick i rozglądanie się myszą
// ---------------------------------------------------------------------------

void AMCCharacter::UpdateDesktopTools(float DeltaSeconds)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}

	if (!bPadCreated && FMCConfig::Get().Bool(TEXT("ustawienia.wirtualny_joystick"), true))
	{
		bPadCreated = true;
		VirtualPad = CreateWidget<UMCVirtualPadWidget>(PC, UMCVirtualPadWidget::StaticClass());
		if (VirtualPad)
		{
			VirtualPad->SetOwnerCharacter(this);
			VirtualPad->AddToViewport(10);
			FInputModeGameAndUI Mode;
			Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
			Mode.SetHideCursorDuringCapture(false);
			PC->SetInputMode(Mode);
			PC->bShowMouseCursor = true;
		}
	}

	if (!CaregiverPanel && FMCConfig::Get().Bool(TEXT("ustawienia.panel_opiekuna"), true))
	{
		CaregiverPanel = CreateWidget<UMCCaregiverPanelWidget>(PC, UMCCaregiverPanelWidget::StaticClass());
		if (CaregiverPanel)
		{
			CaregiverPanel->SetOwnerCharacter(this);
			CaregiverPanel->AddToViewport(9);
		}
	}
	if (CaregiverPanel)
	{
		if (AnyJustPressed(KeysCaregiver))
		{
			const bool bShown = CaregiverPanel->GetVisibility() != ESlateVisibility::Collapsed;
			CaregiverPanel->SetVisibility(bShown ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
		}
		CaregiverTimer += DeltaSeconds;
		if (CaregiverTimer >= 0.2f)
		{
			CaregiverPanel->Refresh(CaregiverTimer);
			CaregiverTimer = 0.f;
		}
	}

	if (VirtualPad && UILogic)
	{
		const TCHAR* VoiceKey = TEXT("glos_wlacz");
		if (Session)
		{
			switch (Session->GetVoiceState())
			{
			case EMCVoiceState::Starting:  VoiceKey = TEXT("glos_start"); break;
			case EMCVoiceState::Listening: VoiceKey = TEXT("glos_pauza"); break;
			case EMCVoiceState::Paused:    VoiceKey = TEXT("glos_wznow"); break;
			default: break;
			}
		}
		const FText VoiceLabel = FText::FromString(FMCConfig::Get().Str(FString(TEXT("teksty.pad.")) + VoiceKey, VoiceKey));
		VirtualPad->UpdateState(UILogic->IsWalkMode(), IsAutoWalking(), VoiceLabel);
	}

	// Prawy przycisk myszy + ruch = obrót "głowy" (tylko bez gogli, w goglach robi to gogle).
	const bool bStereo = GEngine && GEngine->IsStereoscopic3D();
	const bool bLooking = !bStereo && PC->IsInputKeyDown(EKeys::RightMouseButton);

	// Promień wskazywania: w goglach z kontrolera (Quest), bez gogli z kursora myszy.
	if (AnyJustPressed(KeysLeftHand))  { bLeftHandActive = true; }
	if (AnyJustPressed(KeysRightHand)) { bLeftHandActive = false; }
	USceneComponent* Hand = bStereo ? GetTrackedHand() : nullptr;
	const bool bController = Hand != nullptr || (!bStereo && FMCConfig::Get().Bool(TEXT("ustawienia.wirtualny_kontroler"), true));
	FVector RayOrigin = FVector::ZeroVector;
	FVector RayDir = FVector::ForwardVector;
	bool bHasRay = false;
	if (Hand)
	{
		RayOrigin = Hand->GetComponentLocation();
		RayDir = Hand->GetForwardVector();
		bHasRay = true;
	}
	else if (!bStereo)
	{
		bHasRay = PC->DeprojectMousePositionToWorld(RayOrigin, RayDir);
	}
	FVector Target = RayOrigin + RayDir * 600.f;
	bool bOnPanel = false;
	int32 Hovered = INDEX_NONE;

	if (bHasRay && Panel && UILogic && UIPanel && UIPanel->IsVisible())
	{
		const FVector PlanePoint = UIPanel->GetComponentLocation();
		const FVector PlaneNormal = UIPanel->GetForwardVector();
		const double Denominator = FVector::DotProduct(RayDir, PlaneNormal);
		if (FMath::Abs(Denominator) > 1.0e-4)
		{
			const double Distance = FVector::DotProduct(PlanePoint - RayOrigin, PlaneNormal) / Denominator;
			if (Distance > 0.0)
			{
				const FVector Hit = RayOrigin + RayDir * Distance;
				FVector2D LocalPixel;
				UIPanel->GetLocalHitLocation(Hit, LocalPixel);
				const FVector2D Draw = UIPanel->GetDrawSize();
				if (LocalPixel.X >= 0.0 && LocalPixel.Y >= 0.0 && LocalPixel.X <= Draw.X && LocalPixel.Y <= Draw.Y)
				{
					Hovered = Panel->HitTestTile(LocalPixel);
					bOnPanel = Hovered != INDEX_NONE || Panel->IsPanelPixel(LocalPixel);
					if (bOnPanel)
					{
						Target = Hit;
					}
				}
			}
		}
	}

	const bool bClick = !bStereo && PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	if (bClick || (Hand && (AnyJustPressed(KeysLeftHand) || AnyJustPressed(KeysRightHand))))
	{
		TriggerFlash = 0.18f; // spust na modelu kontrolera błyska przy kliknięciu
	}
	if (!bLooking && UILogic)
	{
		if (Hovered != INDEX_NONE && Hovered != LastHoverTile)
		{
			UILogic->HoverTile(Hovered);
		}
		if (Hovered != INDEX_NONE && bClick)
		{
			UILogic->ClickTile(Hovered);
		}
	}
	LastHoverTile = Hovered;

	if (bController && !CtrlRoot)
	{
		CreateVirtualController();
		PC->CurrentMouseCursor = EMouseCursor::Crosshairs;
	}
	if (CtrlRoot)
	{
		UpdateVirtualController(bController && bHasRay, Target, bOnPanel, Hovered != INDEX_NONE, DeltaSeconds, Hand);
	}

	if (!bStereo && bLooking)
	{
		float DX = 0.f;
		float DY = 0.f;
		PC->GetInputMouseDelta(DX, DY);
		bLookAnim = false; // mysz przejmuje spojrzenie od komendy głosowej
		LookTarget = FRotator::ZeroRotator;
		DesktopLook.Yaw += DX * 0.3f;
		DesktopLook.Pitch = FMath::Clamp(static_cast<float>(DesktopLook.Pitch) + DY * 0.3f, -75.f, 75.f);
		Camera->SetRelativeRotation(DesktopLook);
	}
}

UMaterialInstanceDynamic* AMCCharacter::MakeColor(const FLinearColor& Color)
{
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Base, this);
	Material->SetVectorParameterValue(TEXT("Color"), Color);
	return Material;
}

void AMCCharacter::CreateVirtualController()
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Cube || !Cylinder || !Sphere || !Camera)
	{
		return;
	}

	MatLaser = MakeColor(FLinearColor(0.1f, 0.85f, 1.f));
	MatLaserActive = MakeColor(MCStyle::Gold());
	MatTrigger = MakeColor(FLinearColor(0.25f, 0.25f, 0.28f));
	MatTriggerPressed = MakeColor(MCStyle::Gold());
	UMaterialInstanceDynamic* MatBody = MakeColor(FLinearColor(0.06f, 0.06f, 0.07f));
	UMaterialInstanceDynamic* MatRing = MakeColor(FLinearColor(0.55f, 0.56f, 0.6f));

	// "Prawa ręka": kontroler trochę z przodu, z prawej i poniżej oczu.
	CtrlRoot = NewObject<USceneComponent>(this, TEXT("VirtualControllerRoot"));
	CtrlRoot->SetupAttachment(Camera);
	CtrlRoot->SetRelativeLocation(FVector(38.f, 17.f, -21.f));
	CtrlRoot->RegisterComponent();

	auto Part = [this](UStaticMesh* PartMesh, UMaterialInterface* Material, const FVector& Location, const FRotator& Rotation, const FVector& SizeCm) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this);
		Comp->SetStaticMesh(PartMesh);
		Comp->SetMaterial(0, Material);
		Comp->SetupAttachment(CtrlRoot);
		Comp->SetRelativeTransform(FTransform(Rotation, Location, SizeCm / 100.f));
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetCastShadow(false);
		Comp->RegisterComponent();
		return Comp;
	};

	// Oś X = kierunek wskazywania. Uchwyt pochylony w dół jak w kontrolerach Quest.
	Part(Cube, MatBody, FVector(-4.f, 0.f, -5.f), FRotator(-30.f, 0.f, 0.f), FVector(4.5f, 3.6f, 11.f));
	Part(Sphere, MatRing, FVector(0.5f, 0.f, 0.5f), FRotator(0.f, 0.f, 0.f), FVector(8.f, 7.f, 3.f));
	Part(Cube, MatBody, FVector(0.5f, 0.f, 0.3f), FRotator::ZeroRotator, FVector(5.f, 4.f, 3.f));
	Part(Sphere, MatRing, FVector(-1.f, 0.f, 2.1f), FRotator::ZeroRotator, FVector(1.6f, 1.6f, 0.8f)); // gałka
	CtrlTrigger = Part(Cube, MatTrigger, FVector(1.5f, 0.f, -2.2f), FRotator(-20.f, 0.f, 0.f), FVector(1.6f, 1.8f, 2.6f)); // spust
	Part(Cylinder, MatLaser, FVector(4.6f, 0.f, 0.3f), FRotator(-90.f, 0.f, 0.f), FVector(1.f, 1.f, 1.5f)); // końcówka
	CtrlLaser = Part(Cylinder, MatLaser, FVector(55.f, 0.f, 0.3f), FRotator(-90.f, 0.f, 0.f), FVector(0.35f, 0.35f, 100.f));
	CtrlDot = Part(Sphere, MatLaserActive, FVector(100.f, 0.f, 0.f), FRotator::ZeroRotator, FVector(1.8f, 1.8f, 1.8f));
	CtrlDot->SetUsingAbsoluteLocation(true);
}

void AMCCharacter::UpdateVirtualController(bool bVisible, const FVector& Target, bool bOnPanel, bool bOnTile, float DeltaSeconds, USceneComponent* Hand)
{
	CtrlRoot->SetVisibility(bVisible, true);
	if (!bVisible || !CtrlLaser || !CtrlDot)
	{
		return;
	}

	if (Hand)
	{
		// Gogle: model kontrolera siedzi na prawdziwym kontrolerze (pozycja z OpenXR).
		if (CtrlRoot->GetAttachParent() != Hand)
		{
			CtrlRoot->AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		}
	}
	else
	{
		// Bez gogli: "prawa ręka" przy kamerze, obrócona w stronę kursora.
		if (CtrlRoot->GetAttachParent() != Camera.Get())
		{
			CtrlRoot->AttachToComponent(Camera.Get(), FAttachmentTransformRules::KeepRelativeTransform);
			CtrlRoot->SetRelativeLocation(FVector(38.f, 17.f, -21.f));
		}
		CtrlRoot->SetWorldRotation((Target - CtrlRoot->GetComponentLocation()).Rotation());
	}

	const FVector HandPos = CtrlRoot->GetComponentLocation();
	const float Length = FMath::Max(1.f, static_cast<float>(FVector::Distance(HandPos, Target)) - 5.f);
	CtrlLaser->SetRelativeLocation(FVector(5.f + Length * 0.5f, 0.f, 0.3f));
	CtrlLaser->SetRelativeScale3D(FVector(0.0035f, 0.0035f, Length / 100.f));
	CtrlLaser->SetMaterial(0, bOnTile ? MatLaserActive.Get() : MatLaser.Get());

	CtrlDot->SetWorldLocation(Target);
	CtrlDot->SetVisibility(bOnPanel);

	TriggerFlash = FMath::Max(0.f, TriggerFlash - DeltaSeconds);
	if (CtrlTrigger)
	{
		CtrlTrigger->SetMaterial(0, TriggerFlash > 0.f ? MatTriggerPressed.Get() : MatTrigger.Get());
	}
}

void AMCCharacter::PadTurn(int32 Direction, bool bPressed)
{
	if (!UILogic)
	{
		return;
	}
	if (UILogic->IsWalkMode())
	{
		if (bPressed)
		{
			PadTurnDir = Direction;
		}
		else if (PadTurnDir == Direction)
		{
			PadTurnDir = 0;
		}
		return;
	}
	if (bPressed)
	{
		if (Session) { Session->CountCommand(false); }
		UILogic->HandleNavigate(Direction, 0);
	}
}

void AMCCharacter::PadVertical(int32 Direction)
{
	if (!UILogic)
	{
		return;
	}
	if (Session) { Session->CountCommand(false); }
	if (UILogic->IsWalkMode())
	{
		if (Direction > 0 && AutoWalkDir == 0)
		{
			StartWalk(1);
			UILogic->NotifyWalk(true);
		}
		else if (Direction < 0 && AutoWalkDir != 0)
		{
			AutoWalkDir = 0;
			UILogic->NotifyWalk(false);
		}
		return;
	}
	UILogic->HandleNavigate(0, Direction);
}

void AMCCharacter::PadAction(EMCPadAction Action)
{
	if (!UILogic)
	{
		return;
	}
	if (Session) { Session->CountCommand(false); }
	switch (Action)
	{
	case EMCPadAction::Ok:        UILogic->HandleConfirm(); break;
	case EMCPadAction::Back:      UILogic->HandleBack(); break;
	case EMCPadAction::Help:      UILogic->HandleHelpButton(); break;
	case EMCPadAction::Walk:      UILogic->ToggleWalk(); break;
	case EMCPadAction::Voice:     UILogic->HandleVoiceToggle(); break;
	case EMCPadAction::Calibrate: UILogic->HandleCalibrateButton(); break;
	}
}

// ---------------------------------------------------------------------------
// Dźwięki
// ---------------------------------------------------------------------------

void AMCCharacter::PlayChime(EMCChime Kind)
{
	const FMCConfig& Cfg = FMCConfig::Get();
	if (!Cfg.Bool(TEXT("ustawienia.dzwieki_potwierdzen"), true))
	{
		return;
	}

	// Krótki, miękki dźwięk generowany w kodzie (bez assetów audio).
	struct FNote { float Frequency; float Duration; };
	TArray<FNote> Notes;
	switch (Kind)
	{
	case EMCChime::Focus: Notes = { { 880.f, 0.06f } }; break;
	case EMCChime::Ok:    Notes = { { 659.25f, 0.09f }, { 987.77f, 0.16f } }; break;
	case EMCChime::Error: Notes = { { 392.f, 0.12f }, { 311.13f, 0.20f } }; break;
	}

	const int32 SampleRate = 22050;
	TArray<int16> Pcm;
	float Total = 0.f;
	for (const FNote& Note : Notes)
	{
		const int32 Count = FMath::RoundToInt(Note.Duration * SampleRate);
		for (int32 I = 0; I < Count; ++I)
		{
			const float TimeSec = static_cast<float>(I) / SampleRate;
			const float Attack = FMath::Clamp(TimeSec / 0.008f, 0.f, 1.f);
			const float Decay = FMath::Exp(-TimeSec * 18.f);
			const float Sample = FMath::Sin(2.f * UE_PI * Note.Frequency * TimeSec) * Attack * Decay;
			Pcm.Add(static_cast<int16>(Sample * 0.35f * 32767.f));
		}
		Total += Note.Duration;
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
	Wave->SetSampleRate(SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Total;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));

	const float Volume = static_cast<float>(Cfg.Num(TEXT("ustawienia.glosnosc_dzwiekow"), 0.6));
	if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, Wave, Volume))
	{
		// Dźwięk proceduralny po skończeniu danych gra ciszę, więc zatrzymujemy go sami.
		TWeakObjectPtr<UAudioComponent> WeakAudio = Audio;
		FTimerHandle StopTimer;
		GetWorldTimerManager().SetTimer(StopTimer, FTimerDelegate::CreateLambda([WeakAudio]()
		{
			if (WeakAudio.IsValid())
			{
				WeakAudio->Stop();
			}
		}), Total + 0.15f, false);
	}
}

void AMCCharacter::SetAmbientSound(bool bOn)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const float VolumeLevel = bOn ? 1.f : 0.f;

	// Zwykłe aktory "Ambient Sound" postawione w scenie...
	for (TActorIterator<AAmbientSound> It(World); It; ++It)
	{
		if (UAudioComponent* Audio = It->GetAudioComponent())
		{
			Audio->AdjustVolume(1.0f, VolumeLevel);
		}
	}

	// ...oraz dowolne aktory z tagiem MC_Otoczenie (np. ptaki, strumień w lesie kolegi).
	TArray<AActor*> Tagged;
	UGameplayStatics::GetAllActorsWithTag(this, FName(TEXT("MC_Otoczenie")), Tagged);
	for (AActor* Actor : Tagged)
	{
		TInlineComponentArray<UAudioComponent*> AudioComponents(Actor);
		for (UAudioComponent* Audio : AudioComponents)
		{
			Audio->AdjustVolume(1.0f, VolumeLevel);
		}
	}
}
