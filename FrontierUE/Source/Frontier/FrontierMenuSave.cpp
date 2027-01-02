#include "FrontierMenuSave.h"
#include "FrontierCallsign.h"
#include "FrontierVoiceIds.h"
#include "FrontierPlaylist.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Guid.h"
#endif

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
bool UFrontierMenuSave::IsNicknameProbe()
{
    FString Sandbox;
    return FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchNick")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierMenuTest")) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierTouchAudit")) &&
        FParse::Value(FCommandLine::Get(),TEXT("UserDir="),Sandbox) &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),Sandbox);
}
#endif

namespace
{
    FString FrontierMenuSlot()
    {
#if !UE_BUILD_SHIPPING
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
        if (UFrontierMenuSave::IsNicknameProbe()) return TEXT("FrontierNickMenuQA");
#endif
        if (FParse::Param(FCommandLine::Get(), TEXT("FrontierStickTest"))) return TEXT("FrontierStickTest");
        if (FParse::Param(FCommandLine::Get(), TEXT("FrontierLobbyTest"))) return TEXT("FrontierLobbyTest");
        if (FParse::Param(FCommandLine::Get(), TEXT("FrontierMenuTest")))
            return TEXT("FrontierMenuTest");
#endif
        return TEXT("FrontierMenu");
    }

    // Both reading and stale-writer checks must accept a real pre-retirement
    // slot. Do not write during migration or relax validation of other fields.
    UFrontierMenuSave* LoadMenuPreferences(const FString& Slot)
    {
        auto* Saved=Cast<UFrontierMenuSave>(UGameplayStatics::LoadGameFromSlot(Slot,0));
        if (Saved) Saved->Map=FrontierMissions::FromSave(Saved->Map);
        return Saved;
    }
}

bool UFrontierMenuSave::SetFirstNick(const FString& Value)
{
    if (!Nick.IsEmpty() || !FrontierCallsign::Valid(Value)) return false;
    Nick=Value;
    return true;
}

bool UFrontierMenuSave::SaveNickname(const FString& Value)
{
    return SaveNicknameSlot(FrontierMenuSlot(),Value);
}

bool UFrontierMenuSave::SaveNicknameSlot(const FString& Slot,const FString& Value)
{
    if (!FrontierCallsign::Valid(Value)) return false;
    if (Nick.Equals(Value,ESearchCase::CaseSensitive)) return true;
    if (NickRevision==MAX_int64) return false;
    const FString Original=Nick;
    Nick=Value;
    ++NickRevision;
    if (Slot==TEXT("FrontierMenuTest") ? Write() : WriteSlot(Slot,&Original)) return true;
    Nick=Original;
    --NickRevision;
    return false;
}

