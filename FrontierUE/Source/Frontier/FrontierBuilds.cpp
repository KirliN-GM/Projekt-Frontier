#include "FrontierCareer.h"
#include "FrontierData.h"
#include "FrontierTraining.h"
#include "FrontierUnity.h"

bool UFrontierCareer::ValidBuilds() const
{
    if (Builds.IsEmpty()) return true;
    if (Builds.Num()!=ClassCount*BuildsPerRole) return false;
    for (const auto& Kit:Builds)
    {
        if (Kit.Serials.IsEmpty() && !Kit.Talents) continue;
        if (Kit.Serials.Num()!=FFrontierBuildInfo::Mounts || Kit.Talents<0 || Kit.Talents>4095) return false;
        for (const auto& Serial:Kit.Serials) if (Serial.Len()>64) return false;
    }
    // Missing copies are a problem for a particular loadout, never a reason to discard the career.
    return true;
}

void UFrontierCareer::RestoreBuilds(const FrontierUnity::FSnapshot& Source)
{
    if (Source.Classes.Num()!=FrontierUnity::ExportClassCount || !Builds.IsEmpty()) return;
    Builds.SetNum(ClassCount*BuildsPerRole);
    for (int32 Id=0;Id<Source.Items.Num();++Id)
    {
        const auto& Part=Source.Items[Id];
        if (!(Part.MainMask|Part.ModuleMask|Part.SideMask|Part.ParkedMain|Part.ParkedSide)) continue;
        FFrontierItem Item;
        Item.Id=Part.Id;
        Item.ArmorType=Part.ArmorType;
        const int32 Mount=Item.Slot();
        if (Mount<0 || Mount>=FFrontierBuildInfo::Side) continue;
        // The index is the original Unity export position. UE may have since consumed unrelated items.
        const FString Serial=FString::Printf(TEXT("unity-%d"),Id);
        for (int32 Role=0;Role<FrontierUnity::ExportClassCount;++Role)
        {
            const auto& Track=Source.Classes[Role];
            for (int32 Slot=0;Slot<BuildsPerRole;++Slot)
            {
                const int32 Bit=1<<(Role+(Slot==Track.ActiveBuild?0:(Slot+1)*FrontierUnity::ExportClassCount));
                const bool Main=((Part.MainMask|Part.ModuleMask|Part.ParkedMain)&Bit)!=0;
                const bool Side=((Part.SideMask|Part.ParkedSide)&Bit)!=0;
                if (!Main && !Side) continue;
                auto& Kit=Builds[Role*BuildsPerRole+Slot];
                if (Kit.Serials.IsEmpty()) Kit.Serials.SetNum(FFrontierBuildInfo::Mounts);
                Kit.Talents=Track.Talents;
                FString& Dest=Kit.Serials[Side?FFrontierBuildInfo::Side:Mount];
                // Ambiguous legacy data must never silently select an arbitrary copy.
                Dest=Dest.IsEmpty()?Serial:FString(TEXT("unity-conflict"));
            }
        }
    }
}

void UFrontierCareer::IndexBuilds() const
{
    if (IndexedBuilds==Revision) return;
    Reserved.Reset();
    SerialIndex.Reset();
    for (const auto& Kit:Builds)
        for (const auto& Serial:Kit.Serials) if (!Serial.IsEmpty()) Reserved.Add(Serial);
    if (!Reserved.IsEmpty()) for (int32 N=0;N<Items.Num();++N)
        if (Reserved.Contains(Items[N].InstanceId)) SerialIndex.Add(Items[N].InstanceId,N);
    IndexedBuilds=Revision;
}

bool UFrontierCareer::InBuild(int32 Index) const
{
    IndexBuilds();
    return Items.IsValidIndex(Index) && Reserved.Contains(Items[Index].InstanceId);
}

