#include "MCInterfaceComponent.h"

#include "Engine/GameInstance.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Kismet/GameplayStatics.h"
#include "MCCharacter.h"
#include "MCConfig.h"
#include "MCPanelWidget.h"
#include "MCImages.h"
#include "MCScenery.h"
#include "MCSessionSubsystem.h"
#include "Misc/PackageName.h"

// ---------------------------------------------------------------------------
// Identyfikatory ekranów i komend. Komendy muszą być zgodne z kluczami
// w Glos/komendy_pl.json (usługa głosowa wysyła identyfikator, nie tekst).
// ---------------------------------------------------------------------------

namespace MCScr
{
	static const FName Menu(TEXT("menu"));
	static const FName SceneChoice(TEXT("wybor_sceny"));
	static const FName Trip(TEXT("wycieczka"));
	static const FName TripMenu(TEXT("wycieczka_menu"));
	static const FName ExerciseOffer(TEXT("cwiczenie_propozycja"));
	static const FName Exercise(TEXT("cwiczenie"));
	static const FName ExerciseResult(TEXT("cwiczenie_wynik"));
	static const FName Lounge(TEXT("poczekalnia"));
	static const FName Museum(TEXT("muzeum"));
	static const FName Help(TEXT("pomoc"));
	static const FName Break(TEXT("przerwa"));
	static const FName End(TEXT("koniec"));
	static const FName Welcome(TEXT("powitanie"));
	static const FName Breath(TEXT("oddech"));
	static const FName BreathDone(TEXT("oddech_koniec"));
	static const FName Guide(TEXT("instrukcja"));
}

namespace MCCmd
{
	static const FName StopSesja(TEXT("stop_sesja"));
	static const FName Pomoc(TEXT("pomoc"));
	static const FName Menu(TEXT("menu"));
	static const FName Wroc(TEXT("wroc"));
	static const FName Ok(TEXT("ok"));
	static const FName Nie(TEXT("nie"));
	static const FName WPrawo(TEXT("w_prawo"));
	static const FName WLewo(TEXT("w_lewo"));
	static const FName UstawWidok(TEXT("ustaw_widok"));
	static const FName Glosniej(TEXT("glosniej"));
	static const FName Ciszej(TEXT("ciszej"));
	static const FName Wycieczka(TEXT("wycieczka"));
	static const FName Rozmowa(TEXT("rozmowa"));
	static const FName Muzeum(TEXT("muzeum"));
	static const FName Idz(TEXT("idz"));
	static const FName Stop(TEXT("stop"));
	static const FName SkrecWLewo(TEXT("skrec_w_lewo"));
	static const FName SkrecWPrawo(TEXT("skrec_w_prawo"));
	static const FName RozejrzyjSie(TEXT("rozejrzyj_sie"));
	static const FName Zawroc(TEXT("zawroc"));
	static const FName Wolniej(TEXT("wolniej"));
	static const FName Szybciej(TEXT("szybciej"));
	static const FName CofnijSie(TEXT("cofnij_sie"));
	static const FName Pauza(TEXT("pauza"));
	static const FName Dalej(TEXT("dalej"));
	static const FName Dzwiek(TEXT("dzwiek"));
	static const FName Cwiczenie(TEXT("cwiczenie"));
	static const FName CzytajOpis(TEXT("czytaj_opis"));
	static const FName Przybliz(TEXT("przybliz"));
	static const FName Oddal(TEXT("oddal"));
	static const FName Nastepny(TEXT("nastepny"));
	static const FName Poprzedni(TEXT("poprzedni"));
	static const FName Mikrofon(TEXT("mikrofon"));
	static const FName ZakonczRozmowe(TEXT("zakoncz_rozmowe"));
	static const FName Podpowiedz(TEXT("podpowiedz"));
	static const FName Nieznane(TEXT("nieznane"));
	static const FName BladUslugi(TEXT("blad_uslugi"));
	static const FName Oddech(TEXT("oddech"));
	static const FName Przewodnik(TEXT("przewodnik"));
	static const FName Instrukcja(TEXT("instrukcja"));
	static const FName NaSciezke(TEXT("na_sciezke"));
	static const FName Usiadz(TEXT("usiadz"));
	static const FName Wstan(TEXT("wstan"));
	static const FName IdzWLewo(TEXT("idz_w_lewo"));
	static const FName IdzWPrawo(TEXT("idz_w_prawo"));
	static const FName SpojrzWLewo(TEXT("spojrz_w_lewo"));
	static const FName SpojrzWPrawo(TEXT("spojrz_w_prawo"));
	static const FName SpojrzWGore(TEXT("spojrz_w_gore"));
	static const FName SpojrzWDol(TEXT("spojrz_w_dol"));
	static const FName SpojrzZaSiebie(TEXT("spojrz_za_siebie"));
	static const FName PatrzProsto(TEXT("patrz_prosto"));
	static const FName KtoraGodzina(TEXT("ktora_godzina"));
	static const FName GdzieJestem(TEXT("gdzie_jestem"));
}

namespace
{
	FString MCStr(const FString& Key)
	{
		return FMCConfig::Get().Str(TEXT("teksty.") + Key, TEXT("[") + Key + TEXT("]"));
	}

	FText MCText(const FString& Key)
	{
		return FText::FromString(MCStr(Key));
	}

	FText MCFmt(const FString& Key, const TMap<FString, FString>& Args)
	{
		return FText::FromString(FMCConfig::Format(MCStr(Key), Args));
	}

	FMCTileDef MakeTileDef(const TCHAR* Id, const FText& Title, const FText& Subtitle = FText::GetEmpty(),
		EMCTileStyle Style = EMCTileStyle::Normal, const TArray<FName>& Voice = TArray<FName>(), bool bFullRow = false)
	{
		FMCTileDef Tile;
		Tile.Id = FName(Id);
		Tile.Title = Title;
		Tile.Subtitle = Subtitle;
		Tile.Style = Style;
		Tile.VoiceCommands = Voice;
		Tile.bFullRow = bFullRow;
		return Tile;
	}

	double MCNow()
	{
		return FPlatformTime::Seconds();
	}
}

UMCInterfaceComponent::UMCInterfaceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

// ---------------------------------------------------------------------------
// Start
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::Init(AMCCharacter* InOwner, UMCPanelWidget* InPanel)
{
	OwnerCharacter = InOwner;
	Panel = InPanel;
	if (UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		Session = GI->GetSubsystem<UMCSessionSubsystem>();
	}

	LoadContent();

	if (!Panel || !Session)
	{
		UE_LOG(LogMechaCare, Error, TEXT("MechaCare: brak panelu lub podsystemu sesji - interfejs nie wystartuje."));
		return;
	}

	LastVoiceState = Session->GetVoiceState();

	// Sceny testowe tylko na mapie-szablonie (pusta podłoga), nigdy na prawdziwej mapie lasu.
	const FMCConfig& Cfg = FMCConfig::Get();
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	// Edytor otwiera mapę-szablon jako "Untitled_1", więc porównujemy początek nazwy.
	bSceneryEnabled = false;
	if (Cfg.Bool(TEXT("ustawienia.sceny_testowe"), true))
	{
		for (const FString& Prefix : Cfg.StrArray(TEXT("ustawienia.mapy_dla_scen_testowych")))
		{
			if (!Prefix.IsEmpty() && LevelName.StartsWith(Prefix))
			{
				bSceneryEnabled = true;
				break;
			}
		}
	}
	UE_LOG(LogMechaCare, Log, TEXT("Mapa: %s, sceny testowe: %s"), *LevelName, bSceneryEnabled ? TEXT("tak") : TEXT("nie"));
	if (OwnerCharacter)
	{
		// Miejsce startu na mapie - "wróć na ścieżkę" na mapach bez opisanych ścieżek.
		HomeLocation = OwnerCharacter->GetActorLocation();
		HomeYaw = static_cast<float>(OwnerCharacter->GetActorRotation().Yaw);
	}
	if (bSceneryEnabled)
	{
		for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
		{
			It->SetActorHiddenInGame(true);
			It->SetActorEnableCollision(false);
		}
	}

	if (!Session->IsSessionActive())
	{
		EndScreenTime = MCNow();
		GoTo(MCScr::End);
		return;
	}

	// Po przejściu do innego poziomu (np. las kolegi) od razu pokazujemy tryb wycieczki.
	if (Session->PendingScreen == MCScr::Trip && Scenes.IsValidIndex(Session->PendingSceneIndex))
	{
		SceneIndex = Session->PendingSceneIndex;
		Session->PendingScreen = NAME_None;
		Session->PendingSceneIndex = INDEX_NONE;
		TripStartTime = MCNow();
		bExerciseOffered = false;
		GoTo(MCScr::Trip);
		return;
	}

	EnsureWorld(FName(TEXT("start")));
	GoTo(Cfg.Bool(TEXT("ustawienia.ekran_powitania"), true) ? MCScr::Welcome : MCScr::Menu);
}

// ---------------------------------------------------------------------------
// Sceny testowe
// ---------------------------------------------------------------------------

bool UMCInterfaceComponent::IsWorld(const TCHAR* WorldId) const
{
	return bSceneryEnabled && Scenery && Scenery->GetSceneId() == FName(WorldId);
}

