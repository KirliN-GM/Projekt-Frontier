#include "FrontierBotRuns.h"
#include "FrontierCareer.h"
#include "FrontierBalance.h"
#include "FrontierEncounterRules.h"
#include "FrontierWeaponClock.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace
{
    constexpr float BotStep=.1f;
    constexpr int32 MaxDetached=128,MaxGuards=1024,MaxBotSteps=12000;

    FString BotSlot(const FGuid& Owner)
    {
        return TEXT("Frontier_C9_Squad_")+Owner.ToString(EGuidFormats::Digits);
    }

    bool BotCount(FArchive& Ar,int32& Count,int32 Limit)
    {
        Ar<<Count;
        return !Ar.IsError() && Count>=0 && Count<=Limit;
    }
}

bool FFrontierBotRun::Valid() const
{
    if(!Ticket.Owner.IsValid() || !Ticket.Run.IsValid() || !FrontierMissions::Playable(Ticket.Map) ||
       Ticket.Role<0 || Ticket.Role>=6 || Ticket.TeamSize<2 || Ticket.TeamSize>3 ||
       Ticket.Team || Ticket.PvP || Bots.Num()>=Ticket.TeamSize || Time<0 || Time>MaxBotSteps ||
       Action<0 || Action>MaxBotSteps*3 || !(Transit>=0 && Transit<=300) ||
       Budget<0 || KillXP<0 || Reward.XP<0 || Reward.Credits<0 || Reward.Supplies<0 ||
       Reward.Objectives<0 || Defeated.Num()+Enemies.Num()>MaxGuards) return false;
    for(const FFighter& B:Bots)
    {
        if(!(B.MaxHP>0 && B.HP>=0 && B.HP<=B.MaxHP && B.Reduction>=0 && B.Reduction<=1 &&
             B.Hit>0 && B.Respawn>=0 && B.Respawn<=60) || B.Lives<0 || B.Lives>3 ||
           !FrontierTraining::Valid(30,B.TalentMask) || !FrontierWeaponClock::Timing(B.Capacity,B.Rate,B.Reload) ||
            !FrontierWeaponClock::Magazine(B.Capacity,B.Ammo,B.Delay,B.Loading)) return false;
    }
    for(const FEnemy& E:Enemies)
        if(!FrontierEncounters::IsUnit(E.Id) || E.Sector<0 ||
           !(E.HP>0 && FMath::IsFinite(E.HP) && E.Delay>=0 && E.Delay<=60 &&
               FMath::IsFinite(E.SpawnHP) && E.SpawnHP>=E.HP)) return false;
    for(const int32 Id:Defeated)
        if(!FrontierEncounters::IsDrop(Id))
            return false;
    return true;
}

void FFrontierBotRun::Advance()
{
    if(State!=EState::Running) return;
    if(++Time>=MaxBotSteps || !Bots.ContainsByPredicate([](const FFighter& B){return B.Lives>0;}))
    {
        State=EState::Defeat;
        return;
    }

    // Non-graphical approximation. Engage successive sectors with the actual
    // remaining health pools. Respawn at a checkpoint and operate objectives
    // autonomously. The former owner supplies no inputs, damage or extra life.
    Transit=FMath::Max(0.f,Transit-BotStep);
    int32 Alive=0;
    for(FFighter& B:Bots)
    {
        if(B.Lives<=0) continue;
        if(B.HP<=0)
        {
            B.Respawn=FMath::Max(0.f,B.Respawn-BotStep);
            if(B.Respawn>0) continue;
            B.HP=B.MaxHP;
            B.Ammo=B.Capacity;
            B.Loading=0;
            B.Delay=.35f;
        }
        ++Alive;
        FrontierWeaponClock::Advance(BotStep,B.Capacity,B.Rate,B.Reload,!Enemies.IsEmpty() && Transit<=0,
            B.Ammo,B.Delay,B.Loading,
            [&](){return !Enemies.IsEmpty() && Transit<=0;},
            [&]()
            {
                auto& E=Enemies.Last();
                E.HP-=B.Hit*(FrontierEncounters::Unit(E.Id).Rank==3?
                    FrontierBalance::BossPenetration(Ticket.Map,B.TalentMask):1.f);
                if(E.HP<=0)
                {
                    if(FrontierEncounters::Unit(E.Id).Rank<3) Defeated.Add(E.Id);
                    const int32 Sector=E.Sector;
                    Enemies.Pop(EAllowShrinking::No);
                    if(Enemies.IsEmpty() || Enemies.Last().Sector!=Sector) Transit=2.f;
                }
                return true;
            });
    }
    // Detached PvE companions have no world positions. While at least one
    // remains alive their current target stays engaged. A wipe resets every
    // surviving pool, including when a checkpoint respawn is still pending.
    if(!Alive)
    {
        for(auto& E:Enemies) E.HP=E.SpawnHP;
        return;
    }
    if(Transit>0) return;
    if(Enemies.IsEmpty())
    {
        int32 Earned=0;
        for(int32 Id:Defeated) Earned+=FrontierEncounters::Unit(Id).XP;
        Reward.XP+=FrontierEncounters::XP(KillXP,Budget,Earned);
        Reward.Deaths=3;
        Reward.bEligible=true;
        State=EState::Victory;
        return;
    }

    // Limit simultaneous attacks, as in the patrol combat loop. Alternate
    // living targets and respect armour, wind-up and recovery times.
    for(int32 I=Enemies.Num()-1;I>=FMath::Max(0,Enemies.Num()-2);--I)
    {
        auto& E=Enemies[I];
        if(E.Sector!=Enemies.Last().Sector) break;
        E.Delay=FMath::Max(0.f,E.Delay-BotStep);
        if(E.Delay>0) continue;
        const auto& Unit=FrontierEncounters::Unit(E.Id);
        const bool Boss=Unit.Rank==3;
        const auto& Attack=Boss?FrontierEncounters::Finals[Ticket.Map-1].Actions[Action%6]:Unit.Attacks[Action%2];
        const float Hit=Boss?FrontierBalance::BossDamage(Ticket.Map,Attack.Power):Attack.Power;
        E.Delay=(Boss?1.f:1.55f+float(FrontierEncounters::BaseId(E.Id)%4)*.21f)+Attack.Delay;
        for(int32 J=0;J<Bots.Num();++J)
        {
            auto& Target=Bots[(Action+J)%Bots.Num()];
            if(Target.HP<=0 || Target.Lives<=0) continue;
            Target.HP=FMath::Max(0.f,Target.HP-Hit*(1.f-Target.Reduction));
            if(Target.HP<=0 && --Target.Lives>0) Target.Respawn=2.f;
            break;
        }
        ++Action;
    }
}

