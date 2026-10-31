#include "Everlost.h"
#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogEverlost);

class FEverlostModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
		FDefaultGameModuleImpl::StartupModule();
		MarkMotionVectorSimulationRenderThreadSafe();
	}

private:
	/** Workaround for UE 5.8: marks r.MotionVectorSimulation as render-thread safe so the engine does not warn on startup. */
	static void MarkMotionVectorSimulationRenderThreadSafe()
	{
		IConsoleObject* MotionVectorCvar = IConsoleManager::Get().FindConsoleObject(TEXT("r.MotionVectorSimulation"));
		if (!MotionVectorCvar)
		{
			UE_LOG(LogEverlost, Verbose, TEXT("r.MotionVectorSimulation was not registered yet."));
			return;
		}

		const EConsoleVariableFlags ExistingFlags = MotionVectorCvar->GetFlags();
		if (((uint32)ExistingFlags & (uint32)ECVF_RenderThreadSafe) != 0)
		{
			return;
		}

		MotionVectorCvar->SetFlags((EConsoleVariableFlags)((uint32)ExistingFlags | (uint32)ECVF_RenderThreadSafe));
		UE_LOG(LogEverlost, Log, TEXT("Marked r.MotionVectorSimulation as ECVF_RenderThreadSafe for UE 5.8 startup."));
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FEverlostModule, Everlost, "Everlost");