bool UMCInterfaceComponent::EnsureWorld(FName WorldId)
{
	if (!bSceneryEnabled || !GetWorld())
	{
		return false;
	}
	if (Scenery && Scenery->GetSceneId() == WorldId)
	{
		return true;
	}
	if (Scenery)
	{
		Scenery->Destroy();
		Scenery = nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Scenery = GetWorld()->SpawnActor<AMCScenery>(AMCScenery::StaticClass(), FTransform::Identity, Params);
	if (!Scenery)
	{
		return false;
	}
	const FMCSpot Spot = Scenery->Build(WorldId);
	if (OwnerCharacter)
	{
		OwnerCharacter->TeleportToSpot(Spot);
		OwnerCharacter->SetAmbientSound(Session ? Session->bAmbientOn : true);
	}
	if (Session)
	{
		Session->LogEvent(TEXT("scena_testowa"), WorldId.ToString());
	}
	return true;
}

void UMCInterfaceComponent::MoveToExhibit(bool bGlide)
{
	if (!IsWorld(TEXT("muzeum")) || !OwnerCharacter || Scenery->GetPaintingCount() == 0)
	{
		return;
	}
	const FMCSpot Spot = Scenery->GetPaintingSpot(MuseumIndex % Scenery->GetPaintingCount(), bMuseumZoom);
	if (bGlide)
	{
		OwnerCharacter->GlideToSpot(Spot, static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.przejscie_muzeum_s"), 3.0)));
	}
	else
	{
		OwnerCharacter->TeleportToSpot(Spot);
	}
}

void UMCInterfaceComponent::LoadContent()
{
	const FMCConfig& Cfg = FMCConfig::Get();

	Scenes.Reset();
	for (const TSharedPtr<FJsonObject>& Obj : Cfg.ObjArray(TEXT("sceny")))
	{
		FMCSceneInfo Scene;
		Scene.Id = FMCConfig::ObjStr(Obj, TEXT("id"));
		Scene.Name = FMCConfig::ObjStr(Obj, TEXT("nazwa"), Scene.Id);
		Scene.Description = FMCConfig::ObjStr(Obj, TEXT("opis"));
		Scene.Map = FMCConfig::ObjStr(Obj, TEXT("mapa"));
		if (!Scene.Id.IsEmpty() && Scenes.Num() < 3) // FR-11: najwyżej 3 sceny + "Wróć"
		{
			Scenes.Add(Scene);
		}
	}

	Exhibits.Reset();
	for (const TSharedPtr<FJsonObject>& Obj : Cfg.ObjArray(TEXT("muzeum.eksponaty")))
	{
		FMCExhibitInfo Exhibit;
		Exhibit.Title = FMCConfig::ObjStr(Obj, TEXT("tytul"));
		Exhibit.Author = FMCConfig::ObjStr(Obj, TEXT("autor"));
		Exhibit.Year = FMCConfig::ObjStr(Obj, TEXT("rok"));
		Exhibit.Description = FMCConfig::ObjStr(Obj, TEXT("opis"));
		Exhibit.Texture = FMCConfig::ObjStr(Obj, TEXT("plik"), FMCConfig::ObjStr(Obj, TEXT("tekstura")));
		Exhibits.Add(Exhibit);
	}

	Exercises.Reset();
	for (const TSharedPtr<FJsonObject>& Obj : Cfg.ObjArray(TEXT("cwiczenia")))
	{
		FMCExerciseInfo Exercise;
		Exercise.Type = FMCConfig::ObjStr(Obj, TEXT("typ"), TEXT("uwaga"));
		Exercise.Place = FMCConfig::ObjStr(Obj, TEXT("miejsce"), TEXT("spacer"));
		Exercise.Question = FMCConfig::ObjStr(Obj, TEXT("pytanie"));
		Exercise.Correct = static_cast<int32>(FMCConfig::ObjNum(Obj, TEXT("poprawna"), 0.0));

		const TArray<TSharedPtr<FJsonValue>>* Answers = nullptr;
		if (Obj->TryGetArrayField(TEXT("odpowiedzi"), Answers) && Answers)
		{
			for (const TSharedPtr<FJsonValue>& Value : *Answers)
			{
				FMCAnswerInfo Answer;
				const TSharedPtr<FJsonObject>* AnswerObj = nullptr;
				if (Value->TryGetString(Answer.Text))
				{
					Answer.Phrases.Add(Answer.Text);
				}
				else if (Value->TryGetObject(AnswerObj) && AnswerObj)
				{
					Answer.Text = FMCConfig::ObjStr(*AnswerObj, TEXT("tekst"));
					Answer.Phrases = FMCConfig::ObjStrArray(*AnswerObj, TEXT("glos"));
					Answer.Phrases.Add(Answer.Text);
				}
				if (!Answer.Text.IsEmpty() && Exercise.Answers.Num() < 4)
				{
					Exercise.Answers.Add(Answer);
				}
			}
		}
		if (!Exercise.Question.IsEmpty() && Exercise.Answers.Num() >= 2)
		{
			Exercise.Correct = FMath::Clamp(Exercise.Correct, 0, Exercise.Answers.Num() - 1);
			Exercises.Add(Exercise);
		}
	}

	LoungeTips = Cfg.StrArray(TEXT("poczekalnia.podpowiedzi"));
	if (LoungePartner.IsEmpty())
	{
		LoungePartner = Cfg.Str(TEXT("poczekalnia.rozmowca"));
	}
	if (LoungeTopic.IsEmpty())
	{
		LoungeTopic = Cfg.Str(TEXT("poczekalnia.temat"));
	}
}

// ---------------------------------------------------------------------------
// Opisy ekranów
// ---------------------------------------------------------------------------

FText UMCInterfaceComponent::TripStatusText() const
{
	FString Status = FMCConfig::Format(MCStr(TEXT("ui.sesja")), {
		{ TEXT("min"), FString::FromInt(Session ? FMath::FloorToInt(Session->GetSessionMinutes()) : 0) },
		{ TEXT("limit"), FString::FromInt(Session ? FMath::RoundToInt(Session->GetLimitMinutes()) : 20) } });

	if (OwnerCharacter && OwnerCharacter->ShowsBedAngle())
	{
		Status += MCStr(TEXT("ui.separator")) + FMCConfig::Format(MCStr(TEXT("ui.kat_lozka")), {
			{ TEXT("kat"), FString::FromInt(FMath::RoundToInt(OwnerCharacter->GetBedAngleDeg())) } });
	}
	return FText::FromString(Status);
}

FMCScreenDef UMCInterfaceComponent::BuildDef(FName Id) const
{
	const FMCConfig& Cfg = FMCConfig::Get();
	FMCScreenDef D;
	D.Id = Id;

	const FMCSceneInfo* Scene = Scenes.IsValidIndex(SceneIndex) ? &Scenes[SceneIndex] : nullptr;
	const TMap<FString, FString> SceneArgs = {
		{ TEXT("nazwa"), Scene ? Scene->Name : FString() },
		{ TEXT("opis"), Scene ? Scene->Description : FString() } };

	if (Id == MCScr::Menu)
	{
		D.Layout = EMCLayout::Grid;
		D.Columns = 3;
		D.HeaderLeft = FText::FromString(Cfg.Str(TEXT("profil.powitanie")));
		D.HeaderRight = MCFmt(TEXT("ui.godzina"), { { TEXT("czas"), FDateTime::Now().ToString(TEXT("%H:%M")) } });
		D.Tiles.Add(MakeTileDef(TEXT("t_wycieczka"), MCText(TEXT("menu.wycieczka")), MCText(TEXT("menu.wycieczka_opis")), EMCTileStyle::Normal, { MCCmd::Wycieczka }));
		D.Tiles.Add(MakeTileDef(TEXT("t_rozmowa"), MCText(TEXT("menu.rozmowa")),
			FText::FromString(FMCConfig::Format(Cfg.Str(TEXT("poczekalnia.dostepnosc")), { { TEXT("rozmowca"), LoungePartner } })),
			EMCTileStyle::Normal, { MCCmd::Rozmowa }));
		D.Tiles.Add(MakeTileDef(TEXT("t_muzeum"), MCText(TEXT("menu.muzeum")), MCText(TEXT("menu.muzeum_opis")), EMCTileStyle::Normal, { MCCmd::Muzeum }));
		D.Tiles.Add(MakeTileDef(TEXT("t_oddech"), MCText(TEXT("menu.relaks")), MCText(TEXT("menu.relaks_opis")), EMCTileStyle::Normal, { MCCmd::Oddech }));
		D.Tiles.Add(MakeTileDef(TEXT("t_instrukcja"), MCText(TEXT("menu.instrukcja")), MCText(TEXT("menu.instrukcja_opis")), EMCTileStyle::Normal, { MCCmd::Instrukcja }));
		D.Tiles.Add(MakeTileDef(TEXT("t_pomoc"), MCText(TEXT("menu.pomoc")), MCText(TEXT("menu.pomoc_opis")), EMCTileStyle::Help));
		D.Hint = MCText(TEXT("menu.podpowiedz"));
	}
	else if (Id == MCScr::SceneChoice)
	{
		D.Layout = EMCLayout::Grid;
		D.Columns = 2;
		D.HeaderLeft = MCText(TEXT("sceny.naglowek"));
		D.HeaderRight = MCFmt(TEXT("ui.godzina"), { { TEXT("czas"), FDateTime::Now().ToString(TEXT("%H:%M")) } });
		for (int32 Index = 0; Index < Scenes.Num(); ++Index)
		{
			const FString TileId = FString::Printf(TEXT("scena_%d"), Index);
			D.Tiles.Add(MakeTileDef(*TileId, FText::FromString(Scenes[Index].Name.ToUpper()), FText::FromString(Scenes[Index].Description),
				EMCTileStyle::Normal, { FName(*Scenes[Index].Id) }));
		}
		D.Tiles.Add(MakeTileDef(TEXT("t_wroc"), MCText(TEXT("sceny.wroc")), MCText(TEXT("sceny.wroc_opis")), EMCTileStyle::Normal, { MCCmd::Wroc, MCCmd::Menu }));
		D.Hint = MCText(TEXT("sceny.podpowiedz"));
	}
	else if (Id == MCScr::Trip)
	{
		D.Layout = EMCLayout::Strip;
		D.HeaderLeft = MCFmt(TEXT("wycieczka.naglowek"), SceneArgs);
		D.HeaderRight = TripStatusText();
		D.Hint = MCText(TEXT("wycieczka.podpowiedz"));
	}
	else if (Id == MCScr::TripMenu)
	{
		D.Layout = EMCLayout::Row;
		D.HeaderLeft = MCFmt(TEXT("wycieczka.naglowek"), SceneArgs);
		D.HeaderRight = FText::FromString(MCStr(TEXT("ui.pauza")) + MCStr(TEXT("ui.separator")) + TripStatusText().ToString());
		const bool bAmbient = Session ? Session->bAmbientOn : true;
		D.Tiles.Add(MakeTileDef(TEXT("t_dalej"), MCText(TEXT("wycieczka.dalej")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Dalej }));
		D.Tiles.Add(MakeTileDef(TEXT("t_na_sciezke"), MCText(TEXT("wycieczka.na_sciezke")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::NaSciezke }));
		const bool bSeated = OwnerCharacter && OwnerCharacter->IsSeated();
		D.Tiles.Add(MakeTileDef(TEXT("t_lawka"), MCText(bSeated ? TEXT("wycieczka.wstan") : TEXT("wycieczka.usiadz")), FText::GetEmpty(), EMCTileStyle::Normal,
			{ bSeated ? MCCmd::Wstan : MCCmd::Usiadz }));
		D.Tiles.Add(MakeTileDef(TEXT("t_oddech"), MCText(TEXT("wycieczka.oddech")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Oddech }));
		D.Tiles.Add(MakeTileDef(TEXT("t_dzwiek"), MCText(TEXT("wycieczka.dzwiek")), MCText(bAmbient ? TEXT("wycieczka.dzwiek_wl") : TEXT("wycieczka.dzwiek_wyl")),
			bAmbient ? EMCTileStyle::Primary : EMCTileStyle::Normal, { MCCmd::Dzwiek }));
		D.Tiles.Add(MakeTileDef(TEXT("t_menu"), MCText(TEXT("wycieczka.menu")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Menu }));
		D.Tiles.Add(MakeTileDef(TEXT("t_pomoc"), MCText(TEXT("wycieczka.pomoc")), FText::GetEmpty(), EMCTileStyle::Help));
		D.Hint = MCText(TEXT("wycieczka.menu_podpowiedz"));
	}
	else if (Id == MCScr::ExerciseOffer)
	{
		D.Layout = EMCLayout::Message;
		D.Title = MCText(TEXT("cwiczenie.propozycja_tytul"));
		D.Body = MCText(TEXT("cwiczenie.propozycja_tresc"));
		D.Tiles.Add(MakeTileDef(TEXT("t_tak"), MCText(TEXT("cwiczenie.tak")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Ok }));
		D.Tiles.Add(MakeTileDef(TEXT("t_nie"), MCText(TEXT("cwiczenie.nie")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Nie, MCCmd::Wroc }));
		D.Hint = MCText(TEXT("cwiczenie.propozycja_podpowiedz"));
		D.HintRight = MCText(TEXT("ui.bez_limitu"));
	}
	else if (Id == MCScr::Exercise && Exercises.IsValidIndex(ExerciseIndex))
	{
		const FMCExerciseInfo& Ex = Exercises[ExerciseIndex];
		D.Layout = EMCLayout::Message;
		D.HeaderLeft = MCText(Ex.Type == TEXT("pamiec") ? TEXT("cwiczenie.naglowek_pamiec") : TEXT("cwiczenie.naglowek_uwaga"));
		D.Title = FText::FromString(Ex.Question);
		D.Body = MCText(TEXT("cwiczenie.tresc"));
		for (int32 Index = 0; Index < Ex.Answers.Num(); ++Index)
		{
			TArray<FName> Voice = { FName(*FString::Printf(TEXT("opcja_%d"), Index + 1)) };
			if (Ex.Answers[Index].Text.IsNumeric())
			{
				Voice.Add(FName(*FString::Printf(TEXT("liczba_%s"), *Ex.Answers[Index].Text)));
			}
			const FString TileId = FString::Printf(TEXT("odp_%d"), Index);
			FMCTileDef Tile = MakeTileDef(*TileId, FText::FromString(Ex.Answers[Index].Text), FText::GetEmpty(), EMCTileStyle::Normal, Voice);
			Tile.VoicePhrases = Ex.Answers[Index].Phrases;
			D.Tiles.Add(Tile);
		}
		D.Hint = MCText(TEXT("cwiczenie.podpowiedz"));
		D.HintRight = MCText(TEXT("ui.bez_limitu"));
	}
	else if (Id == MCScr::ExerciseResult && Exercises.IsValidIndex(ExerciseIndex))
	{
		const FMCExerciseInfo& Ex = Exercises[ExerciseIndex];
		D.Layout = EMCLayout::Message;
		D.Title = MCText(bLastAnswerCorrect ? TEXT("cwiczenie.brawo") : TEXT("cwiczenie.prawie"));
		D.Body = bLastAnswerCorrect ? MCText(TEXT("cwiczenie.brawo_tresc"))
			: MCFmt(TEXT("cwiczenie.prawie_tresc"), { { TEXT("odpowiedz"), Ex.Answers[Ex.Correct].Text } });
		D.Tiles.Add(MakeTileDef(TEXT("t_wynik_ok"),
			MCText(ExerciseReturnScreen == MCScr::Trip ? TEXT("cwiczenie.wroc_spacer") : TEXT("cwiczenie.dalej")),
			FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Ok, MCCmd::Dalej, MCCmd::Wroc }));
		D.Hint = MCText(TEXT("ui.podpowiedz_ok"));
	}
	else if (Id == MCScr::Lounge)
	{
		const bool bMic = Session ? Session->IsMicrophoneOn() : true;
		const FString Volume = FString::FromInt(FMath::RoundToInt((Session ? Session->GetVolume() : 0.8f) * 100.f));
		const FString Tip = LoungeTips.Num() > 0 ? LoungeTips[TipIndex % LoungeTips.Num()] : FString();

		D.Layout = IsWorld(TEXT("poczekalnia")) ? EMCLayout::Row : EMCLayout::MediaSide;
		D.HeaderLeft = MCFmt(TEXT("poczekalnia.naglowek"), { { TEXT("rozmowca"), LoungePartner } });
		D.HeaderRight = MCFmt(TEXT("poczekalnia.temat"), { { TEXT("temat"), LoungeTopic.ToUpper() } });
		D.MediaPlaceholder = MCFmt(TEXT("poczekalnia.awatar"), { { TEXT("rozmowca"), LoungePartner } });
		D.MediaCaption = MCText(TEXT("poczekalnia.podpis"));
		D.MediaTag = MCFmt(TEXT("poczekalnia.glosnosc"), { { TEXT("proc"), Volume } });
		D.Tiles.Add(MakeTileDef(TEXT("t_mikrofon"),
			MCText(bMic ? TEXT("poczekalnia.mikrofon_wl") : TEXT("poczekalnia.mikrofon_wyl")),
			MCText(bMic ? TEXT("poczekalnia.mikrofon_opis_wl") : TEXT("poczekalnia.mikrofon_opis_wyl")),
			bMic ? EMCTileStyle::Primary : EMCTileStyle::Normal, { MCCmd::Mikrofon }, true));
		D.Tiles.Add(MakeTileDef(TEXT("t_ciszej"), MCText(TEXT("poczekalnia.ciszej")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Ciszej }));
		D.Tiles.Add(MakeTileDef(TEXT("t_glosniej"), MCText(TEXT("poczekalnia.glosniej")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Glosniej }));
		D.Tiles.Add(MakeTileDef(TEXT("t_zakoncz_rozmowe"), MCText(TEXT("poczekalnia.zakoncz")), FText::GetEmpty(), EMCTileStyle::Help, { MCCmd::ZakonczRozmowe }, true));
		D.Hint = Tip.IsEmpty() ? FText::GetEmpty() : MCFmt(TEXT("poczekalnia.podpowiedz"), { { TEXT("pytanie"), Tip } });
		if (D.Layout == EMCLayout::Row)
		{
			D.HintRight = D.MediaTag; // głośność obok podpowiedzi, bo w pokoju nie ma pola obrazu
		}
	}
	else if (Id == MCScr::Museum)
	{
		const int32 Count = Exhibits.Num();
		const FMCExhibitInfo* Exhibit = Exhibits.IsValidIndex(MuseumIndex) ? &Exhibits[MuseumIndex] : nullptr;

		D.HeaderLeft = FText::FromString(Cfg.Str(TEXT("muzeum.nazwa")));
		FString Status = FMCConfig::Format(MCStr(TEXT("muzeum.status")), {
			{ TEXT("nr"), FString::FromInt(Count > 0 ? MuseumIndex + 1 : 0) }, { TEXT("ile"), FString::FromInt(Count) } });
		if (OwnerCharacter && OwnerCharacter->ShowsBedAngle())
		{
			Status += MCStr(TEXT("ui.separator")) + MCStr(TEXT("muzeum.tryb_lezacy"));
		}
		if (bTourActive)
		{
			Status += MCStr(TEXT("ui.separator")) + MCStr(TEXT("muzeum.przewodnik"));
		}
		D.HeaderRight = FText::FromString(Status);

		if (Exhibit)
		{
			D.MediaTexture = MCImages::Load(Exhibit->Texture);
			D.MediaPlaceholder = FText::FromString(Exhibit->Title + TEXT("\n\n") + MCStr(TEXT("muzeum.brak_obrazu")));
			D.MediaCaption = MCFmt(TEXT("muzeum.naglowek_obraz"), {
				{ TEXT("tytul"), Exhibit->Title }, { TEXT("autor"), Exhibit->Author }, { TEXT("rok"), Exhibit->Year } });
		}
		else
		{
			D.MediaPlaceholder = MCText(TEXT("muzeum.brak_eksponatow"));
		}
		D.MediaTag = MCText(TEXT("muzeum.napisy"));
		D.HintRight = MCText(TEXT("ui.bez_limitu"));

		if (IsWorld(TEXT("muzeum")))
		{
			// Obrazy wiszą w sali muzeum: panel to tylko rząd przycisków na dole widoku.
			D.Layout = EMCLayout::Row;
			if (Exhibit)
			{
				D.HeaderLeft = MCFmt(TEXT("muzeum.naglowek_obraz"), {
					{ TEXT("tytul"), Exhibit->Title }, { TEXT("autor"), Exhibit->Author }, { TEXT("rok"), Exhibit->Year } });
			}
			D.Tiles.Add(MakeTileDef(TEXT("t_przewodnik"), MCText(bTourActive ? TEXT("muzeum.przewodnik_stop") : TEXT("muzeum.przewodnik")), FText::GetEmpty(),
				bTourActive ? EMCTileStyle::Primary : EMCTileStyle::Normal, { MCCmd::Przewodnik }));
			D.Tiles.Add(MakeTileDef(TEXT("t_lektor"), MCText(TEXT("muzeum.lektor_krotko")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::CzytajOpis }));
			D.Tiles.Add(bMuseumZoom
				? MakeTileDef(TEXT("t_oddal"), MCText(TEXT("muzeum.oddal")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Oddal })
				: MakeTileDef(TEXT("t_przybliz"), MCText(TEXT("muzeum.przybliz")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Przybliz }));
			D.Tiles.Add(MakeTileDef(TEXT("t_nastepny"), MCText(TEXT("muzeum.nastepny")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Nastepny, MCCmd::Dalej }));
			D.Tiles.Add(MakeTileDef(TEXT("t_menu"), MCText(TEXT("muzeum.menu")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Menu }));
			D.Tiles.Add(MakeTileDef(TEXT("t_pomoc"), MCText(TEXT("muzeum.pomoc")), FText::GetEmpty(), EMCTileStyle::Help));
			D.Hint = MCText(TEXT("muzeum.podpowiedz"));
		}
		else if (bMuseumZoom)
		{
			D.Layout = EMCLayout::MediaFull;
			D.Tiles.Add(MakeTileDef(TEXT("t_oddal"), MCText(TEXT("muzeum.oddal")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Oddal, MCCmd::Wroc }));
			D.Tiles.Add(MakeTileDef(TEXT("t_lektor"), MCText(TEXT("muzeum.lektor_krotko")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::CzytajOpis }));
			D.Tiles.Add(MakeTileDef(TEXT("t_nastepny"), MCText(TEXT("muzeum.nastepny")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Nastepny, MCCmd::Dalej }));
			D.Hint = MCText(TEXT("muzeum.podpowiedz_zoom"));
		}
		else
		{
			D.Layout = EMCLayout::MediaSide;
			D.Tiles.Add(MakeTileDef(TEXT("t_przewodnik"), MCText(bTourActive ? TEXT("muzeum.przewodnik_stop") : TEXT("muzeum.przewodnik")), FText::GetEmpty(),
				bTourActive ? EMCTileStyle::Primary : EMCTileStyle::Normal, { MCCmd::Przewodnik }, true));
			D.Tiles.Add(MakeTileDef(TEXT("t_lektor"), MCText(TEXT("muzeum.lektor")), MCText(TEXT("muzeum.lektor_opis")), EMCTileStyle::Normal, { MCCmd::CzytajOpis }, true));
			D.Tiles.Add(MakeTileDef(TEXT("t_przybliz"), MCText(TEXT("muzeum.przybliz")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Przybliz }));
			D.Tiles.Add(MakeTileDef(TEXT("t_nastepny"), MCText(TEXT("muzeum.nastepny")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Nastepny, MCCmd::Dalej }));
			D.Tiles.Add(MakeTileDef(TEXT("t_menu"), MCText(TEXT("muzeum.menu")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Menu }));
			D.Tiles.Add(MakeTileDef(TEXT("t_pomoc"), MCText(TEXT("muzeum.pomoc")), FText::GetEmpty(), EMCTileStyle::Help));
			D.Hint = MCText(TEXT("muzeum.podpowiedz"));
		}
	}
	else if (Id == MCScr::Help)
	{
		D.Layout = EMCLayout::Message;
		D.Title = MCText(TEXT("pomoc.tytul"));
		D.Body = MCText(TEXT("pomoc.tresc"));
		D.Tiles.Add(MakeTileDef(TEXT("t_help_wroc"), MCText(TEXT("pomoc.wroc")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Ok, MCCmd::Wroc }));
		D.Hint = MCText(TEXT("pomoc.podpowiedz"));
	}
	else if (Id == MCScr::Break)
	{
		const FString Extra = FString::FromInt(FMath::RoundToInt(Cfg.Num(TEXT("ustawienia.przedluzenie_min"), 5.0)));
		D.Layout = EMCLayout::Message;
		D.Title = MCFmt(TEXT("przerwa.tytul"), { { TEXT("min"), FString::FromInt(Session ? FMath::FloorToInt(Session->GetSessionMinutes()) : 20) } });
		D.Body = MCText(TEXT("przerwa.tresc"));
		D.Tiles.Add(MakeTileDef(TEXT("t_zakoncz_sesje"), MCText(TEXT("przerwa.zakoncz")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Ok }));
		D.Tiles.Add(MakeTileDef(TEXT("t_jeszcze"), MCFmt(TEXT("przerwa.jeszcze"), { { TEXT("min"), Extra } }), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Dalej, MCCmd::Nie }));
		D.Hint = MCText(TEXT("przerwa.podpowiedz"));
	}
	else if (Id == MCScr::Welcome)
	{
		const FDateTime Now = FDateTime::Now();
		const TArray<FString> Days = Cfg.StrArray(TEXT("teksty.kalendarz.dni"));
		const TArray<FString> Months = Cfg.StrArray(TEXT("teksty.kalendarz.miesiace"));
		const int32 DayIndex = static_cast<int32>(Now.GetDayOfWeek());
		const FString DayName = Days.IsValidIndex(DayIndex) ? Days[DayIndex] : FString();
		const FString MonthName = Months.IsValidIndex(Now.GetMonth() - 1) ? Months[Now.GetMonth() - 1] : FString::FromInt(Now.GetMonth());
		D.Layout = EMCLayout::Message;
		D.Title = MCFmt(TEXT("powitanie.tytul"), { { TEXT("powitanie"), Cfg.Str(TEXT("profil.powitanie")) } });
		D.Body = MCFmt(TEXT("powitanie.tresc"), {
			{ TEXT("dzien"), DayName },
			{ TEXT("data"), FString::Printf(TEXT("%d %s %d"), Now.GetDay(), *MonthName, Now.GetYear()) },
			{ TEXT("czas"), Now.ToString(TEXT("%H:%M")) } });
		D.Tiles.Add(MakeTileDef(TEXT("t_start"), MCText(TEXT("powitanie.start")), FText::GetEmpty(), EMCTileStyle::Primary, { MCCmd::Ok, MCCmd::Dalej }));
		D.Hint = MCText(TEXT("powitanie.podpowiedz"));
	}
	else if (Id == MCScr::Guide)
	{
		const TArray<TSharedPtr<FJsonObject>> Pages = Cfg.ObjArray(TEXT("instrukcja.strony"));
		const int32 PageCount = FMath::Max(1, Pages.Num());
		const int32 PageIndex = FMath::Clamp(GuidePage, 0, PageCount - 1); // BuildDef jest const
		const TSharedPtr<FJsonObject> Page = Pages.IsValidIndex(PageIndex) ? Pages[PageIndex] : nullptr;

		D.Layout = EMCLayout::Guide;
		D.HeaderLeft = MCText(TEXT("instrukcja.naglowek"));
		D.HeaderRight = MCFmt(TEXT("instrukcja.strona"), { { TEXT("nr"), FString::FromInt(PageIndex + 1) }, { TEXT("z"), FString::FromInt(PageCount) } });
		D.Title = FText::FromString(FMCConfig::ObjStr(Page, TEXT("tytul")));
		const TArray<TSharedPtr<FJsonValue>>* Cards = nullptr;
		if (Page.IsValid() && Page->TryGetArrayField(TEXT("karty"), Cards) && Cards)
		{
			for (const TSharedPtr<FJsonValue>& Value : *Cards)
			{
				const TSharedPtr<FJsonObject> CardObj = Value.IsValid() ? Value->AsObject() : nullptr;
				FMCGuideCard Card;
				Card.Icon = FName(*FMCConfig::ObjStr(CardObj, TEXT("ikona")));
				Card.Title = FText::FromString(FMCConfig::ObjStr(CardObj, TEXT("tytul")));
				Card.Body = FText::FromString(FMCConfig::ObjStr(CardObj, TEXT("tekst")));
				D.GuideCards.Add(Card);
			}
		}
		if (PageIndex > 0)
		{
			D.Tiles.Add(MakeTileDef(TEXT("t_guide_wstecz"), MCText(TEXT("instrukcja.wstecz")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Poprzedni }));
		}
		const bool bLast = PageIndex >= PageCount - 1;
		D.Tiles.Add(MakeTileDef(bLast ? TEXT("t_guide_ok") : TEXT("t_guide_dalej"),
			MCText(bLast ? TEXT("instrukcja.rozumiem") : TEXT("instrukcja.dalej")), FText::GetEmpty(), EMCTileStyle::Primary,
			{ MCCmd::Ok, MCCmd::Dalej, MCCmd::Nastepny }));
		D.DefaultFocus = D.Tiles.Num() - 1;
		D.Hint = MCText(bLast ? TEXT("instrukcja.podpowiedz_koniec") : TEXT("instrukcja.podpowiedz"));
	}
	else if (Id == MCScr::Breath)
	{
		D.Layout = EMCLayout::Breath;
		D.HeaderLeft = MCText(TEXT("oddech.naglowek"));
		D.Title = MCText(TEXT("oddech.tytul"));
		D.Tiles.Add(MakeTileDef(TEXT("t_oddech_koniec"), MCText(TEXT("oddech.zakoncz")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Wroc, MCCmd::Stop, MCCmd::Nie }));
		D.Hint = MCText(TEXT("oddech.podpowiedz"));
		D.HintRight = MCText(TEXT("ui.bez_limitu"));
	}
	else if (Id == MCScr::BreathDone)
	{
		D.Layout = EMCLayout::Message;
		D.Title = MCText(TEXT("oddech.brawo"));
		D.Body = MCText(TEXT("oddech.brawo_tresc"));
		D.Tiles.Add(MakeTileDef(TEXT("t_oddech_dalej"), MCText(TEXT("cwiczenie.dalej")), FText::GetEmpty(), EMCTileStyle::Normal, { MCCmd::Ok, MCCmd::Dalej, MCCmd::Wroc }));
		D.Hint = MCText(TEXT("ui.podpowiedz_ok"));
	}
	else // koniec albo nieznany ekran
	{
		D.Id = MCScr::End;
		D.Layout = EMCLayout::Message;
		D.Title = MCText(TEXT("koniec.tytul"));
		D.Body = MCText(TEXT("koniec.tresc"));
		D.Hint = MCText(TEXT("koniec.podpowiedz"));
	}

	// Ikony na kaflach
	for (FMCTileDef& Tile : D.Tiles)
	{
		if (!Tile.Icon.IsNone())
		{
			continue;
		}
		const FString TileId = Tile.Id.ToString();
		if (TileId.StartsWith(TEXT("scena_")))
		{
			const int32 Index = FCString::Atoi(*TileId.RightChop(6));
			const FString SceneId = Scenes.IsValidIndex(Index) ? Scenes[Index].Id : FString();
			Tile.Icon = SceneId == TEXT("las") ? FName(TEXT("sosna")) : (SceneId == TEXT("park") || SceneId == TEXT("jezioro") ? FName(*SceneId) : FName(TEXT("drzewo")));
		}
		else if (TileId == TEXT("t_mikrofon"))
		{
			Tile.Icon = (Session && !Session->IsMicrophoneOn()) ? FName(TEXT("mikrofon_wyl")) : FName(TEXT("mikrofon"));
		}
		else
		{
			Tile.Icon = IconForTile(TileId);
		}
	}

	return D;
}

