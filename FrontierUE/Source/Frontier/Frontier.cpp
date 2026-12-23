#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

class FFrontierGameModule final : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
#if PLATFORM_WINDOWS && !WITH_EDITOR
        // A roster pose is captured immediately after spawning its components.
        // Waiting for asynchronous PSO creation can leave the entire pilot out
        // of a one-shot capture. Keep precaching, but submit the meshes at once.
        if (FApp::CanEverRender())
        {
            if (IConsoleVariable* Strategy=IConsoleManager::Get().FindConsoleVariable(TEXT("r.PSOPrecache.ProxyCreationStrategy")))
            {
                Strategy->Set(0, ECVF_SetByProjectSetting);
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_PORTRAIT proxy=%d"),Strategy->GetInt());
            }
        }
#endif
    }
};

IMPLEMENT_PRIMARY_GAME_MODULE(FFrontierGameModule, Frontier, "Frontier");
