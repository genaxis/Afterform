#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"
#include "GameViewport_AF.generated.h"

/**
 * The game's viewport client: it hands typed characters (in the keyboard's own language, Cyrillic too) to the menu of the
 * first local player while it types a nickname (owner, 2026-11-09: profiles are named by their nickname). Set in
 * DefaultEngine.ini, [/Script/Engine.Engine] GameViewportClientClassName.
 */
UCLASS()
class AFTERFORM_API UGameViewport_AF : public UGameViewportClient
{
	GENERATED_BODY()

public:
	virtual bool InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character) override;
};
