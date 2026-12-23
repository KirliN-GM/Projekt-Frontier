#pragma once

#include "CoreMinimal.h"
#include "Components/AudioComponent.h"
#include "Containers/StringConv.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

// Tools/PilotVoice.ps1 writes one small bank per class/language. The subtitle and
// its three recordings are indexed together, never resolved by a translated key.
namespace FrontierPilotVoice
{
    constexpr int32 Rate=22050, Voices=3, Actions=6, Lines=2*Actions;
    enum EAction : int32 { Power, Reload, Kill, Dodge, Hurt, Fire };

    struct FClip
    {
        int32 Offset=0, Bytes=0;
    };

    struct FBank
    {
        int32 Role=INDEX_NONE;
        bool English=false;
        TArray<uint8> Samples;
        FString Captions[Lines];
        FClip Clips[Lines][Voices];

        bool Parse(int32 NewRole,bool NewEnglish)
        {
            Role=INDEX_NONE;
            const uint8* Data=Samples.GetData();
            const int32 Count=Samples.Num();
            if(NewRole<0 || NewRole>=5 || Count<8 || Count>8+Lines*(182+Voices*(4+8*Rate)) ||
               FMemory::Memcmp(Data,"PVA1",4) || Data[4]!=NewRole || Data[5]!=int32(NewEnglish) ||
               Data[6]!=Voices || Data[7]!=Lines)return false;

            int32 Pos=8;
            for(int32 I=0;I<Lines;I++)
            {
                if(Count-Pos<2)return false;
                const int32 Size=int32(Data[Pos]) | (int32(Data[Pos+1])<<8);
                Pos+=2;
                if(Size<1 || Size>180 || Size>Count-Pos)return false;
                const FUTF8ToTCHAR Caption(reinterpret_cast<const ANSICHAR*>(Data+Pos),Size);
                if(Caption.Length()<1 || Caption.Length()>45)return false;
                Captions[I]=FString(Caption.Length(),Caption.Get());
                Pos+=Size;
                for(auto& Clip:Clips[I])
                {
                    if(Count-Pos<4)return false;
                    uint32 Bytes=0;
                    FMemory::Memcpy(&Bytes,Data+Pos,4);
                    Pos+=4;
                    if((Bytes&1) || Bytes<Rate/2 || Bytes>Rate*8 || Bytes>uint32(Count-Pos))return false;
                    Clip={Pos,int32(Bytes)};
                    Pos+=int32(Bytes);
                }
            }
            if(Pos!=Count)return false;
            Role=NewRole;
            English=NewEnglish;
            return true;
        }

        bool Load(int32 NewRole,bool NewEnglish)
        {
            if(NewRole<0 || NewRole>=5)return false;
            if(Role==NewRole && English==NewEnglish)return true;
            Role=INDEX_NONE;
            const FString File=FString::Printf(TEXT("FrontierData/Pilot%s%d.bin"),NewEnglish?TEXT("EN"):TEXT("PL"),NewRole);
            if(FFileHelper::LoadFileToArray(Samples,*(FPaths::ProjectContentDir()/File)) && Parse(NewRole,NewEnglish))return true;
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_PILOT_VOICE Invalid or missing bank %s"),*File);
            return false;
        }

        USoundWaveProcedural* Queue(UObject* Owner,int32 Line,int32 Voice) const
        {
            if(Role==INDEX_NONE || Line<0 || Line>=Lines || Voice<0 || Voice>=Voices)return nullptr;
            const auto& Clip=Clips[Line][Voice];
            auto* Wave=NewObject<USoundWaveProcedural>(Owner);
            Wave->SetSampleRate(Rate);
            Wave->NumChannels=1;
            Wave->Duration=float(Clip.Bytes)/(Rate*2);
            Wave->bLooping=false;
            Wave->QueueAudio(Samples.GetData()+Clip.Offset,Clip.Bytes);
            return Wave;
        }
    };

    struct FSnapshot
    {
        float HP=0;
        int32 Kills=0, Ammo=0;
        bool Powered=false, Reloading=false, Dodging=false, Secondary=false;
    };

