#include "FrontierPlaylist.h"
#include "FrontierScore.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Paths.h"
#include "Serialization/Archive.h"
#include "Sound/SoundWaveProcedural.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#endif

namespace FrontierPlaylist
{
    const TCHAR* Title(int32 Index)
    {
        static constexpr const TCHAR* Names[]={
            TEXT("Ignition Line"), TEXT("Black Circuit"), TEXT("Vector Rush"),
            TEXT("Solar Hammer"), TEXT("Pulse Runner"), TEXT("Ghost Squadron"),
            TEXT("Fracture Zone"), TEXT("Zero Horizon"), TEXT("Overpressure"), TEXT("Orbital Dawn")
        };
        static_assert(UE_ARRAY_COUNT(Names)==Count);
        return Valid(Index)?Names[Index]:TEXT("");
    }

    // The .bin extension keeps UE's automatic SoundWave import away from these
    // packaged UFS files. Payload is a standard stereo IMA ADPCM RIFF stream.
    constexpr int32 Rate=32000;
    constexpr int32 Bytes=1024;
    constexpr int32 Frames=1+(Bytes-8);
    constexpr int32 DecodedBytes=Frames*2*sizeof(int16);

    static int32 LE16(const uint8* P) { return P[0]+(int32(P[1])<<8); }
    static uint32 LE32(const uint8* P) { return uint32(LE16(P))+(uint32(LE16(P+2))<<16); }

    static bool Decode(const uint8* Encoded,int16* PCM)
    {
        static constexpr int32 Steps[]={
            7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,
            50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,
            253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,
            1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,
            3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
            10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767
        };
        static constexpr int32 Adjust[]={-1,-1,-1,-1,2,4,6,8};
        static_assert(UE_ARRAY_COUNT(Steps)==89);
        // Two channel headers followed by alternating groups of four bytes.
        // All predictor state is local to the block, including after a skip.
        for (int32 Channel=0;Channel<2;++Channel)
        {
            const uint8* Header=Encoded+4*Channel;
            int32 Index=Header[2];
            if (Index>88 || Header[3]!=0) return false;
            int32 Value=int16(LE16(Header));
            int32 Out=Channel;
            PCM[Out]=int16(Value);
            for (int32 Start=8+4*Channel;Start<Bytes;Start+=8)
                for (int32 N=0;N<8;++N)
                {
                    const int32 Code=(Encoded[Start+N/2]>>((N&1)*4))&15;
                    const int32 Magnitude=Code&7;
                    const int32 Delta=((2*Magnitude+1)*Steps[Index])>>3;
                    Value=FMath::Clamp(Value+((Code&8)?-Delta:Delta),-32768,32767);
                    Index=FMath::Clamp(Index+Adjust[Magnitude],0,88);
                    Out+=2;
                    PCM[Out]=int16(Value);
                }
        }
        return true;
    }
}

// Game thread only. No disk reads, UObject access or allocations in an audio
// callback. At most one reader and half a second of decoded PCM are kept.
struct FFrontierTrack
{
    TUniquePtr<FArchive> Stream;
    int32 Blocks=0;
    int32 FallbackCursor=0;

    bool Open(int32 Index)
    {
        if (!FrontierPlaylist::Valid(Index)) return false;
        const auto File=FPaths::ProjectContentDir()/FString::Printf(TEXT("FrontierData/Music/%02d.bin"),Index+1);
        Stream.Reset(IFileManager::Get().CreateFileReader(*File,FILEREAD_Silent));
        return Stream && Header(*Stream);
    }

    bool Header(FArchive& Ar)
    {
        using namespace FrontierPlaylist;
        const int64 End=Ar.TotalSize();
        if (End<60 || End>12*1024*1024) return false;
        uint8 Chunk[20]={};
        Ar.Serialize(Chunk,12);
        if (Ar.IsError() || FMemory::Memcmp(Chunk,"RIFF",4) || LE32(Chunk+4)!=End-8 ||
            FMemory::Memcmp(Chunk+8,"WAVE",4)) return false;
        bool Format=false;
        for (int32 N=0;N<32 && Ar.Tell()+8<=End;++N)
        {
            Ar.Serialize(Chunk,8);
            const int64 Size=LE32(Chunk+4);
            const int64 Next=Ar.Tell()+Size+(Size&1);
            if (Ar.IsError() || Next>End) return false;
            if (!FMemory::Memcmp(Chunk,"fmt ",4))
            {
                if (Format || Size<20) return false;
                Ar.Serialize(Chunk,20);
                if (Ar.IsError() || LE16(Chunk)!=0x11 || LE16(Chunk+2)!=2 ||
                    LE32(Chunk+4)!=Rate || LE16(Chunk+12)!=Bytes || LE16(Chunk+14)!=4 ||
                    LE16(Chunk+16)!=2 || LE16(Chunk+18)!=Frames) return false;
                Format=true;
            }
            else if (!FMemory::Memcmp(Chunk,"data",4))
            {
                if (!Format || Size%Bytes || Size/Bytes*Frames<2*Rate || Size/Bytes*Frames>360*Rate)
                    return false;
                Blocks=int32(Size/Bytes);
                return true;
            }
            Ar.Seek(Next); // fact, LIST, JUNK, etc.
            if (Ar.IsError()) return false;
        }
        return false;
    }

