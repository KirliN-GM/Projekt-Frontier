#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierMissions.h"
#include "FrontierPilotVoice.h"
#include "FrontierReactions.h"
#include "Engine/World.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/CoreDelegates.h"
#include "Framework/Application/SlateApplication.h"

// Per-map intercom. All audio goes through UE, including mute and pause.
// No system speech or network service is required on the player's device.
struct FFrontierVoice
{
    FrontierPilotVoice::FPlayback Pilot;
    TFuture<FrontierPilotVoice::FBankRef> StoryBank;
    bool StoryEnglish=false;
    static constexpr int32 Rate=22050;
    int32 Map=0,Offset[6]{},Length[6]{};
    TArray<uint8> Samples;
    TWeakObjectPtr<UAudioComponent> Channel;
    TWeakObjectPtr<USoundWaveProcedural> Clip;
    bool Paused=false;

    static bool Audible(const UFrontierMenuSave* Preferences)
    {
        static const bool NoSound=FParse::Param(FCommandLine::Get(),TEXT("NoSound"));
        return Preferences && Preferences->DialogueLevel>0 &&
            !NoSound && !IsRunningCommandlet() && FApp::CanEverRenderAudio();
    }

    void PauseRadio(bool Pause)
    {
        if(Paused==Pause)return;
        if(auto* Player=Channel.Get())Player->SetPaused(Pause);
        Paused=Pause;
    }

    bool Load(int32 Mission)
    {
        if(Mission<1 || Mission>FrontierMissions::Last)return false;
        if(Map==Mission)return true;
        Map=0;
        const FString Name=FString::Printf(TEXT("FrontierData/RadioEN%02d.bin"),Mission);
        if(!FFileHelper::LoadFileToArray(Samples,*(FPaths::ProjectContentDir()/Name)) ||
           Samples.Num()<28 || Samples.Num()>28+6*Rate*18 || FMemory::Memcmp(Samples.GetData(),"FEN1",4))return false;
        int32 Pos=4;
        for(int32 I=0;I<6;++I)
        {
            if(Samples.Num()-Pos<4)return false;
            uint32 Size=0;
            FMemory::Memcpy(&Size,Samples.GetData()+Pos,4);
            Pos+=4;
            if((Size&1) || Size>Rate*18 || Size>uint32(Samples.Num()-Pos) ||
               (!Size && (I!=2 || Mission>=4)))return false;
            Offset[I]=Pos;
            Length[I]=int32(Size);
            Pos+=Length[I];
        }
        if(Samples.Num()!=Pos)return false;
        Map=Mission;
        return true;
    }

    USoundWaveProcedural* Queue(UObject* Owner,int32 Cue)
    {
        if(!Map || Cue<1 || Cue>6 || !Length[Cue-1])return nullptr;
        auto* W=NewObject<USoundWaveProcedural>(Owner);
        W->SetSampleRate(Rate);
        W->NumChannels=1;
        W->Duration=float(Length[Cue-1])/(Rate*2);
        W->bLooping=false;
        W->QueueAudio(Samples.GetData()+Offset[Cue-1],Length[Cue-1]);
        return W;
    }
    void Stop()
    {
        if(auto* Player=Channel.Get())Player->Stop();
        Channel.Reset();
        Clip.Reset();
        Paused=false;
    }
    ~FFrontierVoice(){Stop();}
};

namespace FrontierSpeech
{
    constexpr uint8 Inactive=1, Background=2, Desktop=4;
    constexpr float QuietAfterResume=3.f;
}