// Save only bounded, numeric, detached state. No profiles, actor addresses or
// inventory copies. A run can resume even if the player is now a different class.
bool FFrontierBotRun::Serialize(FArchive& Ar,uint32 Version)
{
    if(Version<1 || Version>SnapshotVersion) return false;
    Ar<<Ticket.Owner<<Ticket.Run<<Ticket.Map<<Ticket.Role<<Ticket.TeamSize;
    Ar<<Reward.XP<<Reward.Credits<<Reward.Supplies<<Reward.Objectives;
    Ar<<Budget<<KillXP<<Time<<Action<<Transit;
    int32 Count=Bots.Num();
    if(!BotCount(Ar,Count,2)) return false;
    if(Ar.IsLoading()) Bots.SetNum(Count);
    for(auto& B:Bots)
    {
        Ar<<B.HP<<B.MaxHP<<B.Reduction<<B.Hit<<B.Rate<<B.Reload<<B.Delay<<B.Loading<<B.Respawn;
        Ar<<B.Capacity<<B.Ammo<<B.Lives;
        if(Version>=2) Ar<<B.TalentMask;
        else if(Ar.IsLoading()) B.TalentMask=0;
    }
    Count=Enemies.Num();
    if(!BotCount(Ar,Count,MaxGuards)) return false;
    if(Ar.IsLoading()) Enemies.SetNum(Count);
    for(auto& E:Enemies)
    {
        Ar<<E.Id<<E.Sector<<E.HP<<E.Delay;
        if(Version>=3) Ar<<E.SpawnHP;
        else if(Ar.IsLoading()) E.SpawnHP=E.HP; // v1/v2 did not retain the pre-detachment cap
    }
    Count=Defeated.Num();
    if(!BotCount(Ar,Count,MaxGuards)) return false;
    if(Ar.IsLoading()) Defeated.SetNum(Count);
    for(int32& Id:Defeated) Ar<<Id;
    uint8 Outcome=uint8(State);
    Ar<<Outcome;
    if(Outcome>uint8(EState::Defeat) || Ar.IsError()) return false;
    State=EState(Outcome);
    Reward.bEligible=State==EState::Victory;
    Reward.Deaths=3;
    return Valid();
}

bool UFrontierBotRuns::Save(const FGuid& Owner)
{
    TArray<uint8> Bytes;
    FMemoryWriter Ar(Bytes);
    uint32 Version=FFrontierBotRun::SnapshotVersion;
    Ar<<Version;
    int32 Count=0;
    for(const auto& Run:Runs) if(Run.Ticket.Owner==Owner) ++Count;
    if(!BotCount(Ar,Count,MaxDetached)) return false;
    for(auto& Run:Runs)
        if(Run.Ticket.Owner==Owner && !Run.Serialize(Ar,Version)) return false;
    uint32 Sum=FCrc::MemCrc32(Bytes.GetData(),Bytes.Num());
    Ar<<Sum;
    return !Ar.IsError() && UGameplayStatics::SaveDataToSlot(Bytes,BotSlot(Owner),0);
}

