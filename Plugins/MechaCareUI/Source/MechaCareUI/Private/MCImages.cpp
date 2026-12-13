#include "MCImages.h"

#include "Engine/Texture2D.h"
#include "ImageUtils.h"
#include "Interfaces/IPluginManager.h"
#include "MCConfig.h"
#include "Misc/Paths.h"

namespace
{
	TMap<FString, TWeakObjectPtr<UTexture2D>>& Cache()
	{
		static TMap<FString, TWeakObjectPtr<UTexture2D>> Instance;
		return Instance;
	}
}

FString MCImages::Resolve(const FString& Path)
{
	if (Path.IsEmpty() || Path.StartsWith(TEXT("/Game/")) || Path.StartsWith(TEXT("/Engine/")) || !FPaths::IsRelative(Path))
	{
		return Path;
	}
	if (TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("MechaCareUI")))
	{
		return FPaths::ConvertRelativePathToFull(FPaths::Combine(Plugin->GetBaseDir(), Path));
	}
	return Path;
}

UTexture2D* MCImages::Load(const FString& Path)
{
	if (Path.IsEmpty())
	{
		return nullptr;
	}
	if (const TWeakObjectPtr<UTexture2D>* Cached = Cache().Find(Path))
	{
		if (Cached->IsValid())
		{
			return Cached->Get();
		}
	}

	UTexture2D* Texture = nullptr;
	if (Path.StartsWith(TEXT("/Game/")) || Path.StartsWith(TEXT("/Engine/")))
	{
		Texture = LoadObject<UTexture2D>(nullptr, *Path);
	}
	else
	{
		const FString File = Resolve(Path);
		if (FPaths::FileExists(File))
		{
			Texture = FImageUtils::ImportFileAsTexture2D(File);
		}
		else
		{
			UE_LOG(LogMechaCare, Log, TEXT("Brak pliku obrazu: %s (uruchom 0b_Pobierz_obrazy.bat)"), *File);
		}
	}
	if (Texture)
	{
		Cache().Add(Path, Texture);
	}
	return Texture;
}