FName UMCInterfaceComponent::IconForTile(const FString& TileId)
{
	static const TMap<FString, FName> Icons = {
		{ TEXT("t_wycieczka"), FName(TEXT("drzewo")) },
		{ TEXT("t_rozmowa"), FName(TEXT("rozmowa")) },
		{ TEXT("t_muzeum"), FName(TEXT("obraz")) },
		{ TEXT("t_pomoc"), FName(TEXT("pomoc")) },
		{ TEXT("t_wroc"), FName(TEXT("wroc")) },
		{ TEXT("t_dalej"), FName(TEXT("spacer")) },
		{ TEXT("t_oddech"), FName(TEXT("oddech")) },
		{ TEXT("t_dzwiek"), FName(TEXT("dzwiek")) },
		{ TEXT("t_menu"), FName(TEXT("menu")) },
		{ TEXT("t_tak"), FName(TEXT("tak")) },
		{ TEXT("t_nie"), FName(TEXT("nie")) },
		{ TEXT("t_wynik_ok"), FName(TEXT("nastepny")) },
		{ TEXT("t_ciszej"), FName(TEXT("ciszej")) },
		{ TEXT("t_glosniej"), FName(TEXT("glosniej")) },
		{ TEXT("t_zakoncz_rozmowe"), FName(TEXT("zakoncz")) },
		{ TEXT("t_lektor"), FName(TEXT("lektor")) },
		{ TEXT("t_przewodnik"), FName(TEXT("spacer")) },
		{ TEXT("t_instrukcja"), FName(TEXT("instrukcja")) },
		{ TEXT("t_na_sciezke"), FName(TEXT("sciezka")) },
		{ TEXT("t_lawka"), FName(TEXT("lawka")) },
		{ TEXT("t_guide_wstecz"), FName(TEXT("wroc")) },
		{ TEXT("t_guide_dalej"), FName(TEXT("nastepny")) },
		{ TEXT("t_guide_ok"), FName(TEXT("tak")) },
		{ TEXT("t_przybliz"), FName(TEXT("przybliz")) },
		{ TEXT("t_oddal"), FName(TEXT("oddal")) },
		{ TEXT("t_nastepny"), FName(TEXT("nastepny")) },
		{ TEXT("t_help_wroc"), FName(TEXT("wroc")) },
		{ TEXT("t_zakoncz_sesje"), FName(TEXT("zakoncz")) },
		{ TEXT("t_jeszcze"), FName(TEXT("czas")) },
		{ TEXT("t_start"), FName(TEXT("slonce")) },
		{ TEXT("t_oddech_koniec"), FName(TEXT("zakoncz")) },
		{ TEXT("t_oddech_dalej"), FName(TEXT("nastepny")) },
	};
	if (const FName* Found = Icons.Find(TileId))
	{
		return *Found;
	}
	return NAME_None;
}