void UFrontierBotRuns::Resume(UFrontierCareer& Career)
{
    const FGuid Owner=Career.OwnerId();
    if(!Owner.IsValid() || Career.IsTransientCareer() || Loaded.Contains(Owner)) return;
    const auto Slot=BotSlot(Owner);
    if(!UGameplayStatics::DoesSaveGameExist(Slot,0))
    {
        Loaded.Add(Owner);
        return;
    }
    TArray<uint8> Bytes;
    if(!UGameplayStatics::LoadDataFromSlot(Bytes,Slot,0) || Bytes.Num()<12 || Bytes.Num()>4*1024*1024)
        return;
    FMemoryReader Ar(Bytes);
    uint32 Sum=0,Version=0;
    Ar.Seek(Bytes.Num()-4);
    Ar<<Sum;
    if(FCrc::MemCrc32(Bytes.GetData(),Bytes.Num()-4)!=Sum) return;
    Ar.Seek(0);
    Ar<<Version;
    int32 Count=0;
    if(Version<1 || Version>FFrontierBotRun::SnapshotVersion || !BotCount(Ar,Count,MaxDetached)) return;
    TArray<FFrontierBotRun> PendingRuns;
    TSet<FGuid> Seen;
    for(int32 I=0;I<Count;++I)
    {
        FFrontierBotRun Run;
        if(!Run.Serialize(Ar,Version) || Run.Ticket.Owner!=Owner || Seen.Contains(Run.Ticket.Run)) return;
        Seen.Add(Run.Ticket.Run);
        if(FrontierDeferred::Pending(Run.Ticket)) PendingRuns.Add(MoveTemp(Run));
    }
    if(Ar.Tell()!=Bytes.Num()-4) return;
    Runs.Append(MoveTemp(PendingRuns));
    Loaded.Add(Owner);
}

bool UFrontierBotRuns::Detach(UFrontierCareer& Career,FFrontierBotRun&& Run)
{
    if(Career.IsTransientCareer() || Run.Ticket.Owner!=Career.OwnerId() || !Run.Valid() ||
       Run.State!=FFrontierBotRun::EState::Running || Run.Time!=0) return false;
    Resume(Career);
    if(!Loaded.Contains(Run.Ticket.Owner) || Runs.ContainsByPredicate([&](const FFrontierBotRun& R){
        return R.Ticket.Owner==Run.Ticket.Owner && R.Ticket.Run==Run.Ticket.Run;})) return false;
    // Save first, then queue. A crash between these writes leaves a snapshot
    // without a ticket, which Resume ignores. Never vacate a seat on I/O error.
    const auto Ticket=Run.Ticket;
    Runs.Add(MoveTemp(Run));
    if(Save(Ticket.Owner) && FrontierDeferred::Queue(Career,Ticket,0)) return true;
    Runs.Pop(EAllowShrinking::No);
    return false;
}

UWorld* UFrontierBotRuns::GetTickableGameObjectWorld() const
{
    return !IsTemplate() && GetGameInstance()?GetGameInstance()->GetWorld():nullptr;
}

void UFrontierBotRuns::Tick(float DeltaSeconds)
{
    if(!(DeltaSeconds>0 && FMath::IsFinite(DeltaSeconds))) return;
    Debt+=FMath::Min(DeltaSeconds,.5f);
    while(Debt>=BotStep)
    {
        Debt-=BotStep;
        for(int32 I=Runs.Num()-1;I>=0;--I)
        {
            auto& Run=Runs[I];
            const bool Retry=Run.State!=FFrontierBotRun::EState::Running;
            Run.Advance();
            if(Run.State==FFrontierBotRun::EState::Running) continue;
            if(Retry)
            {
                // Combat is over. Reuse its counter for a five-second I/O
                // retry interval without extending the mission time budget.
                Run.Action=(Run.Action+1)%50;
                if(Run.Action!=0) continue;
            }
            const bool Won=Run.State==FFrontierBotRun::EState::Victory;
            const bool Sent=Won?FrontierDeferred::Publish(Run.Ticket,true,Run.Reward,Run.Defeated):
                FrontierDeferred::Publish(Run.Ticket,false);
            if(!Sent) continue;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_BOT_RESULT map=%d won=%d"),Run.Ticket.Map,int32(Won));
            const FGuid Owner=Run.Ticket.Owner;
            Runs.RemoveAtSwap(I);
            Save(Owner);
        }
    }
}