    bool Read(int16* PCM)
    {
        using namespace FrontierPlaylist;
        if (!Stream || Blocks<=0) return false;
        uint8 Encoded[Bytes];
        Stream->Serialize(Encoded,Bytes);
        if (Stream->IsError() || !Decode(Encoded,PCM)) return false;
        --Blocks;
        return true;
    }

    bool Ending(int32 Queued) const
    {
        return Stream && !Blocks && Queued<=FrontierPlaylist::DecodedBytes;
    }

    bool Fill(USoundWaveProcedural& Wave)
    {
        using namespace FrontierPlaylist;
        if (Stream)
        {
            if (Wave.GetAvailableAudioByteCount()>=8*DecodedBytes) return true;
            int16 PCM[Frames*2];
            for (int32 N=0;N<16 && Blocks && Wave.GetAvailableAudioByteCount()<16*DecodedBytes;++N)
            {
                if (!Read(PCM)) return false;
                Wave.QueueAudio(reinterpret_cast<const uint8*>(PCM),sizeof(PCM));
            }
        }
        else
        {
            // Only used when no local track can be read.
            int16 PCM[2048];
            for (int32 N=0;N<6 && Wave.GetAvailableAudioByteCount()<FrontierScore::Rate;++N)
            {
                for (int16& Sample:PCM)
                {
                    Sample=FrontierScore::Sample(FallbackCursor);
                    FallbackCursor=(FallbackCursor+1)%FrontierScore::Length;
                }
                Wave.QueueAudio(reinterpret_cast<const uint8*>(PCM),sizeof(PCM));
            }
        }
        return true;
    }
};

void UFrontierPlaylist::Release(bool Fade)
{
    if (IsValid(Player))
    {
        if (Fade && Player->IsPlaying() && !Player->bIsPaused)
        {
            Player->bAutoDestroy=true;
            Player->FadeOut(.065f,0.f);
        }
        else
        {
            Player->Stop();
            Player->DestroyComponent();
        }
    }
    Player=nullptr;
    Wave=nullptr;
    Track.Reset();
    Playing=INDEX_NONE;
}

void UFrontierPlaylist::Deinitialize()
{
    Release(false);
    Super::Deinitialize();
}

int32 UFrontierPlaylist::Pump(int32 Choice,int32 Level,int32 Direction)
{
    using namespace FrontierPlaylist;
    if (!Valid(Choice)) Choice=0;
    if (Level<=0)
    {
        if (IsValid(Player) && !Player->bIsPaused) Player->SetPaused(true);
        return Choice;
    }
    const float Gain=.005f*FMath::Min(Level,100);
    if (Playing==Choice && Track && IsValid(Player) && IsValid(Wave))
    {
        // Wait until the last block is audible. Advancing at EOF would cut
        // almost half a second off a track because the queue runs ahead.
        if (Track->Ending(Wave->GetAvailableAudioByteCount()))
            Choice=Step(Playing,1);
        else if (Track->Fill(*Wave))
        {
            if (!FMath::IsNearlyEqual(Player->VolumeMultiplier,Gain)) Player->SetVolumeMultiplier(Gain);
            if (Player->bIsPaused) Player->SetPaused(false);
            if (!Player->IsPlaying()) Player->FadeIn(.16f);
            return Playing;
        }
        else InvalidMask|=1u<<Playing;
    }
    if (!Direction && FPlatformTime::Seconds()<RetryAfter) return Choice;
    Release(true);
    auto Candidate=Choice;
    for (int32 N=0;N<=Count;++N)
    {
        const bool Fallback=N==Count;
        if (Fallback || !(InvalidMask&(1u<<Candidate)))
        {
            auto Next=MakeShared<FFrontierTrack>();
            if (Fallback || Next->Open(Candidate))
            {
                auto* Pending=NewObject<USoundWaveProcedural>(this);
                Pending->SetSampleRate(Fallback?FrontierScore::Rate:Rate);
                Pending->NumChannels=Fallback?1:2;
                Pending->Duration=INDEFINITELY_LOOPING_DURATION;
                Pending->bLooping=false;
                if (Next->Fill(*Pending))
                {
                    Player=UGameplayStatics::CreateSound2D(GetGameInstance(),Pending,Gain,1.f,0.f,nullptr,true,false);
                    if (!Player)
                    {
                        RetryAfter=FPlatformTime::Seconds()+2.;
                        return Choice;
                    }
                    Playing=Candidate;
                    Track=MoveTemp(Next);
                    Wave=Pending;
                    Player->bIsMusic=true;
                    Player->FadeIn(.16f);
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_MUSIC track=%d fallback=%d queued=%d"),
                        Playing+1,int32(Fallback),Wave->GetAvailableAudioByteCount());
                    return Playing;
                }
            }
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_MUSIC unavailable track=%d"),Candidate+1);
            InvalidMask|=1u<<Candidate;
        }
        Candidate=Step(Candidate,Direction<0?-1:1);
    }
    return Choice;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierPlaylistTest,"Frontier.Data.Playlist",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|
    EAutomationTestFlags::CommandletContext|EAutomationTestFlags::ProductFilter)

