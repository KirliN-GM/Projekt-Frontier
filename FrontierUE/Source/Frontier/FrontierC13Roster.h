#pragma once
#include "FrontierC13Local.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS

// Local UE integration only. Ordinary Link tests keep their original wire format.
// A new join uses the otherwise-empty reconnect proof. Once admitted, the
// existing server-generated resume key is the only way to recover that seat.
struct FFrontierC13Roster
{
    struct FEntry
    {
        int32 Account=0;
        int32 Role=INDEX_NONE;
        FGuid Ticket;
        bool Departed=false,Forfeited=false;
    };
    TArray<FEntry> Members;
    FString Mission, AuthorityKey, Claim;
    bool Settled=false,Won=false;
    int32 Paid=0;
    int32 Lobby=0, DirectoryPort=0;

    static bool ReadTicket(const FString& Value,FGuid& Out)
    {
        return Value.Len()==32 && FGuid::ParseExact(Value,EGuidFormats::Digits,Out) && Out.IsValid();
    }

    bool Load(int32 Map,int32 Count,FGuid& Run,bool Restore,int32 ArenaRule=0)
    {
        AuthorityKey=FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_SERVER_KEY"));
        Mission=FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_MISSION"));
        Claim=FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_CLAIM"));
        FGuid Group;
        if(!ReadTicket(Claim,Group) || Claim!=Claim.ToLower() || !ReadTicket(Mission,Run) || AuthorityKey.Len()!=64 ||
           (ArenaRule ? (ArenaRule<1 || ArenaRule>4 || Restore || (Count!=2 && Count!=6 && Count!=10)) : (Count<2 || Count>3)) ||
           !LexTryParseString(DirectoryPort,*FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_PORT"))) ||
           DirectoryPort<1024 || DirectoryPort>65535 ||
           !LexTryParseString(Lobby,*FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_LOBBY"))) || Lobby<=0)
            return false;
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        const auto Unclaimed=FString::Printf(TEXT("{\"lobby\":%d,\"mission\":\"%s\"}"),Lobby,*Mission);
        const auto Query=FString::Printf(TEXT("{\"lobby\":%d,\"mission\":\"%s\",\"claim\":\"%s\"}"),Lobby,*Mission,*Claim);
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        int32 Host=0, Level=0, Room=0;
        FString Bound;
        if(!Api.Post(TEXT("handoff"),Query,AuthorityKey,200) ||
           !Api.Data->TryGetNumberField(TEXT("map"),Level) || Level!=Map ||
           !Api.Data->TryGetNumberField(TEXT("lobby"),Room) || Room!=Lobby ||
           !Api.Data->TryGetStringField(TEXT("mission"),Bound) || Bound!=Mission) return false;
        if(Api.Data->TryGetBoolField(TEXT("finished"),Settled) && Settled)
        {
            // The previous server could have died after commit, before receiving its receipt.
            return Restore && Api.Data->TryGetBoolField(TEXT("won"),Won) &&
                Api.Data->TryGetNumberField(TEXT("rewards"),Paid) && Paid>=0 && Paid<=Count && (Won || Paid==0);
        }
        int32 Size=0,Mode=0;
        if(ArenaRule)
        {
            if(!Api.Data->TryGetNumberField(TEXT("size"),Size) || Size!=Count/2 ||
               !Api.Data->TryGetNumberField(TEXT("mode"),Mode) || Mode!=ArenaRule) return false;
        }
        else if(Api.Data->HasField(TEXT("mode"))) return false;
        if(!Api.Data->TryGetNumberField(TEXT("host"),Host) || Host<=0 ||
           !Api.Data->TryGetArrayField(TEXT("members"),Rows) || Rows->Num()!=Count) return false;
        for(const auto& Json:*Rows)
        {
            if(!Json.IsValid() || Json->Type!=EJson::Object) return false;
            const auto Pilot=Json->AsObject();
            FEntry NewMember;
            FString Ticket;
            if(!Pilot.IsValid() || !Pilot->TryGetNumberField(TEXT("id"),NewMember.Account) ||
               NewMember.Account<=0 || (Members.IsEmpty() && NewMember.Account!=Host) ||
               !Pilot->TryGetNumberField(TEXT("role"),NewMember.Role) || NewMember.Role<0 || NewMember.Role>=6) return false;
            int32 Side=-1;
            if(ArenaRule && (!Pilot->TryGetNumberField(TEXT("team"),Side) || Side!=Members.Num()%2)) return false;
            if(Pilot->TryGetStringField(TEXT("ticket"),Ticket))
            {
                if(!ReadTicket(Ticket,NewMember.Ticket)) return false;
            }
            else
            {
                if(!Restore || !Pilot->HasTypedField<EJson::Null>(TEXT("ticket")) ||
                   !Pilot->TryGetBoolField(TEXT("forfeited"),NewMember.Forfeited)) return false;
                NewMember.Departed=true;
            }
            for(const auto& Existing:Members)
                if(Existing.Account==NewMember.Account || (!NewMember.Departed && Existing.Ticket==NewMember.Ticket)) return false;
            Members.Add(NewMember);
        }
        // Verify that the service cannot allocate a second authority for this run.
        if(ArenaRule)
        {
            const FGuid Other=FGuid::NewGuid();
            const auto Invalid=FString::Printf(TEXT("{\"lobby\":%d,\"mission\":\"%s\",\"claim\":\"%s\"}"),
                Lobby,*Mission,*Other.ToString(EGuidFormats::Digits).ToLower());
            return Api.Post(TEXT("handoff"),Invalid,AuthorityKey,409);
        }
        return Api.Post(TEXT("handoff"),Unclaimed,AuthorityKey,409);
    }

    int32 Resolve(const FGuid& Ticket,int32 Role) const
    {
        return Members.IndexOfByPredicate([&](const FEntry& Member)
        {
            return Member.Role==Role && Member.Ticket.IsValid() && Member.Ticket==Ticket;
        });
    }

    bool Depart(int32 Slot,int32 Lives) const
    {
        if(!Members.IsValidIndex(Slot)) return false;
        const auto Query=FString::Printf(TEXT("{\"lobby\":%d,\"mission\":\"%s\",\"id\":%d,\"claim\":\"%s\"}"),
            Lobby,*Mission,Members[Slot].Account,*Claim);
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        bool Ok=false;
        if(!Api.Post(Lives>0?TEXT("forfeit"):TEXT("release"),Query,AuthorityKey,200) ||
           !Api.Data->TryGetBoolField(TEXT("ok"),Ok) || !Ok) return false;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 DEPART seat=%d lives=%d penalty=%d"),Slot,Lives,Lives>0?180:0);
        return true;
    }

    bool CompleteArena(int32 Winner,int32 Eligible) const
    {
        if(Winner<0 || Winner>2 || Eligible<0 || Eligible>Members.Num()) return false;
        const auto Body=FString::Printf(TEXT("{\"mission\":\"%s\",\"lobby\":%d,\"winner\":%d,\"claim\":\"%s\"}"),
            *Mission,Lobby,Winner,*Claim);
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        for(int32 Attempt=0;Attempt<2;++Attempt)
        {
            FString Bound;
            bool Duplicate=false;
            int32 Rewards=-1,Team=-1;
            if(!Api.Post(TEXT("pvp-finish"),Body,AuthorityKey,200) ||
               !Api.Data->TryGetStringField(TEXT("mission"),Bound) || Bound!=Mission ||
               !Api.Data->TryGetBoolField(TEXT("duplicate"),Duplicate) || (Attempt && !Duplicate) ||
               !Api.Data->TryGetNumberField(TEXT("winner"),Team) || Team!=Winner ||
               !Api.Data->TryGetNumberField(TEXT("rewards"),Rewards) || Rewards!=Eligible) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 PVP winner=%d rewards=%d duplicate=1"),Winner,Eligible);
        return true;
    }

    bool Complete(uint32 Eligible,bool Victory) const
    {
        if((Eligible>>Members.Num()) || (!Victory && Eligible)) return false;
        TArray<FString> Accounts;
        for(int32 I=0;I<Members.Num();++I)
            if(Eligible & (1u<<I)) Accounts.Add(FString::FromInt(Members[I].Account));
        const auto Body=FString::Printf(TEXT("{\"mission\":\"%s\",\"lobby\":%d,\"won\":%s,\"claim\":\"%s\",\"eligible\":[%s]}"),
            *Mission,Lobby,Victory?TEXT("true"):TEXT("false"),*Claim,*FString::Join(Accounts,TEXT(",")));
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        for(int32 Attempt=0;Attempt<2;++Attempt)
        {
            FString Bound;
            bool Duplicate=false;
            int32 Rewards=0;
            if(!Api.Post(TEXT("finish"),Body,AuthorityKey,200) ||
               !Api.Data->TryGetStringField(TEXT("mission"),Bound) || Bound!=Mission ||
               !Api.Data->TryGetBoolField(TEXT("duplicate"),Duplicate) || (Attempt && !Duplicate) ||
               !Api.Data->TryGetNumberField(TEXT("rewards"),Rewards) || Rewards!=Accounts.Num()) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 SETTLED seats=%d rewards=%d duplicate=1"),Members.Num(),Accounts.Num());
        return true;
    }
};
#endif