bool UFrontierMenuSave::HasValidSettings() const
{
    const auto Center=[](double X,double Y)
    {
        return (X==-1.f && Y==-1.f) || (X>=0 && X<=1 && Y>=0 && Y<=1);
    };
    const auto ValidHud=[&](const auto& Layout)
    {
        if (!Layout.HudCenters.IsEmpty() && Layout.HudCenters.Num()!=9) return false;
        if (!Layout.HudSizes.IsEmpty() && Layout.HudSizes.Num()!=9) return false;
        for (int32 Percent:Layout.HudSizes)
            if (Percent<75 || Percent>150 || Percent%5!=0) return false;
        for (const auto& Point:Layout.HudCenters)
            if (!Center(Point.X,Point.Y)) return false;
        return Layout.MoveSensitivity>=50 && Layout.MoveSensitivity<=200 &&
            Layout.AimSensitivity>=50 && Layout.AimSensitivity<=200 &&
            Layout.StickOpacity>=25 && Layout.StickOpacity<=100 &&
            Layout.ButtonOpacity>=25 && Layout.ButtonOpacity<=100 &&
            Center(Layout.StickLX,Layout.StickLY) && Center(Layout.StickRX,Layout.StickRY) &&
            Layout.StickLSize>=.75f && Layout.StickLSize<=2.f && Layout.StickRSize>=.75f && Layout.StickRSize<=2.f;
    };
    if (ActiveHudProfile<0 || ActiveHudProfile>2 || !ValidHud(*this)) return false;
    for (const auto& Layout:OtherHudProfiles)
        if (!ValidHud(Layout)) return false;
    return TopCameraCm>=MinTopCm && TopCameraCm<=MaxTopCm && Quality>=0 && Quality<=3 && MusicLevel>=0 && MusicLevel<=100 && EffectsLevel>=0 && EffectsLevel<=100
        && FrontierPlaylist::Valid(MusicTrack)
        && DialogueLevel>=0 && DialogueLevel<=100 && AimPriority>=0 && AimPriority<4
        && BatteryMode>=0 && BatteryMode<=2
        && FrontierPilotVoice::ValidVoice(PilotVoice)
        && InboxRead>=0 && InboxRead<=3 && InboxDeleted>=0 && InboxDeleted<=3 && NoticesRead>=0 && NoticesRead<=7
        && NickRevision>=0 && (Nick.IsEmpty() || (Nick.Len()>=3 && Nick.Len()<=20))
        && Version == CurrentVersion && ViewMode >= 0 && ViewMode <= 2 && Portrait >= 0 && Portrait < 24 && Role >= 0 && Role < 6
        && FrontierMissions::Playable(Map) && (FrameRate == 30 || FrameRate == 60);
}

UFrontierMenuSave* UFrontierMenuSave::Read()
{
    const auto Slot=FrontierMenuSlot();
    return Slot==TEXT("FrontierMenuTest")?NewObject<UFrontierMenuSave>():ReadSlot(Slot);
}

UFrontierMenuSave* UFrontierMenuSave::ReadSlot(const FString& Slot)
{
    if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
    {
        auto* Saved = LoadMenuPreferences(Slot);
        if (Saved && Saved->HasValidSettings()) return Saved;
    }
    return NewObject<UFrontierMenuSave>();
}

bool UFrontierMenuSave::Write()
{
    const auto Slot=FrontierMenuSlot();
    if (Slot!=TEXT("FrontierMenuTest")) return WriteSlot(Slot);
    TArray<uint8> Bytes;
    if (!HasValidSettings() || !UGameplayStatics::SaveGameToMemory(this,Bytes)) return false;
    const auto* Loaded=Cast<UFrontierMenuSave>(UGameplayStatics::LoadGameFromMemory(Bytes));
    return Loaded && Loaded->HasValidSettings();
}

