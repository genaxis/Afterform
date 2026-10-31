#include "Afterform.h"
#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"

DEFINE_LOG_CATEGORY(LogAfterform);

class FAfterformModule : public FDefaultGameModuleImpl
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
			UE_LOG(LogAfterform, Verbose, TEXT("r.MotionVectorSimulation was not registered yet."));
			return;
		}

		const EConsoleVariableFlags ExistingFlags = MotionVectorCvar->GetFlags();
		if (((uint32)ExistingFlags & (uint32)ECVF_RenderThreadSafe) != 0)
		{
			return;
		}

		MotionVectorCvar->SetFlags((EConsoleVariableFlags)((uint32)ExistingFlags | (uint32)ECVF_RenderThreadSafe));
		UE_LOG(LogAfterform, Log, TEXT("Marked r.MotionVectorSimulation as ECVF_RenderThreadSafe for UE 5.8 startup."));
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FAfterformModule, Afterform, "Afterform");