void AFrontierPilot::BindSpeechLifecycle(bool Bind)
{
    using namespace FrontierSpeech;
    if(Bind)
    {
        FCoreDelegates::ApplicationWillDeactivateDelegate.AddWeakLambda(this,[this]{SpeechStateChanged(true,Inactive);});
        FCoreDelegates::ApplicationHasReactivatedDelegate.AddWeakLambda(this,[this]{SpeechStateChanged(false,Inactive);});
        FCoreDelegates::ApplicationWillEnterBackgroundDelegate.AddWeakLambda(this,[this]{SpeechStateChanged(true,Background);});
        FCoreDelegates::ApplicationHasEnteredForegroundDelegate.AddWeakLambda(this,[this]{SpeechStateChanged(false,Background);});
#if PLATFORM_DESKTOP
        if(FSlateApplication::IsInitialized() && !FApp::IsUnattended())
            FSlateApplication::Get().OnApplicationActivationStateChanged().AddWeakLambda(this,
                [this](bool Active){SpeechStateChanged(!Active,Desktop);});
#endif
    }
    else
    {
        FCoreDelegates::ApplicationWillDeactivateDelegate.RemoveAll(this);
        FCoreDelegates::ApplicationHasReactivatedDelegate.RemoveAll(this);
        FCoreDelegates::ApplicationWillEnterBackgroundDelegate.RemoveAll(this);
        FCoreDelegates::ApplicationHasEnteredForegroundDelegate.RemoveAll(this);
#if PLATFORM_DESKTOP
        if(FSlateApplication::IsInitialized()) FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
#endif
    }
}

void AFrontierPilot::InterruptSpeech()
{
    // Cancel both procedural streams before Android suspends the mixer, not
    // on a later tick. Drop stale callbacks, but retain Heard and cooldowns.
    if(RadioVoice)
    {
        RadioVoice->Stop();
        RadioVoice->StoryBank={};
        auto& Pilot=RadioVoice->Pilot;
        Pilot.Stop();
        Pilot.Director.Tracking=false;
    }
    PilotSubtitle.Reset();
    ReplySpeaker=INDEX_NONE;
    RadioEvent=FrontierStory::None;
    RadioTime=0.f;
    RadioCadence.Discard();
    SpeechHold=FrontierSpeech::QuietAfterResume;
}

void AFrontierPilot::SpeechStateChanged(bool Suspended,uint8 Reason)
{
    const uint8 Before=SpeechSuspensions;
    if(Suspended) SpeechSuspensions|=Reason;
    else SpeechSuspensions&=~Reason;
    if((Before!=0)==(SpeechSuspensions!=0)) return;
    InterruptSpeech();
    Pads.Clear();
    Deck.PointerFinger=INDEX_NONE;
    Deck.Drag=FrontierDeck::EAction::None;
    Deck.bSuppressFire=true;
}

void AFrontierPilot::SpeakRadioLine()
{
    if(SpeechSuspensions || SpeechHold>0.f || Deck.bPaused || Deck.bOpen) return;
    // A scripted line can arrive later in this very frame. Cut off combat chatter
    // immediately, even when the new story event only carries a subtitle.
    if(RadioVoice)RadioVoice->Pilot.Stop();
    PilotSubtitle.Reset();
    if(bCheckRun || !FFrontierVoice::Audible(Preferences))return;
#if WITH_DEV_AUTOMATION_TESTS
    if(bStickProbe || (bMenuProbe && !(FrontierStory::Extra(RadioEvent) &&
        FParse::Param(FCommandLine::Get(),TEXT("FrontierVoiceTest")))))return;
#endif
    if(!RadioVoice)RadioVoice=MakeShared<FFrontierVoice>();
    auto& Voice=*RadioVoice;
    Voice.Stop();
    const bool Scripted=FrontierStory::Extra(RadioEvent);
    USoundWaveProcedural* Wave=nullptr;
    if(Scripted)
    {
        const auto& Cue=FrontierStory::ExchangeFor(Shared->MapId,RoleIndex,RadioEvent).Reply;
        const int32 Style=(Preferences->PilotVoice+(Cue.Role==RoleIndex?0:1))%FrontierPilotVoice::Voices;
        Voice.StoryEnglish=Preferences->bEnglish;
        if(!FrontierStory::Reply(RadioEvent))
        {
            Voice.StoryBank=FrontierPilotVoice::ReadAsync(Cue.Role,Voice.StoryEnglish,Style);
            return;
        }
        // Never block a live frame on storage. Captions are always available.
        if(!Voice.StoryBank.IsValid() || !Voice.StoryBank.IsReady()){Voice.StoryBank={};return;}
        const auto Bank=Voice.StoryBank.Get();
        Voice.StoryBank={};
        if(!Bank || Bank->Role!=Cue.Role || Bank->English!=Voice.StoryEnglish)return;
        Wave=Bank->Queue(this,Cue.Cue,Style);
    }
    else
    {
        Voice.StoryBank={};
        if(!Voice.Load(Shared->MapId))return;
        Wave=Voice.Queue(this,RadioEvent);
    }
    if(Wave)
    {
        const float Pitch=(RadioEvent==2 || RadioEvent==5)?.93f:RadioEvent==4?1.045f:1.f;
        const float Volume=.009f*Preferences->DialogueLevel;
        if(auto* Player=UGameplayStatics::SpawnSound2D(this,Wave,Volume,Pitch))
        {
            Voice.Channel=Player;
            Voice.Clip=Wave;
            RadioTime=FMath::Max(RadioTime,Wave->Duration/Pitch+.18f);
#if WITH_DEV_AUTOMATION_TESTS
            if(Scripted && bMenuProbe && Player->IsPlaying())
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_EVENT_AUDIO PASS map=%d cue=%d"),Shared->MapId,RadioEvent);
#endif
            if(!Scripted) UE_LOG(LogTemp,Display,TEXT("FRONTIER_VOICE en map=%d cue=%d"),Shared->MapId,RadioEvent);
        }
    }
}

