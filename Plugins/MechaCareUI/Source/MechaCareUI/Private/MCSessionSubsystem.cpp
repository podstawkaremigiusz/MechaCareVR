#include "MCSessionSubsystem.h"

#include "AudioDevice.h"
#include "Common/UdpSocketBuilder.h"
#include "Common/UdpSocketReceiver.h"
#include "Containers/Queue.h"
#include "Engine/Engine.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Interfaces/IPv4/IPv4Address.h"
#include "Interfaces/IPv4/IPv4Endpoint.h"
#include "Interfaces/IPluginManager.h"
#include "IPAddress.h"
#include "MCConfig.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Sockets.h"
#include "SocketSubsystem.h"

// ---------------------------------------------------------------------------
// Połączenie z usługą głosową (Glos/mechacare_glos.py) przez UDP na localhost.
// Odbiór działa w osobnym wątku, wiadomości trafiają do kolejki i są
// przetwarzane w wątku gry.
// ---------------------------------------------------------------------------

struct FMCVoiceLink
{
	FSocket* RxSocket = nullptr;
	FUdpSocketReceiver* Receiver = nullptr;
	FSocket* TxSocket = nullptr;
	TSharedPtr<FInternetAddr> TxAddr;
	TQueue<FString, EQueueMode::Mpsc> Inbox;

	~FMCVoiceLink() { Stop(); }

	bool Start(int32 RxPort, int32 TxPort)
	{
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (!Sockets)
		{
			return false;
		}

		const FIPv4Endpoint Endpoint(FIPv4Address::InternalLoopback, static_cast<uint16>(RxPort));
		RxSocket = FUdpSocketBuilder(TEXT("MechaCareVoiceRx"))
			.AsNonBlocking()
			.AsReusable()
			.BoundToEndpoint(Endpoint)
			.WithReceiveBufferSize(64 * 1024)
			.Build();

		if (!RxSocket)
		{
			UE_LOG(LogMechaCare, Warning, TEXT("Nie mozna otworzyc portu UDP %d dla uslugi glosowej."), RxPort);
			return false;
		}

		Receiver = new FUdpSocketReceiver(RxSocket, FTimespan::FromMilliseconds(50), TEXT("MechaCareVoiceRx"));
		Receiver->OnDataReceived().BindRaw(this, &FMCVoiceLink::OnData);
		Receiver->Start();

		TxSocket = FUdpSocketBuilder(TEXT("MechaCareVoiceTx")).AsReusable().WithSendBufferSize(64 * 1024).Build();
		TxAddr = Sockets->CreateInternetAddr();
		TxAddr->SetIp(FIPv4Address::InternalLoopback.Value);
		TxAddr->SetPort(TxPort);

		UE_LOG(LogMechaCare, Log, TEXT("Usluga glosowa: nasluch na 127.0.0.1:%d, lektor na :%d"), RxPort, TxPort);
		return true;
	}

	void Stop()
	{
		if (Receiver)
		{
			Receiver->Stop();
			delete Receiver;
			Receiver = nullptr;
		}
		ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		if (RxSocket)
		{
			RxSocket->Close();
			if (Sockets) { Sockets->DestroySocket(RxSocket); }
			RxSocket = nullptr;
		}
		if (TxSocket)
		{
			TxSocket->Close();
			if (Sockets) { Sockets->DestroySocket(TxSocket); }
			TxSocket = nullptr;
		}
	}

	void OnData(const FArrayReaderPtr& Data, const FIPv4Endpoint& /*From*/)
	{
		if (!Data.IsValid() || Data->Num() == 0)
		{
			return;
		}
		const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Data->GetData()), Data->Num());
		Inbox.Enqueue(FString(Converted.Length(), Converted.Get()));
	}

	void Send(const FString& Json)
	{
		if (!TxSocket || !TxAddr.IsValid())
		{
			return;
		}
		const FTCHARToUTF8 Utf8(*Json);
		int32 Sent = 0;
		TxSocket->SendTo(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), Sent, *TxAddr);
	}
};

