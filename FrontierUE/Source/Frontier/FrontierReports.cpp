#include "FrontierReports.h"
#include "FrontierGame.h"
#include "FrontierMenuSave.h"
#include "FrontierArsenal.h"
#include "FrontierBalance.h"
#include "Containers/CircularQueue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Crc.h"
#include "Sound/SoundGenerator.h"
#include <atomic>

// PCM16 LE, mono, three independent transients per weapon. Stable catalogue
// keys mean adding an item cannot silently renumber other guns' sounds.
struct FFrontierGunAudio
{
    static constexpr int32 Rate=24000;
    struct FClip { int32 Offset=0, Frames=0; };
    struct FEvent { int32 Index=0, Seat=0; float Volume=0, Pan=0, Delay=0; };
    TArray<uint8> Samples;
    TMap<FString,int32> Id;
    TArray<FClip> Clips;
    TCircularQueue<FEvent> Events{32};
    uint32 Next[3]{};
    float Delay[3]{};
    std::atomic<int32> Volume{100};
    std::atomic<int32> Played{0};
    std::atomic<int32> Peaks{0};
    bool TestOutput=false;

    bool Load()
    {
        const auto File=FPaths::ProjectContentDir()/TEXT("FrontierData/Gunshots.bin");
        if (!FFileHelper::LoadFileToArray(Samples,*File) || Samples.Num()<16 || Samples.Num()>24*1024*1024 ||
            FMemory::Memcmp(Samples.GetData(),"FGS1",4)) return false;
        int32 Cursor=4;
        auto Word=[&]()->int32 {
            if (Samples.Num()-Cursor<4) return -1;
            int32 V;
            FMemory::Memcpy(&V,Samples.GetData()+Cursor,4);
            Cursor+=4;
            return V;
        };
        const int32 Count=UE_ARRAY_COUNT(FrontierArsenal::Designs);
        if (Word()!=Rate || Word()!=Count || Word()!=3) return false;
        Id.Reserve(Count);
        Clips.Reserve(Count*3);
        for (int32 I=0;I<Count;++I)
        {
            const int32 Size=Word();
            if (Size<1 || Size>64 || Size>Samples.Num()-Cursor) return false;
            ANSICHAR Text[65]={};
            FMemory::Memcpy(Text,Samples.GetData()+Cursor,Size);
            Cursor+=Size;
            if (FCStringAnsi::Strlen(Text)!=Size || !FrontierArsenal::Find(Text)) return false;
            const FString Weapon(ANSI_TO_TCHAR(Text));
            if (Id.Contains(Weapon)) return false;
            Id.Add(Weapon,Clips.Num());
            for(int32 N=0;N<3;++N)
            {
                const int32 Frames=Word();
                if (Frames<Rate/8 || Frames>Rate*2 || Frames>(Samples.Num()-Cursor)/2) return false;
                Clips.Add({Cursor,Frames});
                Cursor+=2*Frames;
            }
        }
        return Samples.Num()==Cursor;
    }
    float Read(int32 Offset) const
    {
        int16 V;
        FMemory::Memcpy(&V,Samples.GetData()+Offset,2);
        return float(V)/32768.f;
    }
    bool Emit(const FString& Weapon,int32 Seat,float Interval=0.f)
    {
        const auto* Found=Id.Find(Weapon);
        if (!Found || Seat<0 || Seat>=3 || Volume.load()==0 || !(Interval>=0.f && Interval<=60.f)) return false;
        const int32 Variant=int32((Next[Seat]+uint32(Seat))%3u);
        // Keep local fire in the centre and companions quieter at the sides.
        FEvent E{*Found+Variant,Seat,Seat?.22f:.66f,Seat==1?-.53f:Seat==2?.53f:0.f,Delay[Seat]};
        if (!Events.Enqueue(E)) return false;
        ++Next[Seat];
        Delay[Seat]+=Interval;
        return true;
    }
};

