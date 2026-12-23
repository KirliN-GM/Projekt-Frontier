#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Per-map intercom. All audio goes through UE, including mute and pause.
// No system speech or network service is required on the player's device.
struct FFrontierVoice
{
    static constexpr int32 Rate=22050;
    int32 Map=0,Offset[6]{},Length[6]{};
    TArray<uint8> Samples;
    TWeakObjectPtr<UAudioComponent> Channel;
    TWeakObjectPtr<USoundWaveProcedural> Clip;
    bool Paused=false;

    bool Load(int32 Mission)
    {
        if(Mission<1 || Mission>16)return false;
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

void AFrontierPilot::SpeakEnglish()
{
    if(!Preferences || Preferences->bMuted || Preferences->EffectsLevel<=0 || !FApp::CanEverRenderAudio() ||
       bCheckRun || IsRunningCommandlet() || FParse::Param(FCommandLine::Get(),TEXT("NoSound")))return;
#if WITH_DEV_AUTOMATION_TESTS
    if(bStickProbe || bMenuProbe)return;
#endif
    if(!RadioVoice)RadioVoice=MakeShared<FFrontierVoice>();
    auto& Voice=*RadioVoice;
    Voice.Stop();
    if(!Voice.Load(MapId))return;
    if(auto* Wave=Voice.Queue(this,RadioEvent))
    {
        const float Pitch=(RadioEvent==2 || RadioEvent==5)?.93f:RadioEvent==4?1.045f:1.f;
        const float Volume=.009f*Preferences->EffectsLevel;
        if(auto* Player=UGameplayStatics::SpawnSound2D(this,Wave,Volume,Pitch))
        {
            Voice.Channel=Player;
            Voice.Clip=Wave;
            RadioTime=FMath::Max(RadioTime,Wave->Duration/Pitch+.18f);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_VOICE en map=%d cue=%d"),MapId,RadioEvent);
        }
    }
}

void AFrontierPilot::TickVoice()
{
    if(!RadioVoice)return;
    if(!Preferences || Preferences->bMuted || Preferences->EffectsLevel<=0 || Life<=0 || bCleared || Shuttle || bPractice)
    {
        RadioVoice.Reset();
        return;
    }
    if(auto* Player=RadioVoice->Channel.Get())
    {
        if(RadioVoice->Paused!=Deck.bOpen)
        {
            RadioVoice->Paused=Deck.bOpen;
            Player->SetPaused(Deck.bOpen);
        }
        const float Gain=.009f*Preferences->EffectsLevel;
        if(!FMath::IsNearlyEqual(Player->VolumeMultiplier,Gain))Player->SetVolumeMultiplier(Gain);
        if(!Deck.bOpen && RadioTime<=0)RadioVoice->Stop();
    }
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierVoiceQA,"Frontier.Audio.English",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierVoiceQA::RunTest(const FString&)
{
    FFrontierVoice Voice;
    for(int32 Mission=1;Mission<=16;++Mission)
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
    TestFalse(TEXT("Unsupported chapter"),Voice.Load(17));
    return true;
}
#endif
