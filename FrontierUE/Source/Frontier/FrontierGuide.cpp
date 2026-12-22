#include "FrontierGame.h"
#include "Engine/Texture2D.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

void AFrontierHUD::LoadGuide()
{
    if (GuideAtlas) return;
    constexpr int32 W=256*6,H=256*7;
    TArray<uint8> Bytes;
    if (!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("FrontierData/CreatureCards.bin"))) ||
        Bytes.Num()!=W*H*4) return;
    GuideAtlas=UTexture2D::CreateTransient(W,H,PF_B8G8R8A8);
    if (!GuideAtlas) return;
    auto& Mip=GuideAtlas->GetPlatformData()->Mips[0];
    void* Pixels=Mip.BulkData.Lock(LOCK_READ_WRITE);
    FMemory::Memcpy(Pixels,Bytes.GetData(),Bytes.Num());
    Mip.BulkData.Unlock();
    GuideAtlas->SRGB=true;
    GuideAtlas->UpdateResource();
}
