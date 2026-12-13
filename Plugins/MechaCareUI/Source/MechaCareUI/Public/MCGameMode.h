#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MCGameMode.generated.h"

/**
 * Tryb gry MechaCare: jako postać gracza używa AMCCharacter.
 * Ustaw go w Project Settings > Maps & Modes > Default GameMode
 * (wtedy działa we wszystkich mapach, także w lesie) albo w World Settings mapy.
 */
UCLASS()
class MECHACAREUI_API AMCGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMCGameMode();
};
