#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/**
 * Wczytywanie obrazów (JPG/PNG) w trakcie gry, bez importu do edytora.
 * Ścieżka względna (np. "Obrazy/chelmonski_bociany.jpg") liczona jest od folderu pluginu,
 * ścieżka zaczynająca się od "/Game/" lub "/Engine/" to zwykły asset Unreala.
 */
namespace MCImages
{
	MECHACAREUI_API UTexture2D* Load(const FString& Path);
	MECHACAREUI_API FString Resolve(const FString& Path);
}