// ---------------------------------------------------------------------------
// Przełączanie ekranów
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::GoTo(FName Id, int32 FocusIndex)
{
	if (!Panel)
	{
		return;
	}

	// Ekran ćwiczenia bez ćwiczeń nie ma sensu: wracamy tam, skąd przyszliśmy.
	if ((Id == MCScr::Exercise || Id == MCScr::ExerciseResult) && !Exercises.IsValidIndex(ExerciseIndex))
	{
		Id = ExerciseReturnScreen.IsNone() ? MCScr::Menu : ExerciseReturnScreen;
	}

	if (Id != MCScr::Museum)
	{
		bTourActive = false;
	}
	if (Id != MCScr::Trip && OwnerCharacter && !(bTourActive && Id == MCScr::Museum))
	{
		OwnerCharacter->StopAllMovement();
	}

	const bool bChanged = Id != CurrentScreen;
	CurrentScreen = Id;
	CurrentDef = BuildDef(Id);
	CurrentScreen = CurrentDef.Id;

	const int32 TileCount = CurrentDef.Tiles.Num();
	const int32 Wanted = FocusIndex == INDEX_NONE ? CurrentDef.DefaultFocus : FocusIndex;
	Focus = TileCount > 0 ? FMath::Clamp(Wanted, 0, TileCount - 1) : 0;

	Panel->ShowScreen(CurrentDef, Focus);
	Panel->SetVoiceState(Session ? Session->GetVoiceState() : EMCVoiceState::Off);
	if (OwnerCharacter)
	{
		OwnerCharacter->PlacePanel(CurrentDef.Layout);
	}

	if (bChanged)
	{
		if (Session)
		{
			Session->LogEvent(TEXT("ekran"), CurrentScreen.ToString());
		}
		AnnounceScreen();
	}
}

void UMCInterfaceComponent::Refresh()
{
	GoTo(CurrentScreen, Focus);
}

void UMCInterfaceComponent::ShowScreen(FName ScreenId)
{
	GoTo(ScreenId);
}

void UMCInterfaceComponent::ShowToast(const FText& Text, bool bWarning)
{
	if (Panel)
	{
		Panel->ShowToast(Text, bWarning);
	}
}

void UMCInterfaceComponent::Announce(const FString& Text)
{
	if (Session && FMCConfig::Get().Bool(TEXT("ustawienia.lektor_komunikatow"), true))
	{
		Session->Speak(Text);
	}
}

void UMCInterfaceComponent::AnnounceScreen()
{
	const FString Template = FMCConfig::Get().Str(TEXT("teksty.lektor.") + CurrentScreen.ToString());
	if (!Template.IsEmpty())
	{
		const FMCSceneInfo* Scene = Scenes.IsValidIndex(SceneIndex) ? &Scenes[SceneIndex] : nullptr;
		Announce(FMCConfig::Format(Template, {
			{ TEXT("rozmowca"), LoungePartner },
			{ TEXT("nazwa"), Scene ? Scene->Name : FString() },
			{ TEXT("tytul"), Exhibits.IsValidIndex(MuseumIndex) ? Exhibits[MuseumIndex].Title : FString() } }));
	}
	else if (CurrentDef.Layout == EMCLayout::Message)
	{
		Announce(CurrentDef.Title.ToString() + TEXT(". ") + CurrentDef.Body.ToString());
	}
	else if (CurrentDef.Layout == EMCLayout::Guide)
	{
		// Lektor czyta całą stronę instrukcji - dla osób, którym trudno czytać.
		FString Speech = CurrentDef.Title.ToString();
		for (const FMCGuideCard& Card : CurrentDef.GuideCards)
		{
			Speech += TEXT(". ") + Card.Title.ToString() + TEXT(": ") + Card.Body.ToString().Replace(TEXT("\n"), TEXT(" "));
		}
		Announce(Speech);
	}
}

void UMCInterfaceComponent::UpdateHeader()
{
	if (!Panel)
	{
		return;
	}
	if (CurrentScreen == MCScr::Menu || CurrentScreen == MCScr::SceneChoice)
	{
		Panel->SetHeaderRight(MCFmt(TEXT("ui.godzina"), { { TEXT("czas"), FDateTime::Now().ToString(TEXT("%H:%M")) } }));
	}
	else if (CurrentScreen == MCScr::Trip)
	{
		Panel->SetHeaderRight(TripStatusText());
	}
	else if (CurrentScreen == MCScr::TripMenu)
	{
		Panel->SetHeaderRight(FText::FromString(MCStr(TEXT("ui.pauza")) + MCStr(TEXT("ui.separator")) + TripStatusText().ToString()));
	}

	const EMCVoiceState VoiceState = Session ? Session->GetVoiceState() : EMCVoiceState::Off;
	if (VoiceState != LastVoiceState)
	{
		const EMCVoiceState Previous = LastVoiceState;
		LastVoiceState = VoiceState;
		Panel->SetVoiceState(VoiceState);
		if (VoiceState == EMCVoiceState::Listening && (Previous == EMCVoiceState::Off || Previous == EMCVoiceState::Starting))
		{
			Panel->ShowToast(MCText(TEXT("ui.glos_polaczony")));
		}
		else if (VoiceState == EMCVoiceState::Off && Previous != EMCVoiceState::Starting)
		{
			Panel->ShowToast(MCText(TEXT("ui.glos_rozlaczony")), true);
		}
	}
}

void UMCInterfaceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Panel || !Session)
	{
		return;
	}

	Panel->TickPanel(DeltaTime);
	UpdateBreathing();
	UpdateTour();
	UpdateCommandsCard();

	HeaderTimer += DeltaTime;
	if (HeaderTimer < 1.f)
	{
		return;
	}
	HeaderTimer = 0.f;
	UpdateHeader();

	const bool bBlockingScreen = CurrentScreen == MCScr::Help || CurrentScreen == MCScr::End || CurrentScreen == MCScr::Break;

	// FR-42: przypomnienie o przerwie po upływie limitu sesji.
	if (Session->IsSessionActive() && !Session->bBreakReminderShown && !bBlockingScreen
		&& Session->GetSessionMinutes() >= Session->GetLimitMinutes())
	{
		Session->bBreakReminderShown = true;
		BreakReturnScreen = CurrentScreen;
		GoTo(MCScr::Break);
		return;
	}

	// FR-12: propozycja krótkiego ćwiczenia po kilku minutach spaceru.
	const double OfferAfter = FMCConfig::Get().Num(TEXT("ustawienia.cwiczenie_po_min"), 4.0) * 60.0;
	if (CurrentScreen == MCScr::Trip && !bExerciseOffered && Exercises.Num() > 0 && OfferAfter > 0.0
		&& MCNow() - TripStartTime >= OfferAfter)
	{
		bExerciseOffered = true;
		ExerciseReturnScreen = MCScr::Trip;
		GoTo(MCScr::ExerciseOffer);
	}
}

// ---------------------------------------------------------------------------
// Wejście: joystick
// ---------------------------------------------------------------------------

bool UMCInterfaceComponent::IsWalkMode() const
{
	return CurrentScreen == MCScr::Trip;
}

void UMCInterfaceComponent::HandleNavigate(int32 DX, int32 DY)
{
	if (IsWalkMode() || CurrentDef.Tiles.Num() == 0)
	{
		return;
	}
	int32 Step = DX;
	if (DY != 0)
	{
		// Góra/dół: w siatce o cały rząd, w innych układach jak lewo/prawo.
		const int32 RowStep = CurrentDef.Layout == EMCLayout::Grid ? FMath::Max(1, CurrentDef.Columns) : 1;
		Step = -DY * RowStep;
	}
	MoveFocus(Step);
}

void UMCInterfaceComponent::MoveFocus(int32 Step)
{
	const int32 Count = CurrentDef.Tiles.Num();
	if (Count == 0 || Step == 0 || !Panel)
	{
		return;
	}
	Focus = ((Focus + Step) % Count + Count) % Count;
	Panel->SetFocusIndex(Focus);
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Focus);
	}
	if (FMCConfig::Get().Bool(TEXT("ustawienia.czytaj_fokus"), true))
	{
		Announce(CurrentDef.Tiles[Focus].Title.ToString());
	}
}

void UMCInterfaceComponent::HandleConfirm()
{
	if (CurrentScreen == MCScr::End)
	{
		// Nowa sesja dopiero po chwili, żeby przypadkowe "ok" nie uruchomiło jej od razu.
		if (MCNow() - EndScreenTime > 5.0)
		{
			RestartSession();
		}
		return;
	}
	if (IsWalkMode())
	{
		if (OwnerCharacter) { OwnerCharacter->PlayChime(EMCChime::Ok); }
		GoTo(MCScr::TripMenu);
		return;
	}
	if (CurrentDef.Tiles.IsValidIndex(Focus))
	{
		if (OwnerCharacter) { OwnerCharacter->PlayChime(EMCChime::Ok); }
		const FMCTileDef Tile = CurrentDef.Tiles[Focus];
		ActivateTile(Tile);
	}
}

void UMCInterfaceComponent::HandleBack()
{
	if (CurrentScreen == MCScr::Trip)                { GoTo(MCScr::TripMenu); }
	else if (CurrentScreen == MCScr::TripMenu)       { GoTo(MCScr::Trip); }
	else if (CurrentScreen == MCScr::SceneChoice
		|| CurrentScreen == MCScr::Lounge)           { GoTo(MCScr::Menu); }
	else if (CurrentScreen == MCScr::Museum)
	{
		if (bMuseumZoom) { bMuseumZoom = false; GoTo(MCScr::Museum, 1); }
		else             { GoTo(MCScr::Menu); }
	}
	else if (CurrentScreen == MCScr::ExerciseOffer
		|| CurrentScreen == MCScr::Exercise
		|| CurrentScreen == MCScr::ExerciseResult)   { GoTo(ExerciseReturnScreen.IsNone() ? MCScr::Menu : ExerciseReturnScreen); }
	else if (CurrentScreen == MCScr::Help)           { GoTo(HelpReturnScreen.IsNone() ? MCScr::Menu : HelpReturnScreen); }
	else if (CurrentScreen == MCScr::Welcome)        { GoTo(MCScr::Menu); }
	else if (CurrentScreen == MCScr::Guide)
	{
		if (GuidePage > 0) { --GuidePage; GoTo(MCScr::Guide); }
		else               { GoTo(GuideReturnScreen.IsNone() ? MCScr::Menu : GuideReturnScreen); }
	}
	else if (CurrentScreen == MCScr::Breath
		|| CurrentScreen == MCScr::BreathDone)       { GoTo(BreathReturnScreen.IsNone() ? MCScr::Menu : BreathReturnScreen); }
	else if (CurrentScreen == MCScr::Break)
	{
		ActivateTile(MakeTileDef(TEXT("t_jeszcze"), FText::GetEmpty()));
	}
	// Menu główne i ekran końcowy: "wróć" nic nie robi.
}

void UMCInterfaceComponent::HandleHelpButton()
{
	CallHelp(TEXT("przycisk"));
}

void UMCInterfaceComponent::HandleCalibrateButton()
{
	if (!OwnerCharacter)
	{
		return;
	}
	OwnerCharacter->CalibrateView();
	OwnerCharacter->PlacePanel(CurrentDef.Layout);
	OwnerCharacter->PlayChime(EMCChime::Ok);
	ShowToast(MCText(TEXT("ui.widok_ustawiony")));
	if (Session)
	{
		Session->LogEvent(TEXT("kalibracja_widoku"), FString::FromInt(FMath::RoundToInt(OwnerCharacter->GetBedAngleDeg())));
	}
}

void UMCInterfaceComponent::HandleStopSessionButton()
{
	EndSession(TEXT("przycisk"));
}

void UMCInterfaceComponent::HoverTile(int32 Index)
{
	if (!Panel || !CurrentDef.Tiles.IsValidIndex(Index) || Index == Focus)
	{
		return;
	}
	Focus = Index;
	Panel->SetFocusIndex(Focus);
}

void UMCInterfaceComponent::ClickTile(int32 Index)
{
	if (!CurrentDef.Tiles.IsValidIndex(Index))
	{
		return;
	}
	HoverTile(Index);
	if (Session)
	{
		Session->CountCommand(false);
	}
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Ok);
	}
	const FMCTileDef Tile = CurrentDef.Tiles[Index];
	ActivateTile(Tile);
}

void UMCInterfaceComponent::NotifyWalk(bool bStarted)
{
	ShowToast(MCText(bStarted ? TEXT("ruch.spacer_start") : TEXT("ruch.stop")));
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Ok);
	}
}

void UMCInterfaceComponent::ToggleWalk()
{
	if (!OwnerCharacter)
	{
		return;
	}
	if (CurrentScreen == MCScr::TripMenu)
	{
		GoTo(MCScr::Trip);
	}
	if (!IsWalkMode())
	{
		ShowToast(MCText(TEXT("ruch.tylko_w_wycieczce")), true);
		return;
	}
	if (OwnerCharacter->IsAutoWalking())
	{
		OwnerCharacter->StartWalk(0);
		NotifyWalk(false);
	}
	else
	{
		OwnerCharacter->StartWalk(1);
		NotifyWalk(true);
	}
}

void UMCInterfaceComponent::HandleVoiceToggle()
{
	if (!Session)
	{
		return;
	}
	const FString Key = Session->ToggleVoice();
	const bool bProblem = Key.Contains(TEXT("brak"));
	ShowToast(MCText(Key), bProblem);
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(bProblem ? EMCChime::Error : EMCChime::Ok);
	}
	LastVoiceState = Session->GetVoiceState();
	if (Panel)
	{
		Panel->SetVoiceState(LastVoiceState);
	}
}

void UMCInterfaceComponent::NotifyBlocked()
{
	ShowToast(MCText(TEXT("ruch.przeszkoda")), true);
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Error);
	}
}

// ---------------------------------------------------------------------------
// Wejście: głos
// ---------------------------------------------------------------------------

bool UMCInterfaceComponent::TileMatchesVoice(const FMCTileDef& Tile, FName Command, const FString& NormalizedText) const
{
	if (!Command.IsNone() && Tile.VoiceCommands.Contains(Command))
	{
		return true;
	}
	if (NormalizedText.IsEmpty())
	{
		return false;
	}
	const FString Padded = TEXT(" ") + NormalizedText + TEXT(" ");
	for (const FString& Phrase : Tile.VoicePhrases)
	{
		const FString P = FMCConfig::Normalize(Phrase);
		if (!P.IsEmpty() && Padded.Contains(TEXT(" ") + P + TEXT(" ")))
		{
			return true;
		}
	}
	return false;
}

void UMCInterfaceComponent::Feedback(const FString& Text)
{
	if (Panel && !Text.IsEmpty())
	{
		Panel->ShowToast(MCFmt(TEXT("ui.rozpoznano"), { { TEXT("tekst"), Text } }));
	}
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Ok);
	}
}

void UMCInterfaceComponent::NotUnderstood()
{
	ShowToast(MCText(TEXT("ui.nie_rozumiem")), true);
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Error);
	}
}

void UMCInterfaceComponent::HandleVoice(FName Command, const FString& Text)
{
	if (!Panel || !Session)
	{
		return;
	}
	if (Command == MCCmd::BladUslugi)
	{
		ShowToast(Text == TEXT("nie_odpowiada") ? MCText(TEXT("ui.glos_nie_odpowiada")) : MCFmt(TEXT("ui.glos_blad"), { { TEXT("tekst"), Text } }), true);
		if (OwnerCharacter) { OwnerCharacter->PlayChime(EMCChime::Error); }
		return;
	}
	Session->CountCommand(true);

	if (Command == MCCmd::Nieznane)
	{
		NotUnderstood();
		return;
	}

	if (CurrentScreen == MCScr::End)
	{
		if (Command == MCCmd::Ok)
		{
			HandleConfirm();
		}
		return;
	}

	// Polecenia ważne zawsze, niezależnie od ekranu (FR-04, przycisk pomocy).
	if (Command == MCCmd::StopSesja)
	{
		EndSession(TEXT("glos"));
		return;
	}
	if (Command == MCCmd::Pomoc)
	{
		CallHelp(TEXT("glos"));
		return;
	}
	if (Command == MCCmd::UstawWidok)
	{
		HandleCalibrateButton();
		return;
	}
	if (Command == MCCmd::Oddech && CurrentScreen != MCScr::Breath && CurrentScreen != MCScr::Help)
	{
		Feedback(Text);
		StartBreathing();
		return;
	}

	if (Command == MCCmd::Instrukcja && CurrentScreen != MCScr::Guide)
	{
		Feedback(Text);
		OpenGuide();
		return;
	}

	// Ciało i spojrzenie ("usiądź na ławce", "spójrz w lewo", "idź w prawo"), godzina, miejsce.
	if (HandleBodyCommand(Command, Text))
	{
		return;
	}

	// Kafel, którego dotyczy komenda (np. "muzeum", "następny", odpowiedź w ćwiczeniu).
	const FString Normalized = FMCConfig::Normalize(Text);
	for (int32 Index = 0; Index < CurrentDef.Tiles.Num(); ++Index)
	{
		if (TileMatchesVoice(CurrentDef.Tiles[Index], Command, Normalized))
		{
			Focus = Index;
			Panel->SetFocusIndex(Index);
			Feedback(Text);
			const FMCTileDef Tile = CurrentDef.Tiles[Index];
			ActivateTile(Tile);
			return;
		}
	}

	if (HandleScreenCommand(Command, Text))
	{
		return;
	}

	// Polecenia ogólne
	if (Command == MCCmd::Ok)                                   { Feedback(Text); HandleConfirm(); }
	else if (Command == MCCmd::WPrawo || Command == MCCmd::Dalej) { MoveFocus(1); }
	else if (Command == MCCmd::WLewo)                           { MoveFocus(-1); }
	else if (Command == MCCmd::Wroc || Command == MCCmd::Nie)   { Feedback(Text); HandleBack(); }
	else if (Command == MCCmd::Menu)                            { Feedback(Text); GoTo(MCScr::Menu); }
	else if (Command == MCCmd::Glosniej)                        { Feedback(Text); ChangeVolume(0.1f); }
	else if (Command == MCCmd::Ciszej)                          { Feedback(Text); ChangeVolume(-0.1f); }
	else if (Command == MCCmd::Cwiczenie)                       { Feedback(Text); StartExercise(-1); }
	else                                                        { NotUnderstood(); }
}

void UMCInterfaceComponent::ToggleBench()
{
	const bool bSeated = OwnerCharacter && OwnerCharacter->IsSeated();
	HandleBodyCommand(bSeated ? MCCmd::Wstan : MCCmd::Usiadz, FString());
	Refresh();
}