FFrontierBuildInfo UFrontierCareer::InspectBuild(int32 Role,int32 Slot,FFrontierClass* Preview) const
{
    FFrontierBuildInfo Info;
    if (!Tracks.IsValidIndex(Role) || Slot<0 || Slot>=BuildsPerRole || Builds.IsEmpty()) return Info;
    const auto& Kit=Builds[Role*BuildsPerRole+Slot];
    if (Kit.Serials.Num()!=Info.Mounts) return Info;
    IndexBuilds();
    Info.bSaved=true;
    Info.Talents=Kit.Talents;
    const auto& Track=Tracks[Role];
    if (!FrontierTraining::Valid(Track.Level,Info.Talents)) ++Info.Locked;
    for (int32 Mount=0;Mount<Info.Mounts;++Mount)
    {
        const FString& Serial=Kit.Serials[Mount];
        if (Serial.IsEmpty()) continue;
        const int32* Found=SerialIndex.Find(Serial);
        if (!Found) { ++Info.Missing; continue; }
        const int32 Id=*Found;
        const auto& Item=Items[Id];
        const int32 ExpectedSlot=Mount==Info.Side?0:Mount;
        if (Item.bPending || Item.Slot()!=ExpectedSlot || !Item.FitsClass(Role) ||
            Item.RequiredLevel>Track.Level || Info.Equipment.Contains(Id))
        {
            ++Info.Locked;
            continue;
        }
        if (Mount==Info.Side) Info.SideIndex=Id;
        else
        {
            Info.Equipment.Add(Id);
            if (!Mount) Info.MainIndex=Id;
            else if (Item.ArmorType>=0) ++Info.Armor;
            else ++Info.Modules;
        }
    }
    if (Info.MainIndex<0 && Info.SideIndex>=0) ++Info.Locked;
    if (!Info.Ready()) return Info;
    EquippedAt(Role,INDEX_NONE);
    // Use inventory order for the same floating-point calculation as the live loadout.
    Info.Equipment.Sort();
    Info.bActive=Kit.Talents==Track.Talents && Worn[Role].Num()==Info.Equipment.Num() && SecondaryAt(Role)==Info.SideIndex;
    for (int32 N=0;Info.bActive && N<Info.Equipment.Num();++N)
        Info.bActive=Worn[Role][N]==Info.Equipment[N];
    if (Preview && Preview->Id==Role) CalculateLoadout(Role,*Preview,INDEX_NONE,nullptr,&Info);
    return Info;
}