namespace
{
	FString ToJson(const TSharedRef<FJsonObject>& Obj, bool bPretty)
	{
		FString Out;
		if (bPretty)
		{
			const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
			FJsonSerializer::Serialize(Obj, Writer);
		}
		else
		{
			const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
				TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
			FJsonSerializer::Serialize(Obj, Writer);
		}
		return Out;
	}
}

// ---------------------------------------------------------------------------

void UMCSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Każde uruchomienie gry (także w edytorze) czyta plik od nowa.
	FMCConfig::Get().Reload();
	const FMCConfig& Cfg = FMCConfig::Get();

	LimitMinutes = static_cast<float>(Cfg.Num(TEXT("ustawienia.limit_sesji_min"), 20.0));
	Volume = static_cast<float>(Cfg.Num(TEXT("ustawienia.glosnosc_startowa"), 0.8));

	VoiceLink = MakeShared<FMCVoiceLink>();
	const int32 RxPort = static_cast<int32>(Cfg.Num(TEXT("ustawienia.port_komend"), 7777));
	const int32 TxPort = static_cast<int32>(Cfg.Num(TEXT("ustawienia.port_lektora"), 7778));
	if (!VoiceLink->Start(RxPort, TxPort))
	{
		VoiceLink.Reset();
	}

	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UMCSessionSubsystem::TickVoice), 0.02f);

	if (Cfg.Bool(TEXT("ustawienia.glos_przy_starcie"), false))
	{
		LaunchVoiceService();
	}

	StartNewSession();
}

void UMCSessionSubsystem::Deinitialize()
{
	if (bSessionActive)
	{
		EndSession(TEXT("zamkniecie_aplikacji"));
	}
	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	StopVoiceService();
	VoiceLink.Reset();
	Super::Deinitialize();
}

// --- Sesja -----------------------------------------------------------------

void UMCSessionSubsystem::StartNewSession()
{
	bSessionActive = true;
	bBreakReminderShown = false;
	SessionStartTime = FDateTime::Now();
	SessionStartSeconds = FPlatformTime::Seconds();
	LimitMinutes = static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.limit_sesji_min"), 20.0));
	VoiceCommandCount = 0;
	JoystickCommandCount = 0;
	ExerciseCorrect = 0;
	bHelpPending = false;
	Events.Reset();
	ExerciseResults.Reset();
	RecentLines.Reset();
	LogEvent(TEXT("start"), FString());
}

void UMCSessionSubsystem::EndSession(const FString& Reason)
{
	if (!bSessionActive)
	{
		return;
	}
	LogEvent(TEXT("koniec"), Reason);
	SaveSessionLog();
	bSessionActive = false;
	OnSessionEnded.Broadcast(Reason);
}

float UMCSessionSubsystem::GetSessionMinutes() const
{
	if (!bSessionActive)
	{
		return 0.f;
	}
	return static_cast<float>((FPlatformTime::Seconds() - SessionStartSeconds) / 60.0);
}

void UMCSessionSubsystem::ExtendLimit(float Minutes)
{
	LimitMinutes = FMath::Max(LimitMinutes, GetSessionMinutes()) + Minutes;
	bBreakReminderShown = false;
	LogEvent(TEXT("przedluzenie"), FString::SanitizeFloat(Minutes));
}

void UMCSessionSubsystem::CallCaregiver(const FString& Source)
{
	LogEvent(TEXT("wezwanie_opiekuna"), Source);
	UE_LOG(LogMechaCare, Warning, TEXT("WEZWANIE OPIEKUNA (zrodlo: %s)"), *Source);
	bHelpPending = true;
	HelpTime = FDateTime::Now();
	OnCaregiverCalled.Broadcast(Source);
}

void UMCSessionSubsystem::AcknowledgeHelp()
{
	if (bHelpPending)
	{
		bHelpPending = false;
		LogEvent(TEXT("opiekun_potwierdzil"), FString());
	}
}

