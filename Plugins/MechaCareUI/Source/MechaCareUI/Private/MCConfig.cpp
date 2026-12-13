#include "MCConfig.h"

#include "Interfaces/IPluginManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

FMCConfig& FMCConfig::Get()
{
	static FMCConfig Instance;
	if (!Instance.bTriedLoad)
	{
		Instance.Reload();
	}
	return Instance;
}

bool FMCConfig::Reload()
{
	bTriedLoad = true;
	Root.Reset();
	LoadedPath.Reset();

	TArray<FString> Candidates;
	Candidates.Add(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("MechaCare"), TEXT("mechacare.json")));
	if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("MechaCareUI")))
	{
		Candidates.Add(FPaths::Combine(Plugin->GetBaseDir(), TEXT("Config"), TEXT("MechaCare"), TEXT("mechacare.json")));
	}

	for (const FString& Candidate : Candidates)
	{
		if (!FPaths::FileExists(Candidate))
		{
			continue;
		}

		FString Content;
		if (!FFileHelper::LoadFileToString(Content, *Candidate))
		{
			UE_LOG(LogMechaCare, Error, TEXT("Nie mozna odczytac pliku %s"), *Candidate);
			continue;
		}

		TSharedPtr<FJsonObject> Parsed;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Content);
		if (!FJsonSerializer::Deserialize(Reader, Parsed) || !Parsed.IsValid())
		{
			UE_LOG(LogMechaCare, Error, TEXT("Blad skladni JSON w %s: %s"), *Candidate, *Reader->GetErrorMessage());
			continue;
		}

		Root = Parsed;
		LoadedPath = Candidate;
		UE_LOG(LogMechaCare, Log, TEXT("Wczytano konfiguracje MechaCare: %s"), *Candidate);
		return true;
	}

	UE_LOG(LogMechaCare, Error, TEXT("Nie znaleziono mechacare.json (Config/MechaCare w pluginie lub projekcie). Napisy beda pokazywac klucze."));
	return false;
}

TSharedPtr<FJsonValue> FMCConfig::Find(const FString& Path) const
{
	if (!Root.IsValid())
	{
		return nullptr;
	}

	TArray<FString> Parts;
	Path.ParseIntoArray(Parts, TEXT("."), true);

	TSharedPtr<FJsonObject> Current = Root;
	for (int32 Index = 0; Index < Parts.Num(); ++Index)
	{
		if (!Current.IsValid())
		{
			return nullptr;
		}
		TSharedPtr<FJsonValue> Value = Current->TryGetField(Parts[Index]);
		if (!Value.IsValid())
		{
			return nullptr;
		}
		if (Index == Parts.Num() - 1)
		{
			return Value;
		}
		const TSharedPtr<FJsonObject>* Next = nullptr;
		if (!Value->TryGetObject(Next) || Next == nullptr)
		{
			return nullptr;
		}
		Current = *Next;
	}
	return nullptr;
}

FString FMCConfig::Str(const FString& Path, const FString& Default) const
{
	FString Out;
	const TSharedPtr<FJsonValue> Value = Find(Path);
	if (Value.IsValid() && Value->TryGetString(Out))
	{
		return Out;
	}
	return Default;
}

double FMCConfig::Num(const FString& Path, double Default) const
{
	double Out = Default;
	const TSharedPtr<FJsonValue> Value = Find(Path);
	if (Value.IsValid() && Value->TryGetNumber(Out))
	{
		return Out;
	}
	return Default;
}

bool FMCConfig::Bool(const FString& Path, bool Default) const
{
	bool Out = Default;
	const TSharedPtr<FJsonValue> Value = Find(Path);
	if (Value.IsValid() && Value->TryGetBool(Out))
	{
		return Out;
	}
	return Default;
}

TArray<TSharedPtr<FJsonValue>> FMCConfig::ValueArray(const FString& Path) const
{
	const TSharedPtr<FJsonValue> Value = Find(Path);
	const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
	if (Value.IsValid() && Value->TryGetArray(Array) && Array)
	{
		return *Array;
	}
	return {};
}

