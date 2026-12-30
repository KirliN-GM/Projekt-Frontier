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
    };
    TArray<FEntry> Members;
    FString Mission, AuthorityKey;
    int32 Lobby=0, DirectoryPort=0;

    static bool ReadTicket(const FString& Value,FGuid& Out)
    {
        return Value.Len()==32 && FGuid::ParseExact(Value,EGuidFormats::Digits,Out) && Out.IsValid();
    }

    bool Load(int32 Map,int32 Count,FGuid& Run)
    {
        AuthorityKey=FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_SERVER_KEY"));
        Mission=FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_MISSION"));
        if(!ReadTicket(Mission,Run) || AuthorityKey.Len()!=64 || Count<2 || Count>3 ||
           !LexTryParseString(DirectoryPort,*FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_PORT"))) ||
           DirectoryPort<1024 || DirectoryPort>65535 ||
           !LexTryParseString(Lobby,*FPlatformMisc::GetEnvironmentVariable(TEXT("FRONTIER_C13_LOBBY"))) || Lobby<=0)
            return false;
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        const auto Query=FString::Printf(TEXT("{\"lobby\":%d,\"mission\":\"%s\"}"),Lobby,*Mission);
        const TArray<TSharedPtr<FJsonValue>>* Rows=nullptr;
        int32 Host=0, Level=0, Room=0;
        FString Bound;
        if(!Api.Post(TEXT("handoff"),Query,AuthorityKey,200) ||
           !Api.Data->TryGetNumberField(TEXT("map"),Level) || Level!=Map ||
           !Api.Data->TryGetNumberField(TEXT("lobby"),Room) || Room!=Lobby ||
           !Api.Data->TryGetStringField(TEXT("mission"),Bound) || Bound!=Mission ||
           !Api.Data->TryGetNumberField(TEXT("host"),Host) || Host<=0 ||
           !Api.Data->TryGetArrayField(TEXT("members"),Rows) || Rows->Num()!=Count) return false;
        for(const auto& Json:*Rows)
        {
            if(!Json.IsValid() || Json->Type!=EJson::Object) return false;
            const auto Pilot=Json->AsObject();
            FEntry NewMember;
            FString Ticket;
            if(!Pilot.IsValid() || !Pilot->TryGetNumberField(TEXT("id"),NewMember.Account) ||
               NewMember.Account<=0 || (Members.IsEmpty() && NewMember.Account!=Host) ||
               !Pilot->TryGetNumberField(TEXT("role"),NewMember.Role) || NewMember.Role<0 || NewMember.Role>=6 ||
               !Pilot->TryGetStringField(TEXT("ticket"),Ticket) || !ReadTicket(Ticket,NewMember.Ticket)) return false;
            for(const auto& Existing:Members)
                if(Existing.Account==NewMember.Account || Existing.Ticket==NewMember.Ticket) return false;
            Members.Add(NewMember);
        }
        // Verify that the service cannot allocate a second authority for this run.
        return Api.Post(TEXT("handoff"),Query,AuthorityKey,409);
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
        const auto Query=FString::Printf(TEXT("{\"lobby\":%d,\"mission\":\"%s\",\"id\":%d}"),
            Lobby,*Mission,Members[Slot].Account);
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        bool Ok=false;
        if(!Api.Post(Lives>0?TEXT("forfeit"):TEXT("release"),Query,AuthorityKey,200) ||
           !Api.Data->TryGetBoolField(TEXT("ok"),Ok) || !Ok) return false;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 DEPART seat=%d lives=%d penalty=%d"),Slot,Lives,Lives>0?180:0);
        return true;
    }

    bool Complete(uint32 Eligible,bool Won) const
    {
        if((Eligible>>Members.Num()) || (!Won && Eligible)) return false;
        TArray<FString> Accounts;
        for(int32 I=0;I<Members.Num();++I)
            if(Eligible & (1u<<I)) Accounts.Add(FString::FromInt(Members[I].Account));
        const auto Body=FString::Printf(TEXT("{\"mission\":\"%s\",\"lobby\":%d,\"won\":%s,\"eligible\":[%s]}"),
            *Mission,Lobby,Won?TEXT("true"):TEXT("false"),*FString::Join(Accounts,TEXT(",")));
        FrontierC13::FProbe Api{DirectoryPort,nullptr};
        for(int32 Attempt=0;Attempt<2;++Attempt)
        {
            FString Bound;
            bool Duplicate=false;
            int32 Rewards=0;
            if(!Api.Post(TEXT("finish"),Body,AuthorityKey,200) ||
               !Api.Data->TryGetStringField(TEXT("mission"),Bound) || Bound!=Mission ||
               !Api.Data->TryGetBoolField(TEXT("duplicate"),Duplicate) || Duplicate!=(Attempt!=0) ||
               !Api.Data->TryGetNumberField(TEXT("rewards"),Rewards) || Rewards!=Accounts.Num()) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_C13 SETTLED seats=%d rewards=%d duplicate=1"),Members.Num(),Accounts.Num());
        return true;
    }
};
#endif
