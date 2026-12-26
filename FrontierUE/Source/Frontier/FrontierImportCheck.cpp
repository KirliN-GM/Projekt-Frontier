#include "FrontierCareer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierUnity.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

// Optional integration test. The export path must be supplied explicitly.
// Never call UFrontierCareer::Read() or load a real menu/settings save here.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierImportCheck, "Frontier.Data.ImportCopy",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierImportCheck::RunTest(const FString&)
{
    FString Path;
    if (!FParse::Value(FCommandLine::Get(), TEXT("FrontierImportCopy="), Path) || Path.IsEmpty())
    {
        AddInfo(TEXT("SKIPPED: No explicit FrontierImportCopy file. No player data accessed."));
        return true;
    }
    const int64 Size = IFileManager::Get().FileSize(*Path);
    if (Size < 0)
    {
        AddInfo(TEXT("SKIPPED: Optional profile copy not found. No player data accessed."));
        return true;
    }
    FString Body;
    if (!TestTrue(TEXT("Bounded UTF-8 Unity export"), Size > 0 && Size <= FrontierUnity::MaxBytes &&
        FPaths::GetExtension(Path).Equals(TEXT("json"), ESearchCase::IgnoreCase) &&
        FFileHelper::LoadFileToString(Body, *Path))) return false;
    FrontierUnity::FSnapshot Source;
    if (!TestTrue(TEXT("Read snapshot"), FrontierUnity::Read(Body, Source))) return false;

    const FString Base = FString(TEXT("FrontierImportQA_")) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A = Base + TEXT("_A"), B = Base + TEXT("_B");
    const FString JournalSlot=Base+TEXT("_Journal");
    if (!TestTrue(TEXT("Private temporary slots are unused"),
        !UGameplayStatics::DoesSaveGameExist(A, 0) && !UGameplayStatics::DoesSaveGameExist(B, 0) &&
        !UGameplayStatics::DoesSaveGameExist(JournalSlot,0))) return false;
    ON_SCOPE_EXIT
    {
        for (const FString& Slot : {A, B, JournalSlot})
            if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
                TestTrue(TEXT("Remove generated QA save"), UGameplayStatics::DeleteGameInSlot(Slot, 0));
    };

    auto* Draft = UFrontierCareer::ReadSlot(Base);
    if (!TestTrue(TEXT("Empty QA career"), Draft && Draft->CanImportUnity())) return false;
    TestFalse(TEXT("Reject a partial copy"), Draft->ImportUnity(Body.Left(Body.Len() / 2)));
    if (!TestTrue(TEXT("No changes after rejecting a partial copy"), Draft->CanImportUnity() &&
        !UGameplayStatics::DoesSaveGameExist(A, 0) && !UGameplayStatics::DoesSaveGameExist(B, 0))) return false;
    FrontierUnity::FSnapshot Options;
    if (!TestTrue(TEXT("Import once into empty QA slot"), Draft->ImportUnity(Body, &Options))) return false;
    auto* Saved = UFrontierCareer::ReadSlot(Base);
    if (!TestTrue(TEXT("Reload valid imported career"), Saved && !Saved->IsReadOnly() &&
        !Saved->UsedBackup() && Saved->Valid() && Saved->UnitySnapshot == Body && Saved->Revision == 1)) return false;
    TestFalse(TEXT("Refuse to overwrite imported progress"), Saved->ImportUnity(Body));
    TestTrue(TEXT("Preserve menu settings without applying them"), Options.Role == Source.Role &&
        Options.Avatar == Source.Avatar && Options.View == Source.View && Options.Quality == Source.Quality &&
        Options.Volume == Source.Volume && Options.bMusicMuted == Source.bMusicMuted &&
        Options.bEffectsMuted == Source.bEffectsMuted && Options.bVoicesMuted == Source.bVoicesMuted &&
        Options.bEnglish == Source.bEnglish && Options.bSwap == Source.bSwap && Options.bMeter == Source.bMeter &&
        Options.Nick == Source.Nick && Options.InboxRead == Source.InboxRead &&
        Options.InboxDeleted == Source.InboxDeleted && Options.NoticesRead == Source.NoticesRead);
    TestTrue(TEXT("All resources and both wallets"), Saved->GetCredits() == Source.Credits &&
        Saved->GetPremium() == Source.Premium && Saved->GetFragments() == Source.Fragments &&
        Saved->GetMaterials() == Source.Materials && Source.Materials.Num() == 6);
    for (int32 Role = 0; Role < Source.Classes.Num(); ++Role)
    {
        const auto& Data = Saved->ForRole(Role);
        const auto& Expected = Source.Classes[Role];
        TestTrue(TEXT("Class progression"), Data.ClassId == Role && Data.Level == Expected.Level &&
            Data.Experience == Expected.Experience && Data.Talents == Expected.Talents);
    }
    const auto& Items = Saved->GetItems();
    // At most one new starter per re-specialized class. Every source copy
    // retains its exact export index, even if its old mount became illegal.
    if (!TestTrue(TEXT("All source items retained, plus Breacher starter"), Items.Num()>Source.Items.Num() &&
        Items.Num()<=Source.Items.Num()+3 && Saved->EquippedAt(5,0)==Items.Num()-1 &&
        Saved->ForRole(5).Level==1 && Saved->ForRole(5).Talents==0)) return false;
    bool bMatch = true;
    for (int32 Index = 0; Index < Source.Items.Num(); ++Index)
    {
        const auto& Item = Items[Index];
        const auto& Original = Source.Items[Index];
        const FString Id = Original.ArmorType < 0 ? Original.Id :
            FString::Printf(TEXT("armor-%d-%d"), Original.ArmorType, Original.Weight);
        int32 Main=Original.MainMask|Original.ModuleMask,Side=Original.SideMask;
        if (Item.Slot()==0) for (int32 Role:{3,4})
        {
            const int32 Bit=1<<Role;
            if (!Item.FitsClass(Role)) { Main&=~Bit; Side&=~Bit; }
            else if (Original.SideMask & Bit)
            {
                if (Saved->EquippedAt(Role,0)==Index) { Main|=Bit; Side&=~Bit; }
            }
            else if (!Item.bPending && !Item.Grade && Item.Id==(Role==3?TEXT("Spectra"):TEXT("Cyclone")) &&
                Saved->EquippedAt(Role,0)==Index) Main|=Bit;
        }
        bMatch &= Item.InstanceId == FString::Printf(TEXT("unity-%d"), Index) && Item.Id == Id &&
            Item.ArmorType == Original.ArmorType && Item.Weight == Original.Weight &&
            Item.Grade == Original.Grade && Item.Stars == Original.Stars &&
            Item.RoleMask==Main && Item.SideMask==Side &&
            Item.Rank == Original.Rank && Item.Livery == Original.Livery &&
            Item.Fitting == Original.Fitting && Item.bFavorite == Original.bFavorite;
    }
    for (int32 Index=Source.Items.Num();Index<Items.Num();++Index)
    {
        const auto& Item=Items[Index];
        bMatch &= !Item.Grade && !Item.bPending &&
            ((Item.Id==TEXT("Spectra") && Item.InstanceId==TEXT("starter-v4-3")) ||
             (Item.Id==TEXT("Cyclone") && Item.InstanceId==TEXT("starter-v4-4")) ||
             (Item.Id==TEXT("Breach") && Item.InstanceId==TEXT("starter-5") && Item.RoleMask==32));
    }
    TestTrue(TEXT("Weapons, armor, modules, upgrades and active kits"), bMatch);
    if (!HasAnyErrors())
        AddInfo(TEXT("ImportCopy verified in isolated QA slots. No player slot used."));
    return !HasAnyErrors();
}
#endif