TArray<FString> FMCConfig::StrArray(const FString& Path) const
{
	TArray<FString> Out;
	for (const TSharedPtr<FJsonValue>& Item : ValueArray(Path))
	{
		FString S;
		if (Item.IsValid() && Item->TryGetString(S))
		{
			Out.Add(S);
		}
	}
	return Out;
}

TArray<TSharedPtr<FJsonObject>> FMCConfig::ObjArray(const FString& Path) const
{
	TArray<TSharedPtr<FJsonObject>> Out;
	for (const TSharedPtr<FJsonValue>& Item : ValueArray(Path))
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (Item.IsValid() && Item->TryGetObject(Obj) && Obj)
		{
			Out.Add(*Obj);
		}
	}
	return Out;
}

FString FMCConfig::ObjStr(const TSharedPtr<FJsonObject>& Obj, const FString& Key, const FString& Default)
{
	FString Out;
	if (Obj.IsValid() && Obj->TryGetStringField(Key, Out))
	{
		return Out;
	}
	return Default;
}

double FMCConfig::ObjNum(const TSharedPtr<FJsonObject>& Obj, const FString& Key, double Default)
{
	double Out = Default;
	if (Obj.IsValid() && Obj->TryGetNumberField(Key, Out))
	{
		return Out;
	}
	return Default;
}

TArray<FString> FMCConfig::ObjStrArray(const TSharedPtr<FJsonObject>& Obj, const FString& Key)
{
	TArray<FString> Out;
	const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
	if (Obj.IsValid() && Obj->TryGetArrayField(Key, Array) && Array)
	{
		for (const TSharedPtr<FJsonValue>& Item : *Array)
		{
			FString S;
			if (Item.IsValid() && Item->TryGetString(S))
			{
				Out.Add(S);
			}
		}
	}
	return Out;
}

FString FMCConfig::Format(const FString& Template, const TMap<FString, FString>& Args)
{
	FString Out = Template;
	for (const TPair<FString, FString>& Pair : Args)
	{
		Out.ReplaceInline(*(TEXT("{") + Pair.Key + TEXT("}")), *Pair.Value, ESearchCase::CaseSensitive);
	}
	return Out;
}

FString FMCConfig::Normalize(const FString& In)
{
	// Polskie znaki zapisane kodami Unicode, żeby plik .cpp nie zależał od kodowania kompilatora.
	static const TCHAR* const Pairs[][2] = {
		{ TEXT("ą"), TEXT("a") }, { TEXT("Ą"), TEXT("a") },
		{ TEXT("ć"), TEXT("c") }, { TEXT("Ć"), TEXT("c") },
		{ TEXT("ę"), TEXT("e") }, { TEXT("Ę"), TEXT("e") },
		{ TEXT("ł"), TEXT("l") }, { TEXT("Ł"), TEXT("l") },
		{ TEXT("ń"), TEXT("n") }, { TEXT("Ń"), TEXT("n") },
		{ TEXT("ó"), TEXT("o") }, { TEXT("Ó"), TEXT("o") },
		{ TEXT("ś"), TEXT("s") }, { TEXT("Ś"), TEXT("s") },
		{ TEXT("ź"), TEXT("z") }, { TEXT("Ź"), TEXT("z") },
		{ TEXT("ż"), TEXT("z") }, { TEXT("Ż"), TEXT("z") },
	};

	FString Out = In;
	for (const auto& Pair : Pairs)
	{
		Out.ReplaceInline(Pair[0], Pair[1], ESearchCase::CaseSensitive);
	}
	Out = Out.ToLower();

	FString Clean;
	Clean.Reserve(Out.Len());
	bool bLastSpace = true;
	for (const TCHAR C : Out)
	{
		const bool bKeep = (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('0') && C <= TEXT('9'));
		if (bKeep)
		{
			Clean.AppendChar(C);
			bLastSpace = false;
		}
		else if (!bLastSpace)
		{
			Clean.AppendChar(TEXT(' '));
			bLastSpace = true;
		}
	}
	Clean.TrimEndInline();
	return Clean;
}