void UMCInterfaceComponent::LookStraight()
{
	HandleBodyCommand(MCCmd::PatrzProsto, FString());
}

void UMCInterfaceComponent::BackToPath()
{
	if (!OwnerCharacter)
	{
		return;
	}
	if (bTourActive)
	{
		StopTour(false);
	}
	OwnerCharacter->ResetLook();
	if (CurrentScreen == MCScr::Museum && IsWorld(TEXT("muzeum")))
	{
		MoveToExhibit(true); // w muzeum: z powrotem przed bieżący obraz
	}
	else
	{
		FMCSpot Spot;
		const FVector From = OwnerCharacter->GetActorLocation();
		const float Yaw = static_cast<float>(OwnerCharacter->GetActorRotation().Yaw);
		if (!(bSceneryEnabled && Scenery && Scenery->FindPathSpot(From, Yaw, Spot)))
		{
			Spot.Location = HomeLocation; // mapa bez ścieżek: miejsce startu
			Spot.Yaw = HomeYaw;
		}
		const float Distance = static_cast<float>(FVector::Dist2D(From, Spot.Location));
		OwnerCharacter->GlideToSpot(Spot, FMath::Clamp(Distance / 150.f, 1.f, 8.f));
	}
	ShowToast(MCText(TEXT("ruch.na_sciezke")));
	OwnerCharacter->PlayChime(EMCChime::Ok);
}

void UMCInterfaceComponent::UpdateCommandsCard()
{
	if (!OwnerCharacter || !Session)
	{
		return;
	}
	const FMCConfig& Cfg = FMCConfig::Get();
	const bool bShow = Cfg.Bool(TEXT("ustawienia.karta_komend"), true)
		&& (CurrentScreen == MCScr::Trip || (CurrentScreen == MCScr::Museum && IsWorld(TEXT("muzeum"))))
		&& Session->GetVoiceState() == EMCVoiceState::Listening;
	const FString Section = CurrentScreen == MCScr::Museum ? TEXT("teksty.karta_komend.muzeum") : TEXT("teksty.karta_komend.spacer");
	if (bShow == bCommandsCardShown && (!bShow || Section == CommandsCardSection))
	{
		return;
	}
	bCommandsCardShown = bShow;
	CommandsCardSection = Section;
	TArray<FText> Lines;
	for (const FString& Line : Cfg.StrArray(Section))
	{
		Lines.Add(FText::FromString(Line));
	}
	OwnerCharacter->SetCommandsCard(bShow, MCText(TEXT("karta_komend.tytul")), Lines);
}

void UMCInterfaceComponent::OpenGuide()
{
	if (CurrentScreen != MCScr::Guide)
	{
		// Z marszu wracamy do zatrzymanego spaceru (menu spaceru), z innych ekranów - tam, skąd przyszliśmy.
		GuideReturnScreen = CurrentScreen == MCScr::Trip ? MCScr::TripMenu : CurrentScreen;
		if (GuideReturnScreen.IsNone() || GuideReturnScreen == MCScr::Welcome)
		{
			GuideReturnScreen = MCScr::Menu;
		}
	}
	if (bTourActive)
	{
		StopTour(false);
	}
	GuidePage = 0;
	bGuideShown = true;
	GoTo(MCScr::Guide);
}

bool UMCInterfaceComponent::FindBenchSpot(FMCSpot& OutSpot) const
{
	if (!OwnerCharacter)
	{
		return false;
	}
	const FVector From = OwnerCharacter->GetActorLocation();
	const float MaxDistance = static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.lawka_zasieg_cm"), 2500.0));
	if (bSceneryEnabled && Scenery && Scenery->FindBench(From, MaxDistance, OutSpot))
	{
		return true;
	}

	// Własne mapy (np. las kolegi): ławka = dowolny aktor z tagiem MC_Lawka, przodem w stronę siedzenia.
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	float Best = MaxDistance;
	bool bFound = false;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (!Actor || !Actor->ActorHasTag(TEXT("MC_Lawka")))
		{
			continue;
		}
		const FVector Forward = FRotator(0.f, Actor->GetActorRotation().Yaw, 0.f).Vector();
		FVector Seat = Actor->GetActorLocation() + Forward * 60.f;
		Seat.Z = From.Z;
		const float Distance = static_cast<float>(FVector::Dist2D(From, Seat));
		if (Distance <= Best)
		{
			Best = Distance;
			OutSpot.Location = Seat;
			OutSpot.Yaw = static_cast<float>(Actor->GetActorRotation().Yaw);
			bFound = true;
		}
	}
	return bFound;
}

bool UMCInterfaceComponent::HandleBodyCommand(FName Command, const FString& /*Text*/)
{
	auto Say = [this](const FString& Message, bool bSpeak, bool bProblem)
	{
		ShowToast(FText::FromString(Message), bProblem);
		if (bSpeak)
		{
			Announce(Message);
		}
		if (OwnerCharacter)
		{
			OwnerCharacter->PlayChime(bProblem ? EMCChime::Error : EMCChime::Ok);
		}
	};

	// Pytania o czas i miejsce działają na każdym ekranie.
	if (Command == MCCmd::KtoraGodzina)
	{
		const FDateTime Now = FDateTime::Now();
		Say(FMCConfig::Format(MCStr(TEXT("ruch.godzina")), { { TEXT("czas"), FString::Printf(TEXT("%d:%02d"), Now.GetHour(), Now.GetMinute()) } }), true, false);
		return true;
	}
	if (Command == MCCmd::GdzieJestem)
	{
		const bool bInPlace = CurrentScreen == MCScr::Trip || CurrentScreen == MCScr::TripMenu || CurrentScreen == MCScr::Museum || CurrentScreen == MCScr::Lounge;
		const FString Place = bInPlace ? GetPlaceLabel() : GetScreenLabel();
		Say(FMCConfig::Format(MCStr(TEXT("ruch.gdzie")), { { TEXT("miejsce"), Place } }), true, false);
		return true;
	}

	if (Command == MCCmd::NaSciezke)
	{
		const bool bWorld = CurrentScreen == MCScr::Trip || CurrentScreen == MCScr::TripMenu || CurrentScreen == MCScr::Museum;
		if (!bWorld)
		{
			Say(MCStr(TEXT("ruch.tylko_w_swiecie")), false, true);
			return true;
		}
		if (CurrentScreen == MCScr::TripMenu)
		{
			GoTo(MCScr::Trip);
		}
		BackToPath();
		return true;
	}

	const bool bLook = Command == MCCmd::SpojrzWLewo || Command == MCCmd::SpojrzWPrawo || Command == MCCmd::SpojrzWGore
		|| Command == MCCmd::SpojrzWDol || Command == MCCmd::SpojrzZaSiebie || Command == MCCmd::PatrzProsto;
	const bool bSeat = Command == MCCmd::Usiadz || Command == MCCmd::Wstan;
	const bool bSideWalk = Command == MCCmd::IdzWLewo || Command == MCCmd::IdzWPrawo;
	if (!bLook && !bSeat && !bSideWalk)
	{
		return false;
	}
	if (!OwnerCharacter)
	{
		return true;
	}

	const bool bMuseumWorld = CurrentScreen == MCScr::Museum && IsWorld(TEXT("muzeum"));
	const bool bTrip = CurrentScreen == MCScr::Trip || CurrentScreen == MCScr::TripMenu;
	if (!bTrip && !bMuseumWorld)
	{
		Say(MCStr(TEXT("ruch.tylko_w_swiecie")), false, true);
		return true;
	}
	if (bSideWalk && !bTrip)
	{
		Say(MCStr(TEXT("ruch.tylko_w_wycieczce")), false, true);
		return true;
	}
	if (bTourActive)
	{
		StopTour(false);
	}
	if (CurrentScreen == MCScr::TripMenu)
	{
		GoTo(MCScr::Trip); // z menu spaceru wracamy do widoku, żeby było widać efekt
	}

	const FMCConfig& Cfg = FMCConfig::Get();
	const float Side = static_cast<float>(Cfg.Num(TEXT("ustawienia.spojrzenie_bok_st"), 70.0));
	const float Vertical = static_cast<float>(Cfg.Num(TEXT("ustawienia.spojrzenie_pion_st"), 35.0));

	if (Command == MCCmd::SpojrzWLewo)    { OwnerCharacter->LookTowards(-Side, 0.f);    Say(MCStr(TEXT("ruch.spojrz_lewo")), false, false); }
	else if (Command == MCCmd::SpojrzWPrawo)   { OwnerCharacter->LookTowards(Side, 0.f);     Say(MCStr(TEXT("ruch.spojrz_prawo")), false, false); }
	else if (Command == MCCmd::SpojrzWGore)    { OwnerCharacter->LookTowards(0.f, Vertical); Say(MCStr(TEXT("ruch.spojrz_gora")), false, false); }
	else if (Command == MCCmd::SpojrzWDol)     { OwnerCharacter->LookTowards(0.f, -Vertical); Say(MCStr(TEXT("ruch.spojrz_dol")), false, false); }
	else if (Command == MCCmd::SpojrzZaSiebie) { OwnerCharacter->LookTowards(150.f, 0.f);  Say(MCStr(TEXT("ruch.spojrz_za")), false, false); }
	else if (Command == MCCmd::PatrzProsto)    { OwnerCharacter->LookTowards(0.f, 0.f);    Say(MCStr(TEXT("ruch.patrz_prosto")), false, false); }
	else if (Command == MCCmd::IdzWLewo || Command == MCCmd::IdzWPrawo)
	{
		const float Angle = static_cast<float>(Cfg.Num(TEXT("ustawienia.obrot_idz_st"), 90.0));
		const bool bLeft = Command == MCCmd::IdzWLewo;
		OwnerCharacter->TurnBy(bLeft ? -Angle : Angle);
		OwnerCharacter->StartWalk(1);
		Say(MCStr(bLeft ? TEXT("ruch.idz_lewo") : TEXT("ruch.idz_prawo")), false, false);
	}
	else if (Command == MCCmd::Usiadz)
	{
		FMCSpot Bench;
		if (OwnerCharacter->IsSeated())
		{
			Say(MCStr(TEXT("ruch.juz_siedzimy")), false, false);
		}
		else if (FindBenchSpot(Bench))
		{
			OwnerCharacter->SitAt(Bench);
			Say(MCStr(TEXT("ruch.siadamy")), false, false);
			if (Session) { Session->LogEvent(TEXT("lawka"), GetPlaceLabel()); }
		}
		else
		{
			Say(MCStr(TEXT("ruch.brak_lawki")), false, true);
		}
	}
	else if (Command == MCCmd::Wstan)
	{
		if (OwnerCharacter->IsSeated())
		{
			OwnerCharacter->StandUp();
			Say(MCStr(TEXT("ruch.wstajemy")), false, false);
		}
		else
		{
			Say(MCStr(TEXT("ruch.juz_stoimy")), false, false);
		}
	}
	return true;
}

