#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

MECHACAREUI_API DECLARE_LOG_CATEGORY_EXTERN(LogMechaCare, Log, All);

/**
 * Odczyt pliku Config/MechaCare/mechacare.json (teksty, sceny, eksponaty, ustawienia).
 * Teksty po polsku są tylko w JSON-ie, więc w kodzie C++ nie ma polskich znaków
 * i nie trzeba nic rekompilować, żeby zmienić napis albo imię seniora.
 *
 * Ścieżki kluczy zapisuje się z kropkami, np. "teksty.menu.wycieczka".
 * Plik w katalogu projektu Config/MechaCare/mechacare.json (jeśli istnieje)
 * ma pierwszeństwo przed plikiem w pluginie.
 */
class MECHACAREUI_API FMCConfig
{
public:
	static FMCConfig& Get();

	/** Wczytuje plik od nowa. Zwraca false, gdy pliku nie ma albo JSON jest błędny. */
	bool Reload();
	const FString& GetPath() const { return LoadedPath; }
	bool IsLoaded() const { return Root.IsValid(); }

	FString Str(const FString& Path, const FString& Default = FString()) const;
	double Num(const FString& Path, double Default) const;
	bool Bool(const FString& Path, bool Default) const;
	TArray<FString> StrArray(const FString& Path) const;
	TArray<TSharedPtr<FJsonObject>> ObjArray(const FString& Path) const;
	TArray<TSharedPtr<FJsonValue>> ValueArray(const FString& Path) const;

	static FString ObjStr(const TSharedPtr<FJsonObject>& Obj, const FString& Key, const FString& Default = FString());
	static double ObjNum(const TSharedPtr<FJsonObject>& Obj, const FString& Key, double Default);
	static TArray<FString> ObjStrArray(const TSharedPtr<FJsonObject>& Obj, const FString& Key);

	/** Podstawia {klucz} -> wartość. */
	static FString Format(const FString& Template, const TMap<FString, FString>& Args);

	/** Małe litery, bez polskich znaków i interpunkcji, pojedyncze spacje. */
	static FString Normalize(const FString& In);

private:
	TSharedPtr<FJsonValue> Find(const FString& Path) const;

	TSharedPtr<FJsonObject> Root;
	FString LoadedPath;
	bool bTriedLoad = false;
};