namespace FrontierReports
{
    struct FMix final : ISoundGenerator
    {
        struct FVoice
        {
            int32 Offset=0,Frames=0;
            double Pos=0;
            float Left=0,Right=0;
        };
        TSharedRef<FFrontierGunAudio> Bank;
        FVoice Voices[20]{};
        // A short release on stolen voices avoids a step in the waveform
        // during sustained automatic fire. No allocations on the audio thread.
        FVoice Release[20]{};
        int32 Cursor[3]{};
        double Step;
        FMix(TSharedRef<FFrontierGunAudio> In,float SampleRate)
          : Bank(In), Step(FFrontierGunAudio::Rate/double(SampleRate)) {}
        virtual int32 GetNumChannels() const override { return 2; }
        virtual int32 OnGenerateAudio(float* Out,int32 Num) override
        {
            FMemory::Memzero(Out,Num*sizeof(float));
            const float Master=Bank->Volume.load()*.01f;
            FFrontierGunAudio::FEvent Event;
            while (Bank->Events.Dequeue(Event))
            {
                // Voice limits are per seat. No escort can steal the player's attack.
                const int32 S=Event.Seat;
                const int32 Index=(S==0?0:S==1?10:15)+(Cursor[S]++%(S==0?10:5));
                auto& Voice=Voices[Index];
                if (Voice.Pos>=0 && Voice.Pos<Voice.Frames-1)
                {
                    Release[Index]=Voice;
                    Release[Index].Frames=FMath::Min(Voice.Frames,int32(Voice.Pos)+97);
                }
                const auto& Clip=Bank->Clips[Event.Index];
                Voice={Clip.Offset,Clip.Frames,-Event.Delay*FFrontierGunAudio::Rate,
                    Event.Volume*FMath::Sqrt(1.f-Event.Pan),Event.Volume*FMath::Sqrt(1.f+Event.Pan)};
                if (Bank->TestOutput) Bank->Played.fetch_add(1);
            }
            bool Active=false;
            const auto Render=[&](FVoice& V,bool Fading)
            {
                if (Master<=0) V.Frames=0;
                if (!V.Frames || V.Pos>=V.Frames-1) return;
                Active=true;
                for (int32 J=0;J+1<Num && V.Pos<V.Frames-1;J+=2,V.Pos+=Step)
                {
                    if (V.Pos<0) continue;
                    const int32 K=int32(V.Pos);
                    const int32 A=V.Offset+K*2;
                    const float Envelope=Fading?float((V.Frames-1-V.Pos)/96.):1.f;
                    const float X=FMath::Lerp(Bank->Read(A),Bank->Read(A+2),float(V.Pos-K))*Envelope;
                    Out[J]+=V.Left*X;
                    Out[J+1]+=V.Right*X;
                }
            };
            for (auto& V:Voices) Render(V,false);
            for (auto& V:Release) Render(V,true);
            if (!Active) return Num;
            float Peak=0.f;
            for(int32 J=0;J<Num;++J)
            {
                const float X=Out[J];
                const float Abs=FMath::Abs(X);
                // Smooth knee above 0.72. No post-sum hard clipping on simultaneous fire.
                const float Y=Abs<=.72f ? X : FMath::Sign(X)*(.72f+.24f*(Abs-.72f)/(Abs-.48f));
                Out[J]=Y*Master;
                Peak=FMath::Max(Peak,FMath::Abs(Out[J]));
            }
            if (Bank->TestOutput && Peak>.02f) Bank->Peaks.fetch_add(1);
            return Num;
        }
    };
}

void UFrontierReports::Bind(const TSharedPtr<FFrontierGunAudio>& In)
{
    Source=In;
    NumChannels=2;
    PreferredBufferLength=512;
    bAutoActivate=false;
}
ISoundGeneratorPtr UFrontierReports::CreateSoundGenerator(const FSoundGeneratorInitParams& Params)
{
    if (!Source || Params.NumChannels!=2 || !(Params.SampleRate>0)) return nullptr;
    return MakeShared<FrontierReports::FMix>(Source.ToSharedRef(),Params.SampleRate);
}

void AFrontierPilot::PrepareGunAudio()
{
    if (!HasMissionView() || !FApp::CanEverRenderAudio() ||
        FParse::Param(FCommandLine::Get(),TEXT("NoSound"))) return;
    auto Bank=MakeShared<FFrontierGunAudio>();
    if (!Bank->Load())
    {
        UE_LOG(LogTemp,Warning,TEXT("FRONTIER_REPORTS missing or invalid bank, using fallback"));
        return;
    }
#if WITH_DEV_AUTOMATION_TESTS
    Bank->TestOutput=bCheckRun && FParse::Param(FCommandLine::Get(),TEXT("FrontierAudioTest"));
#endif
    GunAudio=Bank;
    auto* Bus=NewObject<UFrontierReports>(this);
    Bus->Bind(Bank);
    Bus->RegisterComponent();
    Bus->Start();
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_REPORTS weapons=%d takes=%d"),Bank->Id.Num(),Bank->Clips.Num());
}