int32 UMCInterfaceComponent::FindScene(FName Command) const
{
	if (Command.IsNone())
	{
		return INDEX_NONE;
	}
	for (int32 Index = 0; Index < Scenes.Num(); ++Index)
	{
		if (FName(*Scenes[Index].Id) == Command)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

bool UMCInterfaceComponent::HandleScreenCommand(FName Command, const FString& Text)
{
	const float TurnAngle = static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.obrot_komenda_st"), 45.0));
	auto Say = [this](const TCHAR* Key)
	{
		ShowToast(MCText(Key));
		if (OwnerCharacter) { OwnerCharacter->PlayChime(EMCChime::Ok); }
	};

	if (CurrentScreen == MCScr::Menu)
	{
		// "Wybierz las" w menu głównym od razu uruchamia scenę (skrót z makiety).
		const int32 Scene = FindScene(Command);
		if (Scene != INDEX_NONE)
		{
			Feedback(Text);
			StartTrip(Scene);
			return true;
		}
		return false;
	}

	if (CurrentScreen == MCScr::Trip && OwnerCharacter)
	{
		if (Command == MCCmd::Idz || Command == MCCmd::Dalej)            { OwnerCharacter->StartWalk(1); Say(TEXT("ruch.idz")); return true; }
		if (Command == MCCmd::CofnijSie)                                 { OwnerCharacter->StartWalk(-1); Say(TEXT("ruch.cofnij")); return true; }
		if (Command == MCCmd::Stop)                                      { OwnerCharacter->StopAllMovement(); Say(TEXT("ruch.stop")); return true; }
		if (Command == MCCmd::SkrecWLewo || Command == MCCmd::WLewo)     { OwnerCharacter->TurnBy(-TurnAngle); Say(TEXT("ruch.lewo")); return true; }
		if (Command == MCCmd::SkrecWPrawo || Command == MCCmd::WPrawo)   { OwnerCharacter->TurnBy(TurnAngle); Say(TEXT("ruch.prawo")); return true; }
		if (Command == MCCmd::Zawroc)                                    { OwnerCharacter->TurnBy(180.f); Say(TEXT("ruch.zawroc")); return true; }
		if (Command == MCCmd::RozejrzyjSie)                              { OwnerCharacter->TurnBy(360.f); Say(TEXT("ruch.rozejrzyj")); return true; }
		if (Command == MCCmd::Wolniej)                                   { OwnerCharacter->ChangeSpeed(-1); Say(TEXT("ruch.wolniej")); return true; }
		if (Command == MCCmd::Szybciej)                                  { OwnerCharacter->ChangeSpeed(1); Say(TEXT("ruch.szybciej")); return true; }
		if (Command == MCCmd::Pauza || Command == MCCmd::Ok || Command == MCCmd::Wroc)
		{
			Feedback(Text);
			GoTo(MCScr::TripMenu);
			return true;
		}
		if (Command == MCCmd::Dzwiek)                                    { Feedback(Text); ToggleAmbient(); return true; }
		return false;
	}

	if (CurrentScreen == MCScr::TripMenu)
	{
		if (Command == MCCmd::Idz)
		{
			Feedback(Text);
			GoTo(MCScr::Trip);
			if (OwnerCharacter) { OwnerCharacter->StartWalk(1); }
			return true;
		}
		if (Command == MCCmd::Pauza) { Feedback(Text); return true; }
		return false;
	}

	if (CurrentScreen == MCScr::Lounge && Command == MCCmd::Podpowiedz)
	{
		Feedback(Text);
		++TipIndex;
		Refresh();
		if (LoungeTips.Num() > 0)
		{
			Announce(LoungeTips[TipIndex % LoungeTips.Num()]);
		}
		return true;
	}

	if (CurrentScreen == MCScr::Museum)
	{
		if (bTourActive && (Command == MCCmd::Stop || Command == MCCmd::Pauza || Command == MCCmd::Wroc))
		{
			Feedback(Text);
			StopTour(false);
			return true;
		}
		if (Command == MCCmd::Poprzedni && Exhibits.Num() > 0)
		{
			Feedback(Text);
			const int32 Count = IsWorld(TEXT("muzeum")) ? FMath::Max(1, FMath::Min(Exhibits.Num(), Scenery->GetPaintingCount())) : Exhibits.Num();
			MuseumIndex = (MuseumIndex - 1 + Count) % Count;
			bMuseumZoom = false;
			MoveToExhibit(true);
			Refresh();
			AnnounceScreen();
			return true;
		}
		if (Command == MCCmd::Przybliz && bMuseumZoom) { Feedback(Text); return true; }
		if (Command == MCCmd::Oddal && !bMuseumZoom)   { Feedback(Text); return true; }
	}

	return false;
}

// ---------------------------------------------------------------------------
// Działania kafli
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::ActivateTile(const FMCTileDef& Tile)
{
	const FString Id = Tile.Id.ToString();

	// Każdy inny wybór przerywa zwiedzanie z przewodnikiem.
	if (bTourActive && Id != TEXT("t_przewodnik"))
	{
		StopTour(false);
	}

	if (Id == TEXT("t_przewodnik"))
	{
		if (bTourActive) { StopTour(false); }
		else             { StartTour(); }
	}
	else if (Id == TEXT("t_wycieczka"))
	{
		GoTo(MCScr::SceneChoice);
	}
	else if (Id == TEXT("t_rozmowa"))
	{
		if (Session) { Session->LogEvent(TEXT("poczekalnia"), LoungePartner); }
		EnsureWorld(FName(TEXT("poczekalnia")));
		GoTo(MCScr::Lounge);
	}
	else if (Id == TEXT("t_muzeum"))
	{
		MuseumIndex = 0;
		bMuseumZoom = false;
		EnsureWorld(FName(TEXT("muzeum")));
		MoveToExhibit(false);
		GoTo(MCScr::Museum);
	}
	else if (Id == TEXT("t_pomoc"))
	{
		CallHelp(TEXT("kafel"));
	}
	else if (Id.StartsWith(TEXT("scena_")))
	{
		StartTrip(FCString::Atoi(*Id.RightChop(6)));
	}
	else if (Id == TEXT("t_start"))
	{
		// Przy pierwszym uruchomieniu w sesji od razu krótka instrukcja (potem menu).
		if (!bGuideShown && FMCConfig::Get().Bool(TEXT("ustawienia.instrukcja_na_starcie"), true))
		{
			GuideReturnScreen = MCScr::Menu;
			GuidePage = 0;
			bGuideShown = true;
			GoTo(MCScr::Guide);
		}
		else
		{
			GoTo(MCScr::Menu);
		}
	}
	else if (Id == TEXT("t_instrukcja"))
	{
		OpenGuide();
	}
	else if (Id == TEXT("t_lawka"))
	{
		GoTo(MCScr::Trip);
		ToggleBench();
	}
	else if (Id == TEXT("t_na_sciezke"))
	{
		GoTo(MCScr::Trip);
		BackToPath();
	}
	else if (Id == TEXT("t_guide_dalej"))
	{
		++GuidePage;
		GoTo(MCScr::Guide);
	}
	else if (Id == TEXT("t_guide_wstecz"))
	{
		GuidePage = FMath::Max(0, GuidePage - 1);
		GoTo(MCScr::Guide);
	}
	else if (Id == TEXT("t_guide_ok"))
	{
		GoTo(GuideReturnScreen.IsNone() ? MCScr::Menu : GuideReturnScreen);
	}
	else if (Id == TEXT("t_oddech"))
	{
		StartBreathing();
	}
	else if (Id == TEXT("t_oddech_koniec") || Id == TEXT("t_oddech_dalej"))
	{
		if (Id == TEXT("t_oddech_koniec") && Session)
		{
			Session->LogEvent(TEXT("oddech"), TEXT("przerwane"));
		}
		GoTo(BreathReturnScreen.IsNone() ? MCScr::Menu : BreathReturnScreen);
	}
	else if (Id == TEXT("t_wroc") || Id == TEXT("t_menu"))
	{
		GoTo(MCScr::Menu);
	}
	else if (Id == TEXT("t_dalej"))
	{
		GoTo(MCScr::Trip);
	}
	else if (Id == TEXT("t_dzwiek"))
	{
		ToggleAmbient();
	}
	else if (Id == TEXT("t_tak"))
	{
		StartExercise(-1);
	}
	else if (Id == TEXT("t_nie") || Id == TEXT("t_wynik_ok"))
	{
		GoTo(ExerciseReturnScreen.IsNone() ? MCScr::Menu : ExerciseReturnScreen);
	}
	else if (Id.StartsWith(TEXT("odp_")))
	{
		AnswerExercise(FCString::Atoi(*Id.RightChop(4)));
	}
	else if (Id == TEXT("t_mikrofon"))
	{
		if (Session)
		{
			Session->SetMicrophoneOn(!Session->IsMicrophoneOn());
			ShowToast(MCText(Session->IsMicrophoneOn() ? TEXT("poczekalnia.mikrofon_wl") : TEXT("poczekalnia.mikrofon_wyl")));
		}
		Refresh();
	}
	else if (Id == TEXT("t_ciszej"))
	{
		ChangeVolume(-0.1f);
	}
	else if (Id == TEXT("t_glosniej"))
	{
		ChangeVolume(0.1f);
	}
	else if (Id == TEXT("t_zakoncz_rozmowe"))
	{
		if (Session) { Session->LogEvent(TEXT("koniec_rozmowy"), LoungePartner); }
		GoTo(MCScr::Menu);
		ShowToast(MCText(TEXT("poczekalnia.zakonczona")));
	}
	else if (Id == TEXT("t_lektor"))
	{
		ReadExhibit();
	}
	else if (Id == TEXT("t_przybliz"))
	{
		bMuseumZoom = true;
		if (IsWorld(TEXT("muzeum"))) { MoveToExhibit(true); GoTo(MCScr::Museum, 1); }
		else                         { GoTo(MCScr::Museum, 0); }
	}
	else if (Id == TEXT("t_oddal"))
	{
		bMuseumZoom = false;
		GoTo(MCScr::Museum, 1);
		MoveToExhibit(true);
	}
	else if (Id == TEXT("t_nastepny"))
	{
		if (Exhibits.Num() > 0)
		{
			const int32 Count = IsWorld(TEXT("muzeum")) ? FMath::Min(Exhibits.Num(), Scenery->GetPaintingCount()) : Exhibits.Num();
			MuseumIndex = (MuseumIndex + 1) % FMath::Max(1, Count);
			bMuseumZoom = false;
			MoveToExhibit(true);
			Refresh();
			AnnounceScreen();
		}
	}
	else if (Id == TEXT("t_help_wroc"))
	{
		GoTo(HelpReturnScreen.IsNone() ? MCScr::Menu : HelpReturnScreen);
	}
	else if (Id == TEXT("t_zakoncz_sesje"))
	{
		EndSession(TEXT("przerwa"));
	}
	else if (Id == TEXT("t_jeszcze"))
	{
		if (Session)
		{
			Session->ExtendLimit(static_cast<float>(FMCConfig::Get().Num(TEXT("ustawienia.przedluzenie_min"), 5.0)));
		}
		GoTo(BreakReturnScreen.IsNone() ? MCScr::Menu : BreakReturnScreen);
	}
	else
	{
		UE_LOG(LogMechaCare, Warning, TEXT("Kafel bez akcji: %s"), *Id);
	}
}

// ---------------------------------------------------------------------------
// Akcje
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::StartTrip(int32 InSceneIndex)
{
	if (!Scenes.IsValidIndex(InSceneIndex))
	{
		UE_LOG(LogMechaCare, Warning, TEXT("Brak sceny o indeksie %d w mechacare.json"), InSceneIndex);
		return;
	}
	SceneIndex = InSceneIndex;
	const FMCSceneInfo& Scene = Scenes[SceneIndex];
	if (Session)
	{
		Session->LogEvent(TEXT("scena"), Scene.Id);
	}

	// Scena z osobną mapą (np. las kolegi): wczytujemy poziom, a ekran wycieczki
	// pokaże się po załadowaniu (PendingScreen w podsystemie sesji).
	if (!Scene.Map.IsEmpty())
	{
		const FString MapShortName = FPackageName::GetShortName(Scene.Map);
		if (UGameplayStatics::GetCurrentLevelName(this, true) != MapShortName && Session)
		{
			Session->PendingScreen = MCScr::Trip;
			Session->PendingSceneIndex = SceneIndex;
			UGameplayStatics::OpenLevel(this, FName(*Scene.Map));
			return;
		}
	}

	EnsureWorld(FName(*Scene.Id));
	TripStartTime = MCNow();
	bExerciseOffered = false;
	GoTo(MCScr::Trip);
}

void UMCInterfaceComponent::CallHelp(const FString& Source)
{
	if (CurrentScreen == MCScr::End)
	{
		return;
	}
	if (CurrentScreen != MCScr::Help)
	{
		HelpReturnScreen = CurrentScreen;
	}
	if (Session)
	{
		Session->CallCaregiver(Source);
	}
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Ok);
	}
	GoTo(MCScr::Help);
}

void UMCInterfaceComponent::EndSession(const FString& Reason)
{
	if (CurrentScreen == MCScr::End)
	{
		return;
	}
	if (Session)
	{
		Session->EndSession(Reason);
		Session->bAmbientOn = false;
	}
	if (OwnerCharacter)
	{
		OwnerCharacter->StopAllMovement();
		OwnerCharacter->SetAmbientSound(false);
		OwnerCharacter->PlayChime(EMCChime::Ok);
	}
	EndScreenTime = MCNow();
	GoTo(MCScr::End);

	// Opcjonalnie: neutralna, spokojna mapa po zakończeniu sesji.
	const FString NeutralMap = FMCConfig::Get().Str(TEXT("ustawienia.mapa_po_zakonczeniu"));
	if (!NeutralMap.IsEmpty() && UGameplayStatics::GetCurrentLevelName(this, true) != FPackageName::GetShortName(NeutralMap))
	{
		UGameplayStatics::OpenLevel(this, FName(*NeutralMap));
	}
}