void UMCSessionSubsystem::LogEvent(const FString& Type, const FString& Value)
{
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetStringField(TEXT("czas"), FDateTime::Now().ToIso8601());
	Obj->SetNumberField(TEXT("minuta"), GetSessionMinutes());
	Obj->SetStringField(TEXT("typ"), Type);
	if (!Value.IsEmpty())
	{
		Obj->SetStringField(TEXT("wartosc"), Value);
	}
	Events.Add(MakeShared<FJsonValueObject>(Obj));

	// Czytelna linia dla panelu opiekuna (najnowsze na górze, najwyżej 8).
	const FString Label = FMCConfig::Get().Str(TEXT("teksty.opiekun.zdarzenia.") + Type, Type);
	RecentLines.Insert(FDateTime::Now().ToString(TEXT("%H:%M:%S")) + TEXT("  ") + Label + (Value.IsEmpty() ? FString() : TEXT(": ") + Value), 0);
	if (RecentLines.Num() > 8)
	{
		RecentLines.SetNum(8);
	}
}

void UMCSessionSubsystem::LogExercise(const FString& Type, const FString& Question, const FString& Answer, bool bCorrect, float Seconds)
{
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetStringField(TEXT("czas"), FDateTime::Now().ToIso8601());
	Obj->SetStringField(TEXT("typ"), Type);
	Obj->SetStringField(TEXT("pytanie"), Question);
	Obj->SetStringField(TEXT("odpowiedz"), Answer);
	Obj->SetBoolField(TEXT("poprawna"), bCorrect);
	Obj->SetNumberField(TEXT("czas_odpowiedzi_s"), Seconds);
	ExerciseResults.Add(MakeShared<FJsonValueObject>(Obj));
	ExerciseCorrect += bCorrect ? 1 : 0;
	LogEvent(TEXT("cwiczenie"), bCorrect ? TEXT("dobrze") : TEXT("do poprawy"));
}

void UMCSessionSubsystem::CountCommand(bool bVoice)
{
	if (bVoice)
	{
		++VoiceCommandCount;
	}
	else
	{
		++JoystickCommandCount;
	}
}

void UMCSessionSubsystem::SaveSessionLog()
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("pseudonim"), FMCConfig::Get().Str(TEXT("profil.pseudonim"), TEXT("uzytkownik")));
	Root->SetStringField(TEXT("poczatek"), SessionStartTime.ToIso8601());
	Root->SetStringField(TEXT("koniec"), FDateTime::Now().ToIso8601());
	Root->SetNumberField(TEXT("czas_min"), GetSessionMinutes());
	Root->SetNumberField(TEXT("komendy_glosowe"), VoiceCommandCount);
	Root->SetNumberField(TEXT("komendy_joystick"), JoystickCommandCount);
	Root->SetArrayField(TEXT("zdarzenia"), Events);
	Root->SetArrayField(TEXT("cwiczenia"), ExerciseResults);

	const FString Dir = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("MechaCare"), TEXT("Sesje"));
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString File = FPaths::Combine(Dir, FString::Printf(TEXT("sesja_%s.json"), *SessionStartTime.ToString(TEXT("%Y%m%d_%H%M%S"))));
	if (FFileHelper::SaveStringToFile(ToJson(Root, true), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogMechaCare, Log, TEXT("Zapisano dziennik sesji: %s"), *File);
	}
}

// --- Ustawienia ------------------------------------------------------------

void UMCSessionSubsystem::SetVolume(float InVolume)
{
	Volume = FMath::Clamp(InVolume, 0.f, 1.f);
	ApplyVolume();
	OnVolumeChanged.Broadcast(Volume);
}

void UMCSessionSubsystem::ApplyVolume()
{
	if (!GEngine)
	{
		return;
	}
	FAudioDeviceHandle Device = GEngine->GetMainAudioDevice();
	if (Device.IsValid())
	{
#if ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION < 1
		Device->SetTransientMasterVolume(Volume);
#else
		Device->SetTransientPrimaryVolume(Volume);
#endif
	}
}

void UMCSessionSubsystem::SetMicrophoneOn(bool bOn)
{
	bMicOn = bOn;
	LogEvent(TEXT("mikrofon"), bOn ? TEXT("wl") : TEXT("wyl"));
	OnMicrophoneChanged.Broadcast(bMicOn);
}

// --- Głos ------------------------------------------------------------------