void AFrontierPilot::PreviewPilotVoice(int32 PilotIndex)
{
    if(SpeechSuspensions || !Deck.bOpen || Deck.Page!=FrontierDeck::EPage::Options ||
        bCheckRun || !FFrontierVoice::Audible(Preferences))return;
#if WITH_DEV_AUTOMATION_TESTS
    if(bStickProbe || (bMenuProbe && !FParse::Param(FCommandLine::Get(),TEXT("FrontierVoiceTest"))))return;
#endif
    if(!RadioVoice)RadioVoice=MakeShared<FFrontierVoice>();
    RadioVoice->PauseRadio(true);
    // Reuse the same class line so the player can compare voices directly.
    RadioVoice->Pilot.Play(this,PilotIndex,Preferences->bEnglish,Preferences->PilotVoice,0,
        .009f*Preferences->DialogueLevel,true,PilotSubtitle);
#if WITH_DEV_AUTOMATION_TESTS
    if (bMenuProbe)
    {
        const auto* Output=RadioVoice->Pilot.Channel.Get();
        if (!Output || !Output->IsPlaying())
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_PILOT_AUDIO FAIL mixer did not start"));
        }
    }
#endif
}

// Network pilots hear their own confirmed actions only. Never announce enemy
// state, predict kills, or invent squad replies for the other human players.
void AFrontierPilot::TickLinkedVoice(float Dt,int32 PilotIndex,float HP,int32 Ammo,bool Power,bool Reloading,bool Active)
{
    if(SpeechSuspensions || !Active || !FFrontierVoice::Audible(Preferences))
    {
        if(RadioVoice)
        {
            RadioVoice->Pilot.Stop();
            RadioVoice->Pilot.Director.Tracking=false;
        }
        PilotSubtitle.Reset();
        return;
    }
    if(!RadioVoice)RadioVoice=MakeShared<FFrontierVoice>();
    auto& Chatter=RadioVoice->Pilot;
    const int32 Style=Preferences->PilotVoice;
    const float Gain=.009f*Preferences->DialogueLevel;
    Chatter.Update(Dt,false,true,PilotIndex,Preferences->bEnglish,Style,Gain,PilotSubtitle);
    SpeechHold=FMath::Max(0.f,SpeechHold-FMath::Clamp(Dt,0.f,.1f));
    const int32 Line=Chatter.Observe({HP,0,Ammo,Power,Reloading,false,false},Dt,SpeechHold<=0.f,false);
    if(Line!=INDEX_NONE)
        Chatter.Play(this,PilotIndex,Preferences->bEnglish,Style,Line,Gain,false,PilotSubtitle);
}