bool FFrontierPlaylistTest::RunTest(const FString&)
{
    using namespace FrontierPlaylist;
    TestEqual(TEXT("Previous track wraps"),Step(0,-1),Count-1);
    TestEqual(TEXT("Automatic advance wraps"),Step(Count-1,1),0);
    TestFalse(TEXT("Reject invalid track IDs"),Valid(-1) || Valid(Count));
    FFrontierTrack Bad;
    TArray<uint8> Truncated;
    Truncated.AddZeroed(44);
    FMemoryReader Short(Truncated);
    TestFalse(TEXT("Truncated header"),Bad.Header(Short));

    // Independent stereo predictor vector, checked against a reference PCM decode.
    uint8 Raw[Bytes]={};
    int16 PCM[Frames*2];
    Raw[8]=0x77;
    Raw[12]=0xff;
    if (!TestTrue(TEXT("Stereo predictor, low nibble first"), Decode(Raw,PCM) &&
        PCM[0]==0 && PCM[1]==0 && PCM[2]==13 && PCM[3]==-13 &&
        PCM[4]==43 && PCM[5]==-43)) return false;
    Raw[2]=89;
    TestFalse(TEXT("Reject invalid left index"),Decode(Raw,PCM));
    Raw[2]=0;
    Raw[6]=255;
    TestFalse(TEXT("Reject invalid right index"),Decode(Raw,PCM));

    TSet<FString> Titles;
    TSet<uint32> Recordings;
    int64 Samples=0;
    for (int32 I=0;I<Count;++I)
    {
        Titles.Add(Title(I));
        TestEqual(TEXT("Step both directions"),Step(Step(I,1),-1),I);
        FFrontierTrack Asset;
        if (!TestTrue(*FString::Printf(TEXT("Local audio %02d"),I+1),Asset.Open(I))) return false;
        const int32 Blocks=Asset.Blocks;
        int32 Left=0,Right=0;
        uint32 Fingerprint=0;
        if (!TestFalse(TEXT("No advance while frames remain"),Asset.Ending(0))) return false;
        for (int32 N=0;N<Blocks;++N)
        {
            if (!Asset.Read(PCM)) { AddError(FString::Printf(TEXT("Bad audio block %d in track %d"),N,I+1)); return false; }
            Fingerprint=FCrc::MemCrc32(PCM,sizeof(PCM),Fingerprint);
            for (int32 Frame=0;Frame<Frames;++Frame)
            {
                Left=FMath::Max(Left,FMath::Abs(int32(PCM[Frame*2])));
                Right=FMath::Max(Right,FMath::Abs(int32(PCM[Frame*2+1])));
            }
        }
        if (!TestTrue(TEXT("Stereo signal"),Left>1000 && Right>1000) ||
            !TestTrue(TEXT("Advance only after final block drains"),
                !Asset.Read(PCM) && !Asset.Ending(2*DecodedBytes) && Asset.Ending(0))) return false;
        Samples+=int64(Blocks)*Frames;
        Recordings.Add(Fingerprint);

        FFrontierTrack Preview;
        auto* Queue=NewObject<USoundWaveProcedural>();
        Queue->SetSampleRate(Rate);
        Queue->NumChannels=2;
        if (!TestTrue(TEXT("Bounded engine audio queue"),Preview.Open(I) && Preview.Fill(*Queue) &&
            Preview.Fill(*Queue) && Queue->GetAvailableAudioByteCount()==16*DecodedBytes && Preview.Blocks==Blocks-16)) return false;
    }
    if (!TestTrue(TEXT("Every track distinct"),Recordings.Num()==Count && Titles.Num()==Count && !Titles.Contains(TEXT(""))))
        return false;
    AddInfo(FString::Printf(TEXT("FRONTIER_PLAYLIST PASS tracks=%d stereo=1 seconds=%.2f buffer=%d"),
        Count,double(Samples)/Rate,16*DecodedBytes));
    return true;
}
#endif
