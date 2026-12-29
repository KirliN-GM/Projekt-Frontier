#pragma once

#include "CoreMinimal.h"
#include "FrontierVoiceIds.h"
#include "Async/Async.h"
#include "Components/AudioComponent.h"
#include "Containers/StringConv.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

// One bank resident per speaker. Original IDs retain their cooked PVA1 files.
// The four additional voices are in a distinct PVA1 bank per class/language.
namespace FrontierPilotVoice
{
    constexpr int32 Rate=22050, Actions=6, Lines=2*Actions;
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
        int32 First=0;

        bool Parse(int32 NewRole,bool NewEnglish,bool Expanded=false)
        {
            Role=INDEX_NONE;
            First=Expanded?OriginalVoices:0;
            const int32 SizeOfCast=Expanded?ExtraVoices:OriginalVoices;
            const uint8* Data=Samples.GetData();
            const int32 Count=Samples.Num();
            if(NewRole<0 || NewRole>=6 || Count<8 || Count>8+Lines*(182+SizeOfCast*(4+8*Rate)) ||
               FMemory::Memcmp(Data,"PVA1",4) || Data[4]!=NewRole || Data[5]!=int32(NewEnglish) ||
               Data[6]!=SizeOfCast || Data[7]!=Lines)return false;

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
                for(int32 V=First; V<First+SizeOfCast; ++V)
                {
                    if(Count-Pos<4)return false;
                    uint32 Bytes=0;
                    FMemory::Memcpy(&Bytes,Data+Pos,4);
                    Pos+=4;
                    if((Bytes&1) || Bytes<Rate/2 || Bytes>Rate*8 || Bytes>uint32(Count-Pos))return false;
                    Clips[I][V]={Pos,int32(Bytes)};
                    Pos+=int32(Bytes);
                }
            }
            if(Pos!=Count)return false;
            Role=NewRole;
            English=NewEnglish;
            return true;
        }

        bool Load(int32 NewRole,bool NewEnglish,int32 Voice=0)
        {
            if(NewRole<0 || NewRole>=6 || !ValidVoice(Voice))return false;
            const bool Expanded=Voice>=OriginalVoices;
            if(Role==NewRole && English==NewEnglish && Expanded==(First!=0))return true;
            Role=INDEX_NONE;
            const FString File=FString::Printf(TEXT("FrontierData/%s%s%d.bin"),Expanded?TEXT("Cast"):TEXT("Pilot"),NewEnglish?TEXT("EN"):TEXT("PL"),NewRole);
            if(FFileHelper::LoadFileToArray(Samples,*(FPaths::ProjectContentDir()/File)) && Parse(NewRole,NewEnglish,Expanded))return true;
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_PILOT_VOICE Invalid or missing bank %s"),*File);
            return false;
        }

        FString CaptionFor(int32 Line,int32 Voice) const
        {
            if(!English && Role==5 && Line==9 && (Voice==5 || Voice==6))
                return TEXT("Oberwałam! Idę dalej.");
            return Captions[Line];
        }

        USoundWaveProcedural* Queue(UObject* Owner,int32 Line,int32 Voice) const
        {
            if(Role==INDEX_NONE || Line<0 || Line>=Lines || !ValidVoice(Voice) ||
                (Voice>=OriginalVoices)!=(First!=0))return nullptr;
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

    // Both scripted and unscripted exchanges fetch only raw bank data in the
    // background. Spawning waves/components stays on the game thread.
    using FBankRef=TSharedPtr<FBank,ESPMode::ThreadSafe>;
    inline TFuture<FBankRef> ReadAsync(int32 Id,bool EN,int32 Style)
    {
        return Async(EAsyncExecution::ThreadPool,[Id,EN,Style]()
        {
            FBankRef Buf=MakeShared<FBank,ESPMode::ThreadSafe>();
            Buf->Load(Id,EN,Style);
            return Buf;
        });
    }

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
        bool Tracking=false, NewAction=false;
        int32 LastLine=INDEX_NONE;
        float Gap=0, SinceShot=2, Cooldown[Actions]{};

        int32 Advance(const FSnapshot& Now,float Dt,bool Available)
        {
            Gap=FMath::Max(0.f,Gap-Dt);
            for(float& T:Cooldown)T=FMath::Max(0.f,T-Dt);
            SinceShot+=Dt;
            const FSnapshot Prev=Last;
            Last=Now;
            NewAction=false;
            if(!Tracking){Tracking=true;return INDEX_NONE;}
            const bool Shot=Now.Ammo<Prev.Ammo && Now.Secondary==Prev.Secondary;
            const bool OpeningFire=Shot && SinceShot>=1.2f;
            if(Shot)SinceShot=0;
            const bool Started[Actions]={
                Now.Powered && !Prev.Powered, Now.Reloading && !Prev.Reloading,
                Now.Kills>Prev.Kills, Now.Dodging && !Prev.Dodging, Now.HP<Prev.HP, OpeningFire
            };
            // Observe edges even while busy. A previously planned squad
            // response is stale as soon as the situation has changed.
            for(bool Began:Started) NewAction|=Began;
            if(!Available || Gap>0)return INDEX_NONE;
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

    // Pairs refer to existing localized class utterances in PilotVoice.json.
    // Each event has two possible responses. No combat state is changed by a call.
    struct FReply
    {
        int32 Role=INDEX_NONE, Line=INDEX_NONE, Voice=0;
        bool Valid() const { return Role>=0 && Role<6 && Line>=0 && Line<Lines && Voice>=0 && Voice<Voices; }
    };

    inline FReply Response(int32 From,int32 Line,int32 Voice,int32 Variant)
    {
        if(From<0 || From>=6 || Line<0 || Line>=Lines || Voice<0 || Voice>=Voices)return {};
        struct FOption {int32 Index,Cue;};
        // Rows are power, reload, kill, dodge, hurt, opening fire. Columns are
        // two responses and a spare when the speaker would answer themselves.
        static constexpr FOption Pairs[Actions][3]={
            {{0,7},{1,10},{3,10}},
            {{4,11},{1,11},{0,10}},
            {{3,5},{1,4},{0,6}},
            {{0,7},{4,11},{1,11}},
            {{2,10},{2,11},{1,11}},
            {{0,7},{3,10},{1,11}}
        };
        const int32 Action=Line/2;
        FOption Pick=Pairs[Action][Variant&1];
        if(Pick.Index==From)Pick=Pairs[Action][2];
        // Keep the response relevant to the line that just played.
        if(Action==Power && From==2)Pick=Variant&1?FOption{1,6}:FOption{3,6};
        if(Action==Power && From==4)Pick=Variant&1?FOption{2,6}:FOption{0,6};
        if(Action==Kill && From==0 && Line==5)Pick=Variant&1?FOption{3,10}:FOption{1,7};
        if(Action==Hurt && From==2)Pick=Variant&1?FOption{1,11}:FOption{4,11};
        if(Action==Dodge && From==0)Pick=Variant&1?FOption{4,11}:FOption{1,11};
        if(Action==Fire && From==0)Pick=Variant&1?FOption{1,10}:FOption{4,11};
        if(Action==Fire && From==1)Pick=Variant&1?FOption{0,7}:FOption{3,10};
        if(Action==Reload && From==1)Pick=Variant&1?FOption{0,10}:FOption{4,11};
        if(Action==Reload && From==4)Pick=Variant&1?FOption{1,11}:FOption{0,10};
        if(Action==Kill && From==1)Pick=Variant&1?FOption{0,6}:FOption{3,5};
        if(Action==Reload && From==3 && (Variant&1))Pick=FOption{5,11};
        if(Action==Power && From==1 && !(Variant&1))Pick=FOption{5,0};
        const int32 Style=(Voice+1+Pick.Index%2)%Voices;
        return {Pick.Index,Pick.Cue,Style};
    }

    struct FExchange
    {
        FReply Next;
        int32 Caller=INDEX_NONE,Style=INDEX_NONE;
        bool English=false;
        float Wait=0.f;
        void Plan(FReply Clip,int32 Role,int32 Voice,bool EN,float Delay)
        {
            Next=Clip; Caller=Role; Style=Voice; English=EN; Wait=Delay;
        }
        bool Matches(bool Free,int32 Role,int32 Voice,bool EN) const
        {
            return Free && Caller==Role && Style==Voice && English==EN;
        }
        void Clear(){Next={};Caller=INDEX_NONE;Wait=0.f;}
    };

    struct FPlayback
    {
        FBank Bank;
        FDirector Director;
        FExchange Exchange;
        TFuture<TSharedPtr<FBank,ESPMode::ThreadSafe>> Loading;
        float ReplyCooldown=0.f;
        int32 ReplyRole=INDEX_NONE, LastResponse=INDEX_NONE;
        TWeakObjectPtr<UAudioComponent> Channel;
        bool Preview=false;
        int32 Style=0;
        float Remaining=0;

        void CancelReply()
        {
            Exchange.Clear();
            Loading={};
        }

        int32 Observe(const FSnapshot& State,float Dt,bool OpenMic,bool NewReport)
        {
            const int32 Line=Director.Advance(State,Dt,OpenMic && !NewReport && Remaining<=0 && !Exchange.Next.Valid());
            if(Exchange.Next.Valid() && (Director.NewAction || NewReport)) CancelReply();
            return Line;
        }

        void Stop()
        {
            if(auto* Player=Channel.Get())Player->Stop();
            Channel.Reset();
            Remaining=0;
            Preview=false;
            ReplyRole=INDEX_NONE;
            CancelReply();
        }

        void RespondLater(bool Enabled,int32 Line)
        {
            if(!Enabled || Preview || Remaining<=0 || ReplyCooldown>0.f || !Channel.IsValid() ||
                Exchange.Next.Valid() || ReplyRole!=INDEX_NONE)return;
            const int32 Action=Line/2;
            if(Director.Random.FRand()>(Action==Hurt || Action==Reload?.80f:.50f))return;
            int32 Variant=Director.Random.RandRange(0,1);
            FReply Reply=Response(Bank.Role,Line,Style,Variant);
            if(Reply.Role*Lines+Reply.Line==LastResponse)Reply=Response(Bank.Role,Line,Style,Variant^1);
            if(!Reply.Valid())return;
            Exchange.Plan(Reply,Bank.Role,Style,Bank.English,Remaining+Director.Random.FRandRange(.13f,.34f));
            Loading=ReadAsync(Reply.Role,Bank.English,Reply.Voice);
        }

        void UpdateReply(UObject* Owner,float Dt,bool Free,int32 Role,int32 Voice,bool English,float Gain,FString& Subtitle)
        {
            ReplyCooldown=FMath::Max(0.f,ReplyCooldown-Dt);
            if(!Exchange.Next.Valid() && ReplyRole==INDEX_NONE)return;
            if(!Exchange.Matches(Free,Role,Voice,English))
            {
                if(ReplyRole!=INDEX_NONE){Stop();Subtitle.Reset();}
                else CancelReply();
                return;
            }
            if(!Exchange.Next.Valid())return;
            Exchange.Wait-=Dt;
            if(Exchange.Wait>0.f || Remaining>0.f)return;
            if(Exchange.Wait<-.25f || !Loading.IsValid()){CancelReply();return;}
            if(!Loading.IsReady())return;
            const FReply Reply=Exchange.Next;
            Exchange.Next={};
            const auto Buf=Loading.Get();
            Loading={};
            if(!Buf || Buf->Role!=Reply.Role || Buf->English!=English)return;
            if(auto* Wave=Buf->Queue(Owner,Reply.Line,Reply.Voice))
            {
                if(auto* Player=UGameplayStatics::SpawnSound2D(Owner,Wave,Gain*.90f))
                {
                    Channel=Player;
                    ReplyRole=Reply.Role;
                    LastResponse=Reply.Role*Lines+Reply.Line;
                    Remaining=Wave->Duration+.14f;
                    Subtitle=Buf->CaptionFor(Reply.Line,Reply.Voice);
                    ReplyCooldown=Director.Random.FRandRange(15.f,23.f);
                    UE_LOG(LogTemp,Verbose,TEXT("FRONTIER_CREW from=%d partner=%d line=%d"),Role,ReplyRole,Reply.Line);
                }
            }
        }

        void Play(UObject* Owner,int32 Role,bool English,int32 Voice,int32 Line,float Gain,bool IsPreview,FString& Subtitle)
        {
            Stop();
            Subtitle.Reset();
            if(!Bank.Load(Role,English,Voice))return;
            auto* Wave=Bank.Queue(Owner,Line,Voice);
            if(!Wave)return;
            if(auto* Player=UGameplayStatics::SpawnSound2D(Owner,Wave,Gain))
            {
                Channel=Player;
                Style=Voice;
                Preview=IsPreview;
                Remaining=Wave->Duration+.15f;
                Subtitle=Bank.CaptionFor(Line,Voice);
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
                if((Remaining<=0 || !Player) && Exchange.Next.Valid() && CanSpeak &&
                    Exchange.Matches(true,Role,Voice,English))
                {
                    if(Player)Player->Stop();
                    Channel.Reset();
                    Remaining=0.f;
                }
                else Stop();
                Subtitle.Reset();
            }
            else
            {
                const float Desired=ReplyRole==INDEX_NONE?Gain:Gain*.90f;
                if(!FMath::IsNearlyEqual(Player->VolumeMultiplier,Desired))Player->SetVolumeMultiplier(Desired);
            }
        }
        ~FPlayback(){Stop();}
    };
}