void AFrontierPilot::TickVoice()
{
    if(SpeechSuspensions) return;
    ReplySpeaker=INDEX_NONE;
    const bool Interrupted=Deck.bOpen || Deck.bPaused || Shared->Patrol.Panel!=INDEX_NONE ||
        Shared->Crew.Status || Shared->Crew.Spectating || Shared->Crew.Lost ||
        PilotGear->Life<=0 || Shared->bCleared || Shared->Shuttle || bPractice || Range.Active();
    if(Interrupted)RadioCadence.Discard();
    if(FrontierStory::Extra(RadioEvent) && (Interrupted || !Preferences->bCrewReplies))
    {
        if(RadioVoice){RadioVoice->Stop(); RadioVoice->StoryBank={};}
        RadioTime=0;
        RadioEvent=FrontierStory::None;
        RadioCadence.Reserve(0.f);
    }
    const bool InMission=!Deck.bOpen && !Deck.bPaused && PilotGear->Life>0 && !Shared->bCleared &&
        !Shared->Shuttle && !bPractice && !Range.Active();
    const float Dt=FMath::Clamp(GetWorld()->GetDeltaSeconds(),0.f,.1f);
    if(!Interrupted)SpeechHold=FMath::Max(0.f,SpeechHold-Dt);
    if(!RadioVoice && !InMission)return;
    if(bCheckRun || !FFrontierVoice::Audible(Preferences) ||
#if WITH_DEV_AUTOMATION_TESTS
        bStickProbe || (bMenuProbe && !FParse::Param(FCommandLine::Get(),TEXT("FrontierVoiceTest"))) ||
#endif
        (!InMission && !Deck.bOpen))
    {
        RadioVoice.Reset();
        PilotSubtitle.Reset();
        return;
    }
    if(!RadioVoice)RadioVoice=MakeShared<FFrontierVoice>();
    const float Gain=.009f*Preferences->DialogueLevel;
    if(auto* Player=RadioVoice->Channel.Get())
    {
        RadioVoice->PauseRadio(Deck.bOpen);
        if(!FMath::IsNearlyEqual(Player->VolumeMultiplier,Gain))Player->SetVolumeMultiplier(Gain);
        if((!Deck.bOpen && RadioTime<=0) || (FrontierStory::Extra(RadioEvent) &&
           RadioVoice->StoryEnglish!=Preferences->bEnglish))RadioVoice->Stop();
    }
    const bool Options=Deck.bOpen && Deck.Page==FrontierDeck::EPage::Options;
    const bool Free=InMission && !Interrupted && RadioTime<=0 && SpeechHold<=0.f;
    auto& Chatter=RadioVoice->Pilot;
    Chatter.Update(Dt,Options,Free,Options?Deck.Role:RoleIndex,Preferences->bEnglish,
        Preferences->PilotVoice,Gain,PilotSubtitle);
    if(Interrupted)
    {
        Chatter.CancelReply();
        Chatter.Director.Tracking=false;
        return;
    }
    const FrontierPilotVoice::FSnapshot State{PilotGear->Life,Shared->Defeated.Num(),PilotGear->Ammo,PilotGear->PowerLeft>0,PilotGear->Reload>0,
        PilotGear->PilotMotion.Dodging(),PilotGear->Magazines.Second};
    const int32 Line=Chatter.Observe(State,Dt,Free && RadioCadence.Rest<=0,RadioCadence.Latest!=FrontierStory::None);
    Chatter.UpdateReply(this,Dt,Free && Preferences->bCrewReplies,RoleIndex,Preferences->PilotVoice,
        Preferences->bEnglish,Gain,PilotSubtitle);
    ReplySpeaker=Chatter.ReplyRole;
    if(Line!=INDEX_NONE)
    {
        Chatter.Play(this,RoleIndex,Preferences->bEnglish,Preferences->PilotVoice,Line,Gain,false,PilotSubtitle);
        Chatter.RespondLater(Preferences->bCrewReplies,Line);
    }
    if(Chatter.Remaining>0.f)RadioCadence.Reserve(Chatter.Remaining);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

bool AFrontierPilot::VerifySpeechReturn()
{
    using namespace FrontierSpeech;
    if(!bMenuProbe || !RadioVoice || !RadioVoice->Pilot.Channel.IsValid() || SpeechSuspensions) return false;
    const TGuardValue<bool> InPause(Deck.bPaused,true);
    const TGuardValue<int32> Heard(RadioHeard,1<<FrontierStory::Signal);
    auto& Voice=*RadioVoice;
    auto& Chatter=Voice.Pilot;
    const auto Quiet=[&]()
    {
        return RadioHeard==(1<<FrontierStory::Signal) && RadioEvent==FrontierStory::None && RadioTime==0 &&
            RadioCadence.Latest==FrontierStory::None && PilotSubtitle.IsEmpty() && ReplySpeaker==INDEX_NONE &&
            !Voice.Channel.IsValid() && !Voice.StoryBank.IsValid() && !Chatter.Channel.IsValid() &&
            !Chatter.Exchange.Next.Valid() && !Chatter.Loading.IsValid();
    };
    const auto FirstPreview=Chatter.Channel;
    InterruptSpeech();
    if(!Quiet() || (FirstPreview.IsValid() && FirstPreview->IsPlaying())) return false;
    for(int32 Iteration=0;Iteration<8;++Iteration)
    {
        PreviewPilotVoice(Deck.Role);
        const auto Sample=Chatter.Channel;
        if(!Sample.IsValid() || !Sample->IsPlaying() || !Voice.Load(1)) return false;
        // Stress both channels plus an uncancellable background bank read.
        auto* Clip=Voice.Queue(this,FrontierStory::Signal);
        if(!Clip) return false;
        Voice.Channel=UGameplayStatics::SpawnSound2D(this,Clip,.2f);
        if(!Voice.Channel.IsValid()) return false;
        Voice.PauseRadio(true);
        const auto Narration=Voice.Channel;
        RadioTime=1.f;
        RadioEvent=FrontierStory::Signal;
        RadioCadence.Latest=FrontierStory::Receipt;
        RadioCadence.Expires=2.f;
        Voice.StoryBank=FrontierPilotVoice::ReadAsync(0,false,0);
        Chatter.Exchange.Plan({1,3,0},0,0,false,.1f);
        Chatter.Loading=FrontierPilotVoice::ReadAsync(1,false,0);
        SpeechStateChanged(true,Inactive);
        SpeechStateChanged(true,Background);
        SpeechStateChanged(true,Background);
        TickLinkedVoice(120.f,0,50,5,true,true,true);
        PreviewPilotVoice(Deck.Role);
        if(!Quiet() || (Sample.IsValid() && Sample->IsPlaying()) ||
            (Narration.IsValid() && Narration->IsPlaying())) return false;
        const uint8 Early=(Iteration%2)?Inactive:Background;
        SpeechStateChanged(false,Early);
        if(!SpeechSuspensions || !Quiet()) return false;
        SpeechStateChanged(false,Early==Inactive?Background:Inactive);
        if(SpeechSuspensions || !Deck.bPaused || !Quiet()) return false;
    }
    // A long frame after Android resumes may not use up the quiet period.
    TickLinkedVoice(180.f,0,100,30,false,false,true);
    if(SpeechHold<2.8f) return false;
    for(int32 I=0;I<24;++I)
    {
        TickLinkedVoice(.1f,0,100-I,30-I,I%2==0,true,true);
        if(!Quiet()) return false;
    }
    for(int32 I=0;I<120;++I)
    {
        TickLinkedVoice(.1f,0,76,6,false,true,true);
        if(!Quiet()) return false;
    }
    TickLinkedVoice(.02f,0,76,6,true,true,true);
    if(!Chatter.Channel.IsValid() || !Chatter.Channel->IsPlaying() || PilotSubtitle.IsEmpty()) return false;
    TickLinkedVoice(.02f,0,76,6,true,false,false);
    if(!Quiet()) return false;
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_SPEECH_RETURN PASS cycles=8 burst=24 idle=120 fresh=1"));
    return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierVoiceQA,"Frontier.Audio.English",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierVoiceQA::RunTest(const FString&)
{
    FFrontierVoice Voice;
    for(int32 Mission=1;Mission<=FrontierMissions::Last;++Mission)
    {
        if(!TestTrue(*FString::Printf(TEXT("English radio %02d"),Mission),Voice.Load(Mission)))return false;
        for(int32 Id=1;Id<=6;Id++)
        {
            auto* Wave=Voice.Queue(GetTransientPackage(),Id);
            if(!Wave && Id==3 && Mission<4)continue;
            if(!TestNotNull(TEXT("Required English line"),Wave))return false;
            TestTrue(TEXT("Clip bounds"),Wave->Duration>=.25f && Wave->Duration<=9.f);
            TestEqual(TEXT("UE mixer queue"),Wave->GetAvailableAudioByteCount(),Voice.Length[Id-1]);
        }
    }
    TestFalse(TEXT("Unsupported chapter"),Voice.Load(FrontierMissions::Last+1));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierDialogueBurstQA,"Frontier.Audio.DialogueBurst",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierDialogueBurstQA::RunTest(const FString&)
{
    using namespace FrontierPilotVoice;
    for(int32 Role=0;Role<6;++Role)for(bool English:{true,false})for(int32 Voice=0;Voice<Voices;++Voice)
    {
        FPlayback Playback;
        Playback.Director.Random.Initialize(3517);
        FSnapshot State{100,0,20,false,false,false,false};
        Playback.Observe(State,.01f,true,false);
        State.Powered=true;
        const int32 Call=Playback.Observe(State,.01f,true,false);
        if(!TestTrue(TEXT("Start one skill call"),Call==0 || Call==1))return false;
        Playback.Exchange.Plan(Response(Role,Call,Voice,0),Role,Voice,English,.15f);
        Playback.Remaining=1.f;
        int32 ExtraLines=0;
        // 30 consecutive frames: kills, reloads, dodges, shots, hits and power.
        for(int32 I=0;I<30;++I)
        {
            State={99.f-I,I+1,19-I%20,(I%2)!=0,(I%3)!=0,(I%4)!=0,false};
            ExtraLines+=Playback.Observe(State,1.f/30.f,true,false)!=INDEX_NONE;
            if(I==0)TestFalse(TEXT("New action cancels response before playback"),Playback.Exchange.Next.Valid());
        }
        Playback.Remaining=0;
        for(int32 I=0;I<1200;++I)ExtraLines+=Playback.Observe(State,1.f/30.f,true,false)!=INDEX_NONE;
        TestEqual(TEXT("No queued reactions in 40 seconds of silence"),ExtraLines,0);
        Playback.Exchange.Plan(Response(Role,Call,Voice,1),Role,Voice,English,.15f);
        Playback.Observe(State,.01f,true,true);
        TestFalse(TEXT("Mission update cancels squad response"),Playback.Exchange.Next.Valid());
        State.Powered=false;
        Playback.Observe(State,.05f,true,false);
        State.Powered=true;
        TestEqual(TEXT("Fresh reactions still work after a burst"),Playback.Observe(State,.05f,true,false),Call^1);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierPilotVoiceQA,"Frontier.Audio.Pilot",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierPilotVoiceQA::RunTest(const FString&)
{
    using namespace FrontierPilotVoice;
    FBank Bank;
    TSet<FString> Captions;
    auto CheckLine=[&](const FrontierStory::FExchangeLine& Transmission,int32 Role,bool English)
    {
        if(Transmission.Reply.Role!=Role)return;
        const int32 Id=Transmission.Reply.Cue;
        if(!TestTrue(TEXT("Valid story cue"),Id>=0 && Id<Lines))return;
        TestEqual(TEXT("Story caption matches bank"),
            Bank.Captions[Id],FString(English?Transmission.Reply.EN:Transmission.Reply.PL));
        FString First,Second;
        FrontierStory::Split(FrontierStory::Say(Transmission.Call,English),First,Second);
        TestTrue(TEXT("Field message fits"),!First.IsEmpty() && First.Len()<=63 && Second.Len()<=63);
    };
    for(int32 Role=0;Role<6;Role++)
    {
        for(bool English:{false,true})
        {
            if(!TestTrue(*FString::Printf(TEXT("Pilot bank role=%d en=%d"),Role,int32(English)),Bank.Load(Role,English)))return false;
            for(const auto& Item:FrontierStory::Reports)CheckLine(Item,Role,English);
            for(const auto& Item:FrontierStory::Countercalls)CheckLine(Item,Role,English);
            TestTrue(TEXT("Another class answers at boss transition"),FrontierStory::Countercalls[Role].Reply.Role!=Role);
            for(int32 Variant=0;Variant<Voices;Variant++)
            {
                if(!TestTrue(TEXT("Recording bank"),Bank.Load(Role,English,Variant)))return false;
                TestNull(TEXT("Do not reuse offsets from the other bank"),Bank.Queue(GetTransientPackage(),0,Variant>=OriginalVoices?0:OriginalVoices));
                for(int32 Line=0;Line<Lines;Line++)
                {
                    Captions.Add(Bank.Captions[Line]);
                    auto* Wave=Bank.Queue(GetTransientPackage(),Line,Variant);
                    if(!TestNotNull(TEXT("Pilot voice clip"),Wave))return false;
                    TestTrue(TEXT("Short, non-looping voice"),Wave->Duration>=.25f && Wave->Duration<=4.f && !Wave->bLooping);
                    TestEqual(TEXT("PCM queued for UE mixer"),Wave->GetAvailableAudioByteCount(),Bank.Clips[Line][Variant].Bytes);
                }
            }
        }
    }
    TestEqual(TEXT("All class subtitles are distinct"),Captions.Num(),144);
    FExchange Exchange;
    for (int32 Role=0;Role<6;++Role) for(int32 Line=0;Line<Lines;++Line) for (int32 Voice=0;Voice<Voices;++Voice)
    {
        const FrontierPilotVoice::FReply FirstReply=Response(Role,Line,Voice,0),Other=Response(Role,Line,Voice,1);
        TestTrue(TEXT("Two valid responses per event"),FirstReply.Valid() && Other.Valid() &&
            (FirstReply.Role!=Other.Role || FirstReply.Line!=Other.Line));
        TestTrue(TEXT("Distinct speaker and voice"),FirstReply.Role!=Role && Other.Role!=Role &&
            FirstReply.Voice!=Voice && Other.Voice!=Voice);
        Exchange.Plan(FirstReply,Role,Voice,false,.3f);
        TestTrue(TEXT("Radio, settings and class changes interrupt replies"),Exchange.Matches(true,Role,Voice,false)
            && !Exchange.Matches(false,Role,Voice,false) && !Exchange.Matches(true,Role,Voice,true)
            && !Exchange.Matches(true,FirstReply.Role,Voice,false) && !Exchange.Matches(true,Role,FirstReply.Voice,false));
    }
    Exchange.Clear();
    TestFalse(TEXT("No queued response after cancellation"), Exchange.Next.Valid());
    TestFalse(TEXT("Bad role"),Bank.Load(6,false));
    TestNull(TEXT("Bad voice"),Bank.Queue(GetTransientPackage(),0,Voices));
    TestFalse(TEXT("Reject expansion as original"),Bank.Parse(5,true,false));
    TestFalse(TEXT("Wrong language header"),Bank.Parse(5,false,true));
    Bank.Samples.Pop();
    TestFalse(TEXT("Truncated PCM"),Bank.Parse(5,true,true));
    TestNull(TEXT("Invalidated index"),Bank.Queue(GetTransientPackage(),0,0));
    Bank.Samples.Reset();
    TestFalse(TEXT("Empty file"),Bank.Parse(0,false));

    const FSnapshot Idle{100,0,20,false,false,false,false};
    FSnapshot Active=Idle;
    Active.Powered=true;
    FDirector Director;
    Director.Random.Initialize(3517);
    TestEqual(TEXT("Establish baseline"),Director.Advance(Idle,.1f,true),INDEX_NONE);
    TestEqual(TEXT("Radio wins"),Director.Advance(Active,.1f,false),INDEX_NONE);
    TestEqual(TEXT("No deferred callout"),Director.Advance(Active,.1f,true),INDEX_NONE);
    Director.Advance(Idle,.1f,true);
    const int32 First=Director.Advance(Active,.1f,true);
    TestTrue(TEXT("Skill line chosen"),First==0 || First==1);
    Director.Advance(Idle,.1f,true);
    TestEqual(TEXT("No immediate repeats"),Director.Advance(Active,.1f,true),INDEX_NONE);
    Director.Advance(Idle,21.f,true);
    TestEqual(TEXT("Alternate skill line"),Director.Advance(Active,.1f,true),First^1);
    for(int32 Action=0;Action<Actions;Action++)
    {
        Active=Idle;
        switch(Action)
        {
            case Power: Active.Powered=true; break;
            case Reload: Active.Reloading=true; break;
            case Kill: Active.Kills++; break;
            case Dodge: Active.Dodging=true; break;
            case Hurt: Active.HP--; break;
            case Fire: Active.Ammo--; break;
        }
        int32 Seen=0;
        for(int32 I=0;I<64 && Seen!=3;I++)
        {
            Director.Advance(Idle,21.f,true);
            const int32 Line=Director.Advance(Active,.1f,true);
            if(Line==INDEX_NONE)continue;
            TestEqual(TEXT("Only matching action"),Line/2,Action);
            Seen|=1<<(Line&1);
        }
        TestEqual(TEXT("Both class variants reachable"),Seen,3);
    }
    return true;
}
#endif
