#include "Modules/ModuleManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#if WITH_EDITOR
#include "FrontierFinishAtlas.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

namespace FrontierSurfaceBake
{
    // Activated only by the explicit editor commandlet. Pack a true-colour
    // uncompressed Targa so importing never depends on a local Python package.
    static void Write()
    {
        using namespace FrontierFinishAtlas;
        const FString Directory=FPaths::ProjectSavedDir()/TEXT("Relief");
        IFileManager::Get().MakeDirectory(*Directory,true);
        const TCHAR* Names[]={TEXT("Machined"),TEXT("Woven"),TEXT("Shale"),
                              TEXT("Carapace"),TEXT("Deck"),TEXT("Ice")};
        static_assert(UE_ARRAY_COUNT(Names)==int(Finish::Count));
        constexpr int32 N=Resolution;
        for(int32 I=0;I<int32(UE_ARRAY_COUNT(Names));++I)
        {
            TArray<uint8> Image;
            Image.SetNumZeroed(18+4*N*N);
            Image[2]=2;
            Image[12]=Image[14]=uint8(N&255);
            Image[13]=Image[15]=uint8(N>>8);
            Image[16]=32;
            Image[17]=0x28;
            std::vector<Pixel> Pixels(N*N);
            Bake(Finish(I),N,Pixels.data());
            FMemory::Memcpy(Image.GetData()+18,Pixels.data(),4*N*N);
            const FString File=Directory/FString::Printf(TEXT("T_PF_%s.tga"),Names[I]);
            if(!FFileHelper::SaveArrayToFile(Image,*File))
            {
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_RELIEF failed %s"),*File);
                return;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_RELIEF baked 6 maps at %d"),N);
    }
}
#endif

class FFrontierGameModule final : public FDefaultGameModuleImpl
{
public:
    virtual void StartupModule() override
    {
        FDefaultGameModuleImpl::StartupModule();
#if WITH_EDITOR
        if(IsRunningCommandlet() && FParse::Param(FCommandLine::Get(),TEXT("FrontierBakeRelief")))
            FrontierSurfaceBake::Write();
#endif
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
