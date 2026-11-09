#include "UI/GameViewport_AF.h"

#include "Core/PlayerController_AF.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

bool UGameViewport_AF::InputChar(FViewport* InViewport, int32 ControllerId, TCHAR Character)
{
	const UWorld* ViewWorld = GetWorld();
	const UGameInstance* Instance = ViewWorld ? ViewWorld->GetGameInstance() : nullptr;
	if (APlayerController_AF* Player = Instance ? Cast<APlayerController_AF>(Instance->GetFirstLocalPlayerController()) : nullptr)
	{
		if (Player->HandleMenuChar(Character))
		{
			return true;
		}
	}
	return Super::InputChar(InViewport, ControllerId, Character);
}