bool UMCSessionSubsystem::IsVoiceOnline() const
{
	return VoiceLink.IsValid() && (FPlatformTime::Seconds() - LastHeartbeat) < 6.0;
}

EMCVoiceState UMCSessionSubsystem::GetVoiceState() const
{
	if (IsVoiceOnline())
	{
		return bSidecarListening ? EMCVoiceState::Listening : EMCVoiceState::Paused;
	}
	if (VoiceProcess.IsValid() && FPlatformTime::Seconds() - VoiceLaunchTime < 25.0)
	{
		return EMCVoiceState::Starting;
	}
	return EMCVoiceState::Off;
}

FString UMCSessionSubsystem::ToggleVoice()
{
	if (IsVoiceOnline())
	{
		bWantListening = !bSidecarListening;
		SendListening();
		bSidecarListening = bWantListening; // od razu na ekranie, potwierdzi następny sygnał usługi
		LogEvent(TEXT("glos"), bWantListening ? TEXT("wznowiony") : TEXT("wstrzymany"));
		return bWantListening ? TEXT("ui.glos_wlaczony") : TEXT("ui.glos_wstrzymany_toast");
	}
	if (GetVoiceState() == EMCVoiceState::Starting)
	{
		return TEXT("ui.glos_uruchamiam");
	}
	bWantListening = true;
	return LaunchVoiceService();
}

FString UMCSessionSubsystem::LaunchVoiceService()
{
	if (!VoiceLink.IsValid())
	{
		return TEXT("ui.glos_brak_portu");
	}

	TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("MechaCareUI"));
	if (!Plugin.IsValid())
	{
		return TEXT("ui.glos_brak_pythona");
	}
	const FString VoiceDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(Plugin->GetBaseDir(), TEXT("Glos")));
	const FString Script = FPaths::Combine(VoiceDir, TEXT("mechacare_glos.py"));
	const FString ModelName = FMCConfig::Get().Str(TEXT("ustawienia.model_glosu"), TEXT("vosk-model-small-pl-0.22"));
	const FString Model = FPaths::Combine(VoiceDir, ModelName);
	if (!FPaths::DirectoryExists(Model))
	{
		UE_LOG(LogMechaCare, Warning, TEXT("Brak modelu mowy: %s"), *Model);
		return TEXT("ui.glos_brak_modelu");
	}

	const int32 RxPort = static_cast<int32>(FMCConfig::Get().Num(TEXT("ustawienia.port_komend"), 7777));
	const int32 TxPort = static_cast<int32>(FMCConfig::Get().Num(TEXT("ustawienia.port_lektora"), 7778));
	const FString ScriptArgs = FString::Printf(TEXT("-u \"%s\" --model \"%s\" --port %d --port-lektora %d"), *Script, *Model, RxPort, TxPort);

	// Kolejno: Python wskazany w pliku, launcher "py", zwykłe "python".
	TArray<TPair<FString, FString>> Candidates;
	const FString Custom = FMCConfig::Get().Str(TEXT("ustawienia.python"));
	if (!Custom.IsEmpty())
	{
		Candidates.Add({ Custom, ScriptArgs });
	}
	Candidates.Add({ TEXT("py"), TEXT("-3 ") + ScriptArgs });
	Candidates.Add({ TEXT("python"), ScriptArgs });

	for (const TPair<FString, FString>& Candidate : Candidates)
	{
		// Okno konsoli usługi startuje zminimalizowane - widać w nim, co rozpoznała.
		FProcHandle Handle = FPlatformProcess::CreateProc(*Candidate.Key, *Candidate.Value, true, true, false, nullptr, 0, *VoiceDir, nullptr);
		if (Handle.IsValid())
		{
			VoiceProcess = Handle;
			VoiceLaunchTime = FPlatformTime::Seconds();
			LogEvent(TEXT("glos"), TEXT("uruchomiony"));
			UE_LOG(LogMechaCare, Log, TEXT("Uruchomiono usluge glosowa: %s %s"), *Candidate.Key, *Candidate.Value);
			return TEXT("ui.glos_uruchamiam");
		}
	}
	return TEXT("ui.glos_brak_pythona");
}

