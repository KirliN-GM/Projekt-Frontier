#include "FrontierGame.h"
#include "FrontierMobile.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

void AFrontierHUD::LoadGuide(int32 Entry)
{
    using namespace FrontierMobile::Guide;
    if (Entry<0 || Entry>=Columns*Rows) return;
    const bool Mobile=FrontierMobile::Enabled();
    const int32 Row=SourceRow(Entry,Mobile);
    if (GuideRow==Row) return;
    // Cache one complete strip of six cards, including the original gutters.
    // Serializing directly into the mip avoids a second full atlas on the heap.
    GuideRow=Row;
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(
        *(FPaths::ProjectContentDir()/TEXT("FrontierData/CreatureCards.bin"))));
    if (!Reader || Reader->TotalSize()!=AtlasBytes)
    {
        GuideAtlas=nullptr;
        return;
    }
    const int32 H=Height(Mobile), Bytes=4*Width*H;
    if (!GuideAtlas) GuideAtlas=UTexture2D::CreateTransient(Width,H,PF_B8G8R8A8);
    if (!GuideAtlas) return;
    auto& Mip=GuideAtlas->GetPlatformData()->Mips[0];
    Reader->Seek(Offset(Entry,Mobile));
    Mip.BulkData.Lock(LOCK_READ_WRITE);
    void* Pixels=Mip.BulkData.Realloc(Bytes);
    Reader->Serialize(Pixels,Bytes);
    Mip.BulkData.Unlock();
    if (Reader->IsError())
    {
        GuideAtlas=nullptr;
        return;
    }
    GuideAtlas->SRGB=true;
    GuideAtlas->UpdateResource();
#if WITH_DEV_AUTOMATION_TESTS
    if (Mobile)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_MOBILE_GUIDE row=%d entry=%d bytes=%d fullBytes=%d"),Row,Entry,Bytes,AtlasBytes);
    }
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierMobileBudgetTest, "Frontier.Data.MobileBudget",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierMobileBudgetTest::RunTest(const FString&)
{
    using namespace FrontierMobile;
    TestFalse(TEXT("Gameplay keeps the selected frame rate"),LimitDeck(60,false,false,8.,4.,8.));
    TestFalse(TEXT("First page and recent touch grace period"),LimitDeck(60,true,false,3.99,4.,8.));
    TestFalse(TEXT("User preference of 30 is not overridden"),LimitDeck(30,true,false,8.,4.,8.));
    TestTrue(TEXT("Untouched menu drops to 30"),IdleFPS==30 && LimitDeck(60,true,false,4.,4.,4.));
    TestFalse(TEXT("A held stick or slider wakes immediately"),LimitDeck(60,true,true,8.,4.,8.));
    TestFalse(TEXT("A keyboard input wakes immediately"),LimitDeck(60,true,false,8.,4.,.1));

    using namespace FrontierMobile::Guide;
    TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(
        *(FPaths::ProjectContentDir()/TEXT("FrontierData/CreatureCards.bin"))));
    if (!TestTrue(TEXT("Bestiary atlas available"),Reader && Reader->TotalSize()==AtlasBytes))return false;
    TestEqual(TEXT("One RGBA row on mobile"),Width*Height(true)*4,1572864);
    TestEqual(TEXT("Full desktop atlas"),Width*Height(false)*4,11010048);
    TArray<uint8> Strip;
    Strip.SetNumUninitialized(StripBytes);
    for (int32 Row : {0,4,6,3,2,5,1})
    {
        const int32 Entry=Row*Columns;
        TestEqual(TEXT("Desktop always uses the same atlas"),Offset(Entry,false),0);
        TestEqual(TEXT("Row offset"),Offset(Entry,true),Row*StripBytes);
        Reader->Seek(Offset(Entry,true));
        Reader->Serialize(Strip.GetData(),StripBytes);
        if (!TestFalse(TEXT("Compressed strip read"),Reader->IsError())) return false;
        for (int32 C=0;C<Columns;++C)
        {
            const int32 Card=Entry+C;
            TestEqual(TEXT("Same strip for all six cards"),SourceRow(Card,true),Row);
            const int32 Pixel=4*((Side/2)*Width+C*Side+Side/2);
            const int32 FullPixel=4*((Card/6*256+128)*1536+Card%6*256+128);
            TestEqual(TEXT("Same card alignment as desktop"),Offset(Card,true)+Pixel,FullPixel);
            uint32 Expected=0;
            Reader->Seek(FullPixel);
            Reader->Serialize(&Expected,4);
            TestTrue(TEXT("Exact card pixel"),!Reader->IsError() &&
                FMemory::Memcmp(Strip.GetData()+Pixel,&Expected,4)==0);
        }
    }
    return true;
}
#endif