    // Independent RNG: changing the voice must not affect loot, combat or the campaign.
    // Events are edges observed on the next tick, never a backlog to play after a pause.
    struct FDirector
    {
        FRandomStream Random{int32(FPlatformTime::Cycles())};
        FSnapshot Last;
        bool Tracking=false;
        int32 LastLine=INDEX_NONE;
        float Gap=0, SinceShot=2, Cooldown[Actions]{};

        int32 Advance(const FSnapshot& Now,float Dt,bool Available)
        {
            Gap=FMath::Max(0.f,Gap-Dt);
            for(float& T:Cooldown)T=FMath::Max(0.f,T-Dt);
            SinceShot+=Dt;
            const FSnapshot Prev=Last;
            Last=Now;
            if(!Tracking){Tracking=true;return INDEX_NONE;}
            const bool Shot=Now.Ammo<Prev.Ammo && Now.Secondary==Prev.Secondary;
            const bool OpeningFire=Shot && SinceShot>=1.2f;
            if(Shot)SinceShot=0;
            if(!Available || Gap>0)return INDEX_NONE;

            const bool Started[Actions]={
                Now.Powered && !Prev.Powered, Now.Reloading && !Prev.Reloading,
                Now.Kills>Prev.Kills, Now.Dodging && !Prev.Dodging, Now.HP<Prev.HP, OpeningFire
            };
            constexpr float Chance[Actions]={1.f,.72f,.55f,.52f,.37f,.48f};
            for(int32 Action=0;Action<Actions;Action++)
            {
                if(!Started[Action] || Cooldown[Action]>0)continue;
                Cooldown[Action]=2.f; // A burst of damage gets just one roll.
                if(Random.FRand()>=Chance[Action])continue;
                Gap=Random.FRandRange(7.f,12.f);
                Cooldown[Action]=20.f;
                const int32 Candidate=2*Action+Random.RandRange(0,1);
                LastLine=Candidate==LastLine ? (Candidate^1) : Candidate;
                return LastLine;
            }
            return INDEX_NONE;
        }
    };

    struct FPlayback
    {
        FBank Bank;
        FDirector Director;
        TWeakObjectPtr<UAudioComponent> Channel;
        bool Preview=false;
        int32 Style=0;
        float Remaining=0;

        void Stop()
        {
            if(auto* Player=Channel.Get())Player->Stop();
            Channel.Reset();
            Remaining=0;
            Preview=false;
        }

        void Play(UObject* Owner,int32 Role,bool English,int32 Voice,int32 Line,float Gain,bool IsPreview,FString& Subtitle)
        {
            Stop();
            Subtitle.Reset();
            if(!Bank.Load(Role,English))return;
            auto* Wave=Bank.Queue(Owner,Line,Voice);
            if(!Wave)return;
            if(auto* Player=UGameplayStatics::SpawnSound2D(Owner,Wave,Gain))
            {
                Channel=Player;
                Style=Voice;
                Preview=IsPreview;
                Remaining=Wave->Duration+.15f;
                Subtitle=Bank.Captions[Line];
                UE_LOG(LogTemp,Verbose,TEXT("FRONTIER_PILOT_VOICE role=%d en=%d voice=%d line=%d preview=%d"),
                    Role,int32(English),Voice,Line,int32(IsPreview));
            }
        }

        void Update(float Dt,bool CanPreview,bool CanSpeak,int32 Role,bool English,int32 Voice,float Gain,FString& Subtitle)
        {
            if(Remaining<=0)return;
            Remaining-=Dt;
            auto* Player=Channel.Get();
            if(!Player || Remaining<=0 || !(Preview?CanPreview:CanSpeak) ||
               Role!=Bank.Role || English!=Bank.English || Voice!=Style)
            {
                Stop();
                Subtitle.Reset();
            }
            else if(!FMath::IsNearlyEqual(Player->VolumeMultiplier,Gain))Player->SetVolumeMultiplier(Gain);
        }
        ~FPlayback(){Stop();}
    };
}