void UMCInterfaceComponent::RestartSession()
{
	if (Session)
	{
		Session->StartNewSession();
		Session->bAmbientOn = true;
	}
	if (OwnerCharacter)
	{
		OwnerCharacter->SetAmbientSound(true);
	}
	GoTo(FMCConfig::Get().Bool(TEXT("ustawienia.ekran_powitania"), true) ? MCScr::Welcome : MCScr::Menu);
}

// ---------------------------------------------------------------------------
// Ćwiczenie oddechowe: wdech - zatrzymanie - wydech, koło rośnie i maleje
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::StartBreathing()
{
	if (CurrentScreen == MCScr::End)
	{
		return;
	}
	if (CurrentScreen != MCScr::Breath && CurrentScreen != MCScr::BreathDone)
	{
		BreathReturnScreen = (CurrentScreen == MCScr::TripMenu) ? MCScr::Trip : CurrentScreen;
		if (BreathReturnScreen.IsNone() || BreathReturnScreen == MCScr::Welcome)
		{
			BreathReturnScreen = MCScr::Menu;
		}
	}
	BreathStartTime = MCNow() + 2.0; // chwila na przygotowanie
	BreathPhaseKey = -100;
	if (Session)
	{
		Session->LogEvent(TEXT("oddech"), TEXT("start"));
	}
	GoTo(MCScr::Breath);
}

void UMCInterfaceComponent::UpdateBreathing()
{
	if (CurrentScreen != MCScr::Breath || !Panel)
	{
		return;
	}
	const FMCConfig& Cfg = FMCConfig::Get();
	const double In = FMath::Max(1.0, Cfg.Num(TEXT("ustawienia.oddech_wdech_s"), 4.0));
	const double Hold = FMath::Max(0.0, Cfg.Num(TEXT("ustawienia.oddech_zatrzymanie_s"), 2.0));
	const double Out = FMath::Max(1.0, Cfg.Num(TEXT("ustawienia.oddech_wydech_s"), 6.0));
	const int32 Rounds = FMath::Max(1, static_cast<int32>(Cfg.Num(TEXT("ustawienia.oddech_powtorzenia"), 5.0)));
	const double Cycle = In + Hold + Out;
	const double T = MCNow() - BreathStartTime;

	auto Ease = [](double X) { return static_cast<float>(0.5 - 0.5 * FMath::Cos(UE_PI * FMath::Clamp(X, 0.0, 1.0))); };

	float Size = 0.f;
	int32 Round = 0;
	int32 Phase = -1;
	const TCHAR* PhaseKey = TEXT("oddech.przygotuj");
	if (T >= 0.0)
	{
		Round = static_cast<int32>(T / Cycle);
		if (Round >= Rounds)
		{
			if (Session)
			{
				Session->LogEvent(TEXT("oddech"), TEXT("koniec"));
			}
			GoTo(MCScr::BreathDone);
			return;
		}
		const double Local = T - Round * Cycle;
		if (Local < In)
		{
			Phase = 0;
			Size = Ease(Local / In);
			PhaseKey = TEXT("oddech.wdech");
		}
		else if (Local < In + Hold)
		{
			Phase = 1;
			Size = 1.f;
			PhaseKey = TEXT("oddech.zatrzymaj");
		}
		else
		{
			Phase = 2;
			Size = 1.f - Ease((Local - In - Hold) / Out);
			PhaseKey = TEXT("oddech.wydech");
		}
	}

	const FText PhaseText = MCText(PhaseKey);
	Panel->SetBreath(Size, PhaseText, MCFmt(TEXT("oddech.licznik"), {
		{ TEXT("nr"), FString::FromInt(FMath::Min(Round + 1, Rounds)) }, { TEXT("ile"), FString::FromInt(Rounds) } }));

	// Lektor mówi każdą nową fazę (wdech / zatrzymaj / wydech).
	const int32 Key = Round * 3 + Phase;
	if (Key != BreathPhaseKey)
	{
		BreathPhaseKey = Key;
		if (Phase >= 0 && !(Phase == 1 && Hold <= 0.0))
		{
			Announce(PhaseText.ToString());
		}
	}
}

// ---------------------------------------------------------------------------
// Panel opiekuna
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::NotifyCaregiverComing()
{
	if (Session)
	{
		Session->AcknowledgeHelp();
	}
	ShowToast(MCText(TEXT("pomoc.opiekun_idzie")));
	Announce(MCStr(TEXT("pomoc.opiekun_idzie")));
	if (OwnerCharacter)
	{
		OwnerCharacter->PlayChime(EMCChime::Ok);
	}
}

FString UMCInterfaceComponent::GetScreenLabel() const
{
	return FMCConfig::Get().Str(TEXT("teksty.opiekun.ekrany.") + CurrentScreen.ToString(), CurrentScreen.ToString());
}

FString UMCInterfaceComponent::GetPlaceLabel() const
{
	if (bSceneryEnabled && Scenery)
	{
		const FString Id = Scenery->GetSceneId().ToString();
		return FMCConfig::Get().Str(TEXT("teksty.opiekun.miejsca.") + Id, Id);
	}
	return Scenes.IsValidIndex(SceneIndex) ? Scenes[SceneIndex].Name : FString();
}

void UMCInterfaceComponent::StartExercise(int32 Index)
{
	if (Exercises.Num() == 0)
	{
		ShowToast(MCText(TEXT("cwiczenie.brak")), true);
		return;
	}
	const bool bAlreadyInExercise = CurrentScreen == MCScr::ExerciseOffer || CurrentScreen == MCScr::Exercise || CurrentScreen == MCScr::ExerciseResult;
	if (!bAlreadyInExercise)
	{
		ExerciseReturnScreen = (CurrentScreen == MCScr::TripMenu) ? MCScr::Trip : CurrentScreen;
		if (ExerciseReturnScreen.IsNone())
		{
			ExerciseReturnScreen = MCScr::Menu;
		}
	}

	if (Index < 0)
	{
		// Pytania pasujące do miejsca: w muzeum o obrazach, na spacerze o przyrodzie.
		const FString Place = ExerciseReturnScreen == MCScr::Museum ? TEXT("muzeum") : TEXT("spacer");
		Index = NextExercise % Exercises.Num();
		for (int32 Step = 0; Step < Exercises.Num(); ++Step)
		{
			const int32 Candidate = (NextExercise + Step) % Exercises.Num();
			if (Exercises[Candidate].Place == Place)
			{
				Index = Candidate;
				break;
			}
		}
		NextExercise = Index + 1;
	}
	ExerciseIndex = FMath::Clamp(Index, 0, Exercises.Num() - 1);
	ExerciseStartTime = MCNow();
	GoTo(MCScr::Exercise);
}

void UMCInterfaceComponent::AnswerExercise(int32 AnswerIndex)
{
	if (!Exercises.IsValidIndex(ExerciseIndex))
	{
		return;
	}
	const FMCExerciseInfo& Ex = Exercises[ExerciseIndex];
	if (!Ex.Answers.IsValidIndex(AnswerIndex))
	{
		return;
	}
	bLastAnswerCorrect = AnswerIndex == Ex.Correct;
	if (Session)
	{
		Session->LogExercise(Ex.Type, Ex.Question, Ex.Answers[AnswerIndex].Text, bLastAnswerCorrect, static_cast<float>(MCNow() - ExerciseStartTime));
	}
	GoTo(MCScr::ExerciseResult);
}

float UMCInterfaceComponent::ReadExhibit()
{
	if (!Exhibits.IsValidIndex(MuseumIndex) || !Panel)
	{
		return 0.f;
	}
	const FMCExhibitInfo& Exhibit = Exhibits[MuseumIndex];
	const FString Intro = FMCConfig::Format(MCStr(TEXT("muzeum.lektor_wstep")), {
		{ TEXT("tytul"), Exhibit.Title }, { TEXT("autor"), Exhibit.Author }, { TEXT("rok"), Exhibit.Year } });
	const FString Speech = Intro + TEXT(" ") + Exhibit.Description;
	// Lektor mówi ok. 11-12 znaków na sekundę; napisy wiszą tyle, ile trwa czytanie.
	const float Seconds = FMath::Clamp(3.f + Speech.Len() / 11.f, 6.f, 70.f);
	Panel->ShowSubtitle(FText::FromString(Exhibit.Description), Seconds);
	if (Session)
	{
		Session->Speak(Speech);
		Session->LogEvent(TEXT("lektor"), Exhibit.Title);
	}
	return Seconds;
}

int32 UMCInterfaceComponent::MuseumCount() const
{
	if (IsWorld(TEXT("muzeum")))
	{
		return FMath::Max(1, FMath::Min(Exhibits.Num(), Scenery->GetPaintingCount()));
	}
	return FMath::Max(1, Exhibits.Num());
}

// ---------------------------------------------------------------------------
// Zwiedzanie z przewodnikiem: podejście do obrazu, lektor czyta opis, następny obraz
// ---------------------------------------------------------------------------

void UMCInterfaceComponent::StartTour()
{
	if (Exhibits.Num() == 0)
	{
		return;
	}
	bTourActive = true;
	bTourReadNext = true;
	bMuseumZoom = false;
	TourNextTime = MCNow() + 1.0;
	MoveToExhibit(true);
	Refresh();
	ShowToast(MCText(TEXT("muzeum.przewodnik_start")));
	if (Session)
	{
		Session->LogEvent(TEXT("przewodnik"), TEXT("start"));
	}
}

void UMCInterfaceComponent::StopTour(bool bFinished)
{
	if (!bTourActive)
	{
		return;
	}
	bTourActive = false;
	if (Panel)
	{
		Panel->HideSubtitle();
	}
	if (Session)
	{
		Session->LogEvent(TEXT("przewodnik"), bFinished ? TEXT("koniec") : TEXT("przerwany"));
	}
	if (!bFinished)
	{
		Refresh();
		return;
	}

	ShowToast(MCText(TEXT("muzeum.przewodnik_koniec")));
	Announce(MCStr(TEXT("muzeum.przewodnik_koniec")));

	// Po zwiedzaniu: krótki quiz o obrazach (jeśli są pytania z "miejsce": "muzeum").
	bool bHasQuiz = false;
	for (const FMCExerciseInfo& Ex : Exercises)
	{
		bHasQuiz |= Ex.Place == TEXT("muzeum");
	}
	if (bHasQuiz)
	{
		ExerciseReturnScreen = MCScr::Museum;
		GoTo(MCScr::ExerciseOffer);
	}
	else
	{
		Refresh();
	}
}

void UMCInterfaceComponent::UpdateTour()
{
	if (!bTourActive || CurrentScreen != MCScr::Museum || MCNow() < TourNextTime)
	{
		return;
	}
	if (bTourReadNext)
	{
		bTourReadNext = false;
		TourNextTime = MCNow() + ReadExhibit() + 2.5;
		return;
	}
	if (MuseumIndex + 1 >= MuseumCount())
	{
		StopTour(true);
		return;
	}
	++MuseumIndex;
	bMuseumZoom = false;
	MoveToExhibit(true);
	Refresh();
	bTourReadNext = true;
	TourNextTime = MCNow() + FMCConfig::Get().Num(TEXT("ustawienia.przejscie_muzeum_s"), 3.0) + 0.8;
}

void UMCInterfaceComponent::ChangeVolume(float Delta)
{
	if (!Session)
	{
		return;
	}
	Session->SetVolume(Session->GetVolume() + Delta);
	ShowToast(MCFmt(TEXT("poczekalnia.glosnosc"), { { TEXT("proc"), FString::FromInt(FMath::RoundToInt(Session->GetVolume() * 100.f)) } }));
	if (CurrentScreen == MCScr::Lounge)
	{
		Refresh();
	}
}

void UMCInterfaceComponent::ToggleAmbient()
{
	if (!Session)
	{
		return;
	}
	Session->bAmbientOn = !Session->bAmbientOn;
	if (OwnerCharacter)
	{
		OwnerCharacter->SetAmbientSound(Session->bAmbientOn);
	}
	ShowToast(MCText(Session->bAmbientOn ? TEXT("wycieczka.dzwiek_toast_wl") : TEXT("wycieczka.dzwiek_toast_wyl")));
	if (CurrentScreen == MCScr::TripMenu)
	{
		Refresh();
	}
}

void UMCInterfaceComponent::SetLoungeInfo(const FString& PartnerName, const FString& CommonTopic)
{
	if (!PartnerName.IsEmpty())
	{
		LoungePartner = PartnerName;
	}
	if (!CommonTopic.IsEmpty())
	{
		LoungeTopic = CommonTopic;
	}
	if (CurrentScreen == MCScr::Lounge || CurrentScreen == MCScr::Menu)
	{
		Refresh();
	}
}