bool UFrontierCareer::ChangeBuild(int32 Role,int32 Slot,int32 Operation,int64 Expected)
{
    if (bReadOnly || Revision!=Expected || !Tracks.IsValidIndex(Role) || Slot<0 || Slot>=BuildsPerRole) return false;
    auto& Track=Tracks[Role];
    if (Operation==SaveBuild || Operation==ClearBuild)
    {
        const int32 Key=Role*BuildsPerRole+Slot;
        if (Operation==ClearBuild && (Builds.IsEmpty() || Builds[Key].Serials.IsEmpty())) return false;
        FFrontierBuild Draft;
        if (Operation==SaveBuild)
        {
            Draft.Talents=Track.Talents;
            Draft.Serials.SetNum(FFrontierBuildInfo::Mounts);
            for (const auto& Item:Items)
            {
                if (Item.IsEquipped(Role)) Draft.Serials[Item.Slot()]=Item.InstanceId;
                if (Item.IsSecondary(Role)) Draft.Serials[FFrontierBuildInfo::Side]=Item.InstanceId;
            }
            if (Draft.Serials[0].IsEmpty() && !Draft.Serials[FFrontierBuildInfo::Side].IsEmpty()) return false;
        }
        const bool First=Builds.IsEmpty();
        if (First) Builds.SetNum(ClassCount*BuildsPerRole);
        Swap(Builds[Key],Draft);
        if (Store()) return true;
        Swap(Builds[Key],Draft);
        if (First) Builds.Reset();
        return false;
    }
    const int32 Previous=Track.Talents;
    if (Operation==ResetTalents)
    {
        if (!Previous) return false;
        Track.Talents=0;
        if (Store()) return true;
        Track.Talents=Previous;
        return false;
    }
    if (Operation!=EquipBuild) return false;
    const auto Target=InspectBuild(Role,Slot);
    if (!Target.Ready()) return false;
    if (Target.bActive) return true;
    const auto Prior=Worn[Role];
    const int32 Side=SecondaryAt(Role), Bit=1<<Role;
    for (int32 Id:Prior) Items[Id].RoleMask&=~Bit;
    if (Side>=0) Items[Side].SideMask&=~Bit;
    for (int32 Id:Target.Equipment) Items[Id].RoleMask|=Bit;
    if (Target.SideIndex>=0) Items[Target.SideIndex].SideMask|=Bit;
    Track.Talents=Target.Talents;
    if (Store()) return true;
    for (int32 Id:Target.Equipment) Items[Id].RoleMask&=~Bit;
    if (Target.SideIndex>=0) Items[Target.SideIndex].SideMask&=~Bit;
    for (int32 Id:Prior) Items[Id].RoleMask|=Bit;
    if (Side>=0) Items[Side].SideMask|=Bit;
    Track.Talents=Previous;
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierBuildTest, "Frontier.Data.Builds",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierBuildTest::RunTest(const FString&)
{
    using C=UFrontierCareer;
    const FString Root=FString(TEXT("BuildQA_"))+FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A=Root+TEXT("_A"),B=Root+TEXT("_B");
    const FString JournalSlot=Root+TEXT("_Journal");
    if (UGameplayStatics::DoesSaveGameExist(A,0) || UGameplayStatics::DoesSaveGameExist(B,0) ||
        UGameplayStatics::DoesSaveGameExist(JournalSlot,0)) return false;
    ON_SCOPE_EXIT
    {
        for (const FString& Slot:{A,B,JournalSlot}) if (UGameplayStatics::DoesSaveGameExist(Slot,0))
            TestTrue(TEXT("Remove isolated build fixture"),UGameplayStatics::DeleteGameInSlot(Slot,0));
    };
    auto* Pilot=C::ReadSlot(Root);
    if (!TestTrue(TEXT("Fresh inventory"),Pilot && Pilot->Items.Num()==6 && !Pilot->IsReadOnly())) return false;
    for (int32 Role=0;Role<6;++Role)
    {
        auto Copy=Pilot->Items[Role];
        Copy.RoleMask=0;
        Copy.InstanceId=FString::Printf(TEXT("twin-%d"),Role);
        Pilot->Items.Add(Copy);
        Pilot->Tracks[Role].Level=10;
    }
    FFrontierItem Accessory;
    Accessory.Id=TEXT("Magazine-002");
    Accessory.InstanceId=TEXT("mag");
    Pilot->Items.Add(Accessory);
    FFrontierItem Armor;
    Armor.Id=TEXT("armor-0-2");
    Armor.InstanceId=TEXT("helmet");
    Armor.ArmorType=0;
    Armor.Weight=2;
    Pilot->Items.Add(Armor);
    if (!TestTrue(TEXT("Validate synthetic stash"),Pilot->Store())) return false;
    auto Change=[&](int32 Role,int32 Slot,int32 Op)
    {
        return Pilot->ChangeBuild(Role,Slot,Op,Pilot->CurrentRevision());
    };
    TestFalse(TEXT("Unknown class"),Change(6,0,C::SaveBuild));
    TestFalse(TEXT("Unknown slot"),Change(1,3,C::SaveBuild));
    TestFalse(TEXT("No empty restore"),Change(0,0,C::EquipBuild));
    TestFalse(TEXT("Reject stale dialog"),Pilot->ChangeBuild(0,0,C::SaveBuild,0));
    for (int32 Role=0;Role<6;++Role)
    {
        if (!TestTrue(TEXT("A keeps original primary and no other slots"),Change(Role,0,C::SaveBuild) &&
            Pilot->ToggleSecondary(Role,Role+6) && Pilot->Train(Role,0) && Pilot->ToggleItem(Role,12))) return false;
        if (Role>=4 && !TestTrue(TEXT("Equip armor"),Pilot->ToggleItem(Role,13))) return false;
        if (!TestTrue(TEXT("B with secondary, modules and talents"),Change(Role,1,C::SaveBuild) &&
            Pilot->ToggleItem(Role,Role+6) && Change(Role,2,C::ResetTalents) && Pilot->Train(Role,3) &&
            Change(Role,2,C::SaveBuild))) return false;
    }
    Pilot=C::ReadSlot(Root);
    if (!TestTrue(TEXT("All eighteen builds persist"),Pilot->Builds.Num()==18 && Pilot->GetItems().Num()==14)) return false;
    for (int32 Role=0;Role<6;++Role)
    {
        TestTrue(TEXT("C reverses the two identical copies"),Pilot->InspectBuild(Role,2).bActive &&
            Pilot->SecondaryAt(Role)==Role && Pilot->EquippedAt(Role,0)==Role+6 && Pilot->ForRole(Role).Talents==64);
        FFrontierClass Live;
        Live.Id=Role; Live.HP=100; Live.Hit=25; Live.Rate=5;
        auto Before=Live;
        const auto Preview=Pilot->InspectBuild(Role,1,&Before);
        TestTrue(TEXT("Preview never equips"),Preview.Ready() && Preview.Modules==1 && Preview.Armor==(Role>=4?1:0) &&
            Preview.MainIndex==Role && Preview.SideIndex==Role+6 && Pilot->InspectBuild(Role,2).bActive);
        TestTrue(TEXT("B restores exact primary, secondary and talents"),Change(Role,1,C::EquipBuild) &&
            Pilot->SecondaryAt(Role)==Role+6 && Pilot->EquippedAt(Role,0)==Role && Pilot->ForRole(Role).Talents==1);
        Pilot->ApplyLoadout(Role,Live);
        TestTrue(TEXT("Stat comparison matches equipped gear"),Before.HP==Live.HP && Before.Hit==Live.Hit &&
            Before.Capacity==Live.Capacity && Before.Armor==Live.Armor && Before.Speed==Live.Speed && Before.Rate==Live.Rate);
        TestTrue(TEXT("Empty slots remove previous mounts"),Change(Role,0,C::EquipBuild) && Pilot->InspectBuild(Role,0).bActive &&
            Pilot->SecondaryAt(Role)==INDEX_NONE && Pilot->ForRole(Role).Talents==0 && Pilot->Worn[Role].Num()==1);
        TestTrue(TEXT("Protect parked copy from workshop"),Pilot->Quote(Role,Role+6,FrontierForge::Recycle,0).Reason==FrontierForge::InPreset);
    }
    auto* Stale=C::ReadSlot(Root);
    if (!TestTrue(TEXT("Clear then overwrite without consuming gear"),Change(0,2,C::ClearBuild) && !Pilot->InspectBuild(0,2).bSaved &&
        Change(0,1,C::SaveBuild) && !Pilot->InBuild(6) && Pilot->GetItems().Num()==14)) return false;
    TestTrue(TEXT("Stale load rolls back talents, primary, secondary and module"),
        !Stale->ChangeBuild(4,2,C::EquipBuild,Stale->CurrentRevision()) && Stale->InspectBuild(4,0).bActive &&
        Stale->Items[4].IsEquipped(4) && !Stale->Items[10].IsEquipped(4) && !Stale->Items[12].IsEquipped(4));
    auto& Last=Pilot->Builds[14];
    Last.Serials[0]=TEXT("missing");
    const auto Original=Pilot->CurrentRevision();
    TestTrue(TEXT("Missing copy is never substituted"),Pilot->InspectBuild(4,2).Missing==1 && !Change(4,2,C::EquipBuild));
    Last.Serials[0]=Pilot->Items[0].InstanceId;
    TestTrue(TEXT("Class mismatch"),!Change(4,2,C::EquipBuild));
    Last.Serials[0]=Pilot->Items[10].InstanceId;
    Last.Talents=4095;
    TestTrue(TEXT("Talent budget checked before any changes"),!Change(4,2,C::EquipBuild) &&
        Pilot->CurrentRevision()==Original && Pilot->InspectBuild(4,0).bActive);
    Last.Talents=64;
    Pilot->Items[10].RequiredLevel=11;
    TestTrue(TEXT("Level gate prevents partial load"),!Change(4,2,C::EquipBuild) && Pilot->InspectBuild(4,0).bActive);
    return !HasAnyErrors();
}
#endif