void AFrontierPilot::QueueReport(int32 ClassId,const FFrontierClass& Weapon,int32 Seat)
{
    if (!HasMissionView() || !Preferences || Preferences->bMuted || Preferences->EffectsLevel<=0) return;
    if (!GunAudio) { PlayCue(TEXT("Pulse")); return; }
    const float Rate=Weapon.Rate*FrontierBalance::WeaponSpeed(ClassId,!Seat && PilotGear->PowerLeft>0);
    GunAudio->Emit(Weapon.Weapon,Seat,1.f/FMath::Max(1.f,Rate));
}
void AFrontierPilot::QueueReport(const FString& Weapon,int32 Seat,float Interval)
{
    if (!HasMissionView() || !Preferences || Preferences->bMuted || Preferences->EffectsLevel<=0) return;
    if (GunAudio) GunAudio->Emit(Weapon,Seat,Interval);
    else PlayCue(TEXT("Pulse"));
}
void AFrontierPilot::FlushReports()
{
    if (!GunAudio) return;
    for (auto& Delay:GunAudio->Delay) Delay=0;
    GunAudio->Volume.store(!Preferences || Preferences->bMuted ? 0 : FMath::Clamp(Preferences->EffectsLevel,0,100));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
void AFrontierPilot::ProbeGunAudio()
{
    ++FrameIndex;
    if (GunAudio && GunAudio->TestOutput && FrameIndex<=6)
    {
        if (FrameIndex==1)
        {
            const int32 Before=Shared->Debrief.Shots;
            Shoot(1.f/60.f,true,false);
            if (Shared->Debrief.Shots!=Before+1 || GunAudio->Next[0]!=1)
                UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUDIO FAIL trigger"));
            Shoot(.001f,true,false);
            if (GunAudio->Next[0]!=1) UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUDIO FAIL duplicated shot"));
        }
        else QueueReport(Campaign.Classes[FrameIndex-2].Weapon,0);
        return;
    }
    if (GunAudio && GunAudio->Played.load()==6 && GunAudio->Peaks.load()>0)
    {
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_AUDIO PASS role=%d played=6 peakBuffers=%d"),RoleIndex,GunAudio->Peaks.load());
    }
    else if (FrameIndex<400 && GunAudio) return;
    else UE_LOG(LogTemp,Error,TEXT("FRONTIER_AUDIO FAIL no samples played=%d"),GunAudio?GunAudio->Played.load():-1);
    FPlatformMisc::RequestExit(false);
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierGunReportsTest,"Frontier.Data.GunReports",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)
bool FFrontierGunReportsTest::RunTest(const FString&)
{
    auto Bank=MakeShared<FFrontierGunAudio>();
    if (!TestTrue(TEXT("Gunshot bank"),Bank->Load())) return false;
    TSet<uint32> Unique;
    for (const auto& Clip:Bank->Clips)
    {
        float Peak=0; int32 First=Clip.Frames;
        for(int32 J=0;J<Clip.Frames;++J)
        {
            float V=FMath::Abs(Bank->Read(Clip.Offset+2*J));
            if (V>.02f && First==Clip.Frames) First=J;
            Peak=FMath::Max(Peak,V);
        }
        TestTrue(TEXT("Transient starts within 5ms and has headroom"),First<120 && Peak>.18f && Peak<.90f);
        TestTrue(TEXT("Tail ends at zero"),Bank->Read(Clip.Offset+2*Clip.Frames-2)==0);
        Unique.Add(FCrc::MemCrc32(Bank->Samples.GetData()+Clip.Offset,1024));
    }
    TestEqual(TEXT("Distinct attacks"),Unique.Num(),267);
    TestFalse(TEXT("Unknown weapon"),Bank->Emit(TEXT("invalid"),0));
    TestFalse(TEXT("Negative spacing"),Bank->Emit(TEXT("Cyclone"),0,-.01f));
    {
        FrontierReports::FMix Sequence(Bank,48000.f);
        float First[64];
        TestTrue(TEXT("Range first shot"),Bank->Emit(TEXT("Cyclone"),0,.025f));
        TestTrue(TEXT("Range second shot"),Bank->Emit(TEXT("Cyclone"),0,.025f));
        Sequence.OnGenerateAudio(First,UE_ARRAY_COUNT(First));
        TestTrue(TEXT("Range shots staggered within one frame"),Sequence.Voices[0].Pos>0 &&
            FMath::IsNearlyEqual(Sequence.Voices[0].Pos-Sequence.Voices[1].Pos,600.,.01));
        Bank->Delay[0]=0;
    }
    for (const float Rate:{24000.f,44100.f,48000.f})
    {
        FrontierReports::FMix Mixer(Bank,Rate);
        float Buffer[1024];
        bool Audible=true;
        for (const auto& Design:FrontierArsenal::Designs)
        for (int32 Round=0;Round<3;++Round)
        {
            for(int I=0;I<3;++I) Audible &= Bank->Emit(ANSI_TO_TCHAR(Design.Id),I);
            Mixer.OnGenerateAudio(Buffer,UE_ARRAY_COUNT(Buffer));
            float Peak=0.f;
            for(float V:Buffer)
            {
                Audible &= FMath::IsFinite(V) && FMath::Abs(V)<.961f;
                Peak=FMath::Max(Peak,FMath::Abs(V));
            }
            Audible &= Peak>.015f;
        }
        TestTrue(TEXT("Rapid three-seat playback"),Audible);
        Bank->Volume=0;
        TestFalse(TEXT("Muted"),Bank->Emit(TEXT("Cyclone"),1));
        Mixer.OnGenerateAudio(Buffer,UE_ARRAY_COUNT(Buffer));
        for (float V:Buffer) if (V!=0) { AddError(TEXT("Mute did not stop tails")); return false; }
        Bank->Volume=100;
    }
    UE_LOG(LogTemp,Display,TEXT("FRONTIER_GUNBANK models=%d clips=%d distinct=%d rates=3"),Bank->Id.Num(),Bank->Clips.Num(),Unique.Num());
    return !HasAnyErrors();
}
#endif