bool UFrontierMenuSave::WriteSlot(const FString& Slot,const FString* ExpectedNick)
{
    if (!HasValidSettings()) return false;
    // Recheck the stored version even when this object was created before another build wrote it.
    if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
    {
        const auto* Saved = LoadMenuPreferences(Slot);
        if (!Saved || !Saved->HasValidSettings()) return false;
        // Compare both the original spelling and revision, including A -> B -> A.
        // Ordinary preference writes may seed an empty legacy slot, never rename it.
        if (ExpectedNick)
        {
            if (Saved->NickRevision!=NickRevision-1 || !Saved->Nick.Equals(*ExpectedNick,ESearchCase::CaseSensitive) ||
                !FrontierCallsign::Valid(Nick)) return false;
        }
        else if (Saved->NickRevision!=NickRevision || (!Saved->Nick.Equals(Nick,ESearchCase::CaseSensitive) &&
            (!Saved->Nick.IsEmpty() || !FrontierCallsign::Valid(Nick)))) return false;
    }
    else if (!Nick.IsEmpty() && !FrontierCallsign::Valid(Nick)) return false;
    return UGameplayStatics::SaveGameToSlot(this, Slot, 0);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierMenuSaveTest, "Frontier.Data.MenuSave",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierMenuSaveTest::RunTest(const FString&)
{
    const FString Slot = FString(TEXT("FrontierMenuQA_")) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    if (UGameplayStatics::DoesSaveGameExist(Slot, 0))
    {
        AddError(TEXT("Menu test slot already exists"));
        return false;
    }
    auto* Defaults = UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("First launch"), Defaults->Role == 4 && Defaults->Map == 1 && Defaults->FrameRate == 60
        && Defaults->HudSizes.IsEmpty() && Defaults->BatteryMode==1 && !Defaults->bAdaptiveResolution && Defaults->Quality==3
        && Defaults->ActiveHudProfile==0 && Defaults->MusicTrack==0
        && Defaults->TopCameraCm==1200.f && Defaults->ViewMode == 0 && !Defaults->bSwap && !Defaults->bEnglish && !Defaults->bMuted
        && Defaults->bAutoAim && Defaults->PilotVoice==0 && Defaults->StickLSize==1.5f && Defaults->StickRSize==1.f);
    for (const TCHAR* Bad : {TEXT("XY"),TEXT("123456789012345678901"),TEXT(" Vega"),TEXT("Vega "),TEXT("Ve ga"),
        TEXT("V_ega"),TEXT("Ve-ga"),TEXT("V.e"),TEXT("Ve\nga"),TEXT("Ve\tga"),TEXT("Ve\u200Bga"),
        TEXT("Ve\u00A0ga"),TEXT("Ve\u2605ga"),TEXT("V!3")})
        TestFalse(TEXT("Reject malformed nickname"),Defaults->SetFirstNick(Bad));
    TestTrue(TEXT("Numeric, maximum and mixed Polish names"),FrontierCallsign::Valid(TEXT("007")) &&
        FrontierCallsign::Valid(TEXT("12345678901234567890")) && FrontierCallsign::Valid(TEXT("9ŁóDŹ3")));
    TestTrue(TEXT("Preserve spelling and leading digits"),Defaults->SetFirstNick(TEXT("9V3gA2")));
    TestFalse(TEXT("Import cannot override an existing name"),Defaults->SetFirstNick(TEXT("Nova")));
    Defaults->MusicLevel=0; Defaults->EffectsLevel=72; Defaults->Quality=3;
    Defaults->MusicTrack=FrontierPlaylist::Count-1;
    Defaults->InboxRead=1; Defaults->NoticesRead=4;
    Defaults->Portrait = 18;
    Defaults->Role = 0;
    Defaults->Map = 1;
    Defaults->FrameRate = 30;
    Defaults->ViewMode = 2;
    Defaults->TopCameraCm=1037.5f;
    Defaults->bSwap = Defaults->bEnglish = Defaults->bMuted = true;
    TestTrue(TEXT("Store preferences"), Defaults->WriteSlot(Slot));
    auto* Saved = UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("Reload preferences"), Saved->Portrait == 18 && Saved->Role == 0 && Saved->Map == 1 && Saved->FrameRate == 30
        && Saved->TopCameraCm==1037.5f && Saved->ViewMode == 2 && Saved->bSwap && Saved->bEnglish && Saved->bMuted);

    TestTrue(TEXT("Independent channels, account and quality"),Saved->MusicLevel==0 && Saved->EffectsLevel==72
        && Saved->Quality==3 && Saved->Nick.Equals(TEXT("9V3gA2"),ESearchCase::CaseSensitive) && Saved->Unread()==1 && Saved->NoticesRead==4);
    {
        const TGuardValue<FString> Changed(Saved->Nick,TEXT("9v3ga2"));
        TestFalse(TEXT("No recasing from a stale writer"),Saved->WriteSlot(Slot));
    }
    auto* PriorName=UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("Recase an existing name then reload"),Saved->SaveNicknameSlot(Slot,TEXT("9v3ga2")) &&
        UFrontierMenuSave::ReadSlot(Slot)->Nick.Equals(TEXT("9v3ga2"),ESearchCase::CaseSensitive));
    TestTrue(TEXT("Multiple renames, including a return to the original name"),
        Saved->SaveNicknameSlot(Slot,TEXT("01Żmija")) && Saved->SaveNicknameSlot(Slot,TEXT("9V3gA2")) &&
        Saved->NickRevision==3 && Saved->SaveNicknameSlot(Slot,TEXT("9V3gA2")) && Saved->NickRevision==3);
    TestTrue(TEXT("Stale settings and stale rename cannot roll back a newer name revision"),
        !PriorName->WriteSlot(Slot) && !PriorName->SaveNicknameSlot(Slot,TEXT("Pilot77")) &&
        PriorName->NickRevision==0 && PriorName->Nick.Equals(TEXT("9V3gA2"),ESearchCase::CaseSensitive));
    for (const TCHAR* Bad : {TEXT(""),TEXT("12"),TEXT("Bad_1"),TEXT("A B"),TEXT("7Łódź ")})
        TestFalse(TEXT("Invalid rename"),Saved->SaveNicknameSlot(Slot,Bad));
    auto* Renamed=UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("Name changes keep other settings"),Renamed->NickRevision==3 && Renamed->Portrait==18 &&
        Renamed->Role==0 && Renamed->bEnglish && Renamed->Nick.Equals(TEXT("9V3gA2"),ESearchCase::CaseSensitive));
    TestEqual(TEXT("Restore selected track even when muted"),Saved->MusicTrack,FrontierPlaylist::Count-1);
    Saved->MusicTrack=FrontierPlaylist::Count;
    TestFalse(TEXT("Reject unknown music track"),Saved->WriteSlot(Slot));
    Saved->MusicTrack=-1;
    TestFalse(TEXT("Reject negative music track"),Saved->WriteSlot(Slot));
    Saved->MusicTrack=0;
    Saved->InboxDeleted=2;
    TestEqual(TEXT("Deleted mail is not unread"),Saved->Unread(),0);
    Saved->EffectsLevel=101;
    TestFalse(TEXT("Reject invalid gain"),Saved->WriteSlot(Slot));
    Saved->EffectsLevel=72;
    Saved->ViewMode = 3;
    TestFalse(TEXT("Reject unknown camera"), Saved->WriteSlot(Slot));
    Saved->ViewMode = 0;
    Saved->Role = 5;
    TestTrue(TEXT("Select Breacher"), Saved->WriteSlot(Slot));
    TestEqual(TEXT("Restore Breacher on restart"), UFrontierMenuSave::ReadSlot(Slot)->Role, 5);
    Saved->Role = 6;
    TestFalse(TEXT("Reject unknown pilot"), Saved->WriteSlot(Slot));
    Saved->Role = 3;
    Saved->Map = 2;
    Saved->bAutoAim=false;
    Saved->PilotVoice=1;
    Saved->StickLX=.18f; Saved->StickLY=.62f; Saved->StickRX=.84f; Saved->StickRY=.71f;
    Saved->StickLSize=.85f; Saved->StickRSize=1.35f;
    Saved->HudCenters.Init(FVector2D(-1.,-1.),9);
    Saved->HudCenters[3]=FVector2D(.74,.37);
    Saved->HudSizes={75,80,85,90,100,115,125,140,150};
    Saved->BatteryMode=2;
    Saved->bAdaptiveResolution=false;
    Saved->ActiveHudProfile=1;
    Saved->OtherHudProfiles[0].ButtonOpacity=35;
    Saved->OtherHudProfiles[1].HudSizes={150,110,85,120,105,115,125,140,90};
    Saved->MoveSensitivity=170; Saved->AimSensitivity=55;
    Saved->StickOpacity=30; Saved->ButtonOpacity=75;
    Saved->DialogueLevel=65; Saved->bCrewReplies=false; Saved->AimPriority=3;
    TestTrue(TEXT("Save Pro and custom layout"),Saved->WriteSlot(Slot));
    const auto* Layout=UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("Independent HUD positions, controls, dialogue and targeting persisted"),
        Layout->HudSizes==Saved->HudSizes && Layout->BatteryMode==2 && !Layout->bAdaptiveResolution &&
        Layout->ActiveHudProfile==1 && Layout->OtherHudProfiles[0].ButtonOpacity==35 &&
        Layout->OtherHudProfiles[1].HudSizes==Saved->OtherHudProfiles[1].HudSizes &&
        Layout->HudCenters==Saved->HudCenters && Layout->MoveSensitivity==170 && Layout->AimSensitivity==55 &&
        Layout->StickOpacity==30 && Layout->ButtonOpacity==75 && Layout->DialogueLevel==65 &&
        !Layout->bCrewReplies && Layout->AimPriority==3);
    Saved->HudCenters[3].Y=2.;
    TestFalse(TEXT("Reject positions outside the screen"), Saved->HasValidSettings());
    Saved->HudCenters.Reset();
    Saved->HudSizes[3]=151;
    TestFalse(TEXT("Reject oversized control"), Saved->HasValidSettings());
    Saved->HudSizes[3]=74;
    TestFalse(TEXT("Reject undersized control"), Saved->HasValidSettings());
    Saved->HudSizes[3]=103;
    TestFalse(TEXT("Reject invalid size step"), Saved->HasValidSettings());
    Saved->HudSizes.SetNum(8);
    TestFalse(TEXT("Reject incomplete HUD sizes"), Saved->HasValidSettings());
    Saved->HudSizes.Reset();
    Saved->BatteryMode=3;
    TestFalse(TEXT("Reject unknown battery mode"), Saved->HasValidSettings());
    Saved->BatteryMode=0;
    Saved->ActiveHudProfile=3;
    TestFalse(TEXT("Reject unknown profile"),Saved->HasValidSettings());
    Saved->ActiveHudProfile=0;
    Saved->OtherHudProfiles[0].ButtonOpacity=0;
    TestFalse(TEXT("Validate inactive profile opacity"),Saved->HasValidSettings());
    Saved->OtherHudProfiles[0].ButtonOpacity=100;
    Saved->OtherHudProfiles[1].HudSizes[2]=0;
    TestFalse(TEXT("Validate inactive profile sizes"),Saved->HasValidSettings());
    Saved->OtherHudProfiles[1].HudSizes.Reset();
    TestTrue(TEXT("Legacy layout and unrestricted battery mode"), Saved->HasValidSettings());
    Saved->AimPriority=4;
    TestFalse(TEXT("Reject invalid priority"),Saved->HasValidSettings());
    Saved->AimPriority=0;
    Saved->DialogueLevel=-1;
    TestFalse(TEXT("Reject invalid dialogue gain"),Saved->HasValidSettings());
    Saved->DialogueLevel=0;
    TestTrue(TEXT("Pro, voice and both sticks persisted"),!Layout->bAutoAim && Layout->PilotVoice==1 &&
        Layout->StickLX==.18f && Layout->StickLY==.62f && Layout->StickRX==.84f && Layout->StickRY==.71f &&
        Layout->StickLSize==.85f && Layout->StickRSize==1.35f);
    Saved->StickRSize=0.f;
    TestFalse(TEXT("Reject empty stick"),Saved->WriteSlot(Slot));
    Saved->StickRSize=1.35f;
    Saved->StickLY=-1.f;
    TestFalse(TEXT("Reject incomplete position"),Saved->WriteSlot(Slot));
    Saved->StickLY=.62f;
    for(int32 Voice=FrontierPilotVoice::OriginalVoices;Voice<FrontierPilotVoice::Voices;++Voice)
    {
        Saved->PilotVoice=Voice;
        TestTrue(TEXT("Persist additional pilot voice"),Saved->WriteSlot(Slot));
        TestEqual(TEXT("Restore selected pilot voice"),UFrontierMenuSave::ReadSlot(Slot)->PilotVoice,Voice);
    }
    Saved->PilotVoice=FrontierPilotVoice::Voices;
    TestFalse(TEXT("Reject invalid pilot voice"),Saved->WriteSlot(Slot));
    Saved->PilotVoice=1;
    Saved->Map = FrontierMissions::Last+1;
    TestFalse(TEXT("Reject unplayable map"), Saved->WriteSlot(Slot));
    Saved->Map = 16;
    TestFalse(TEXT("Reject a new retired landing"), Saved->WriteSlot(Slot));
    TestTrue(TEXT("Simulate an old landing"),UGameplayStatics::SaveGameToSlot(Saved,Slot,0));
    auto* Migrated=UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("Keep the old pilot, settings and nick"),Migrated->Map==15 &&
        Migrated->Role==Saved->Role && Migrated->Nick==Saved->Nick && Migrated->StickRY==Saved->StickRY);
    TestTrue(TEXT("Allow a normal write after migration"),Migrated->WriteSlot(Slot));
    for (int32 Destination=17;Destination<=FrontierMissions::Last;++Destination)
    {
        Migrated->Map=Destination;
        TestTrue(TEXT("Allow a new landing after migrating a legacy pilot"),Migrated->WriteSlot(Slot));
        Migrated=UFrontierMenuSave::ReadSlot(Slot);
        TestTrue(TEXT("Round-trip the sparse map ID without resetting preferences"),
            Migrated->Map==Destination && Migrated->Role==Saved->Role &&
            Migrated->Nick==Saved->Nick && Migrated->StickRY==Saved->StickRY);
    }
    Migrated->Nick=TEXT("Vega_01");
    TestTrue(TEXT("Simulate legacy callsign"),UGameplayStatics::SaveGameToSlot(Migrated,Slot,0));
    auto* Legacy=UFrontierMenuSave::ReadSlot(Slot);
    TestTrue(TEXT("Keep old profile and permit repeat corrections"),Legacy->Nick==Migrated->Nick &&
        Legacy->Role==Migrated->Role && Legacy->WriteSlot(Slot) && Legacy->SaveNicknameSlot(Slot,TEXT("01VEGA")) &&
        Legacy->SaveNicknameSlot(Slot,TEXT("02VEGA")) && !Migrated->WriteSlot(Slot) &&
        UFrontierMenuSave::ReadSlot(Slot)->Nick.Equals(TEXT("02VEGA"),ESearchCase::CaseSensitive));
    Saved->Map = 15;
    Saved->FrameRate = 33;
    TestFalse(TEXT("Reject invalid frame rate"), Saved->WriteSlot(Slot));
    TestEqual(TEXT("Keep the last valid choice"), UFrontierMenuSave::ReadSlot(Slot)->Role, 3);

    Saved->FrameRate = 60;
    Saved->Version++;
    TestTrue(TEXT("Simulate newer format"), UGameplayStatics::SaveGameToSlot(Saved, Slot, 0));
    auto* Fallback = UFrontierMenuSave::ReadSlot(Slot);
    TestEqual(TEXT("Safe pilot for unsupported format"), Fallback->Role, 4);
    TestFalse(TEXT("Preserve newer data"), Fallback->WriteSlot(Slot));
    TestTrue(TEXT("Incompatible save rolls back rename in memory"),
        !Fallback->SaveNicknameSlot(Slot,TEXT("Pilot01")) && Fallback->Nick.IsEmpty() && Fallback->NickRevision==0);
    TestFalse(TEXT("Reject stale writer"), Defaults->WriteSlot(Slot));
    const auto* Untouched = Cast<UFrontierMenuSave>(UGameplayStatics::LoadGameFromSlot(Slot, 0));
    TestTrue(TEXT("Future format intact"), Untouched && Untouched->Version == Saved->Version);
    TestTrue(TEXT("Remove isolated test slot"), UGameplayStatics::DeleteGameInSlot(Slot, 0));
    return true;
}
#endif