void UMCSessionSubsystem::StopVoiceService()
{
	if (VoiceProcess.IsValid())
	{
		if (FPlatformProcess::IsProcRunning(VoiceProcess))
		{
			FPlatformProcess::TerminateProc(VoiceProcess, true);
		}
		FPlatformProcess::CloseProc(VoiceProcess);
	}
}

void UMCSessionSubsystem::SendListening()
{
	if (!VoiceLink.IsValid())
	{
		return;
	}
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetStringField(TEXT("typ"), TEXT("sluchaj"));
	Obj->SetBoolField(TEXT("wartosc"), bWantListening);
	VoiceLink->Send(ToJson(Obj, false));
}

void UMCSessionSubsystem::Speak(const FString& Text)
{
	if (!VoiceLink.IsValid() || Text.IsEmpty() || !FMCConfig::Get().Bool(TEXT("ustawienia.lektor"), true))
	{
		return;
	}
	TSharedRef<FJsonObject> Obj = MakeShared<FJsonObject>();
	Obj->SetStringField(TEXT("typ"), TEXT("powiedz"));
	Obj->SetStringField(TEXT("tekst"), Text);
	VoiceLink->Send(ToJson(Obj, false));
}

bool UMCSessionSubsystem::TickVoice(float DeltaTime)
{
	if (VoiceLink.IsValid())
	{
		FString Message;
		while (VoiceLink->Inbox.Dequeue(Message))
		{
			HandleVoiceMessage(Message);
		}
	}

	// Uruchomiona usługa nie odezwała się (np. brak bibliotek albo zły Python).
	if (VoiceProcess.IsValid() && !IsVoiceOnline())
	{
		const double Since = FPlatformTime::Seconds() - VoiceLaunchTime;
		const bool bDied = !FPlatformProcess::IsProcRunning(VoiceProcess);
		if ((bDied && Since > 1.0) || Since > 25.0)
		{
			StopVoiceService();
			VoiceProcess.Reset();
			OnVoiceCommandNative.Broadcast(FName(TEXT("blad_uslugi")), TEXT("nie_odpowiada"));
		}
	}
	return true;
}

void UMCSessionSubsystem::HandleVoiceMessage(const FString& Message)
{
	TSharedPtr<FJsonObject> Obj;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Message);
	if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
	{
		UE_LOG(LogMechaCare, Warning, TEXT("Niepoprawna wiadomosc z uslugi glosowej: %s"), *Message);
		return;
	}

	LastHeartbeat = FPlatformTime::Seconds();

	const FString Type = FMCConfig::ObjStr(Obj, TEXT("typ"));
	const FString Text = FMCConfig::ObjStr(Obj, TEXT("tekst"));

	if (Type == TEXT("status"))
	{
		const FString State = FMCConfig::ObjStr(Obj, TEXT("stan"));
		bSidecarSpeaking = State == TEXT("mowie");
		const bool bNowListening = State != TEXT("wstrzymany");
		// Pierwszy sygnał po uruchomieniu: usługa ma słuchać tak, jak chce użytkownik.
		if (bNowListening != bWantListening)
		{
			SendListening();
		}
		bSidecarListening = bNowListening;
		if (VoiceProcess.IsValid())
		{
			VoiceLaunchTime = FPlatformTime::Seconds();
		}
		return;
	}
	if (Type == TEXT("blad"))
	{
		OnVoiceCommandNative.Broadcast(FName(TEXT("blad_uslugi")), Text);
		return;
	}

	FName Command = NAME_None;
	if (Type == TEXT("komenda"))
	{
		Command = FName(*FMCConfig::ObjStr(Obj, TEXT("komenda")));
	}
	else if (Type == TEXT("nieznane"))
	{
		Command = FName(TEXT("nieznane"));
	}
	else if (Type != TEXT("tekst"))
	{
		return;
	}

	UE_LOG(LogMechaCare, Log, TEXT("Glos: komenda=%s tekst=\"%s\""), *Command.ToString(), *Text);
	OnVoiceCommandNative.Broadcast(Command, Text);
	OnVoiceCommand.Broadcast(Command, Text);
}
