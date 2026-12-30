#pragma once

#include "CoreMinimal.h"

// Plain snapshots for the lobby, HUD and results. Neither credentials nor
// permission lists belong in these structures, even on a private host.
struct FFrontierMember
{
    int32 Id=0;
    FString Name;
    int32 Role=INDEX_NONE;
    int32 Lives=0;
    bool bIdle=false;
    bool bLeft=false;
};

struct FFrontierRoom
{
    int32 Id=0;
    int32 Map=0;
    int32 Host=0;
    int32 Stage=0; // Cleared gates. Zero means the insertion point.
    bool bPrivate=false;
    bool bStarted=false;
    bool bFinished=false;
    bool bWon=false;
    FGuid Run; // One identity for the whole mission, independent of the current leader.
    TArray<FFrontierMember> Members; // Host first before launch, stable by account during combat.
};

// One authority for all lobbies, independent of the lifetime of a map or pawn.
// Game-thread callers pass authenticated account IDs, never a nickname as the
// acting principal. Register, Friend and SetGuild feed trusted directory data.
// Tick must run on unpaused real time. This class has no network transport.
class FFrontierSquad
{
public:
    static constexpr int32 Capacity=3;
    static constexpr int32 LivesPerPlayer=3;
    static constexpr int32 GraceSeconds=30;
    static constexpr int32 PenaltySeconds=180;

    bool Register(int32 Id,const FString& Name);
    bool Friend(int32 A,int32 B);
    bool SetGuild(int32 Id,int32 Guild);
    void RestorePenalty(int32 Id,int32 RemainingSeconds);
    bool Create(int32 Id,int32 Map,int32 Role,const FString& Pin=FString());
    bool Join(int32 Id,int32 RoomId,int32 Role,const FString& Pin=FString());
    bool Invite(int32 Host,const FString& Name);
    bool InviteFriend(int32 Host,int32 Id);
    bool InviteGuild(int32 Host,int32 Id);
    bool Kick(int32 Host,int32 Id);
    bool Choose(int32 Id,int32 Role);
    bool SetMap(int32 Host,int32 Map);
    bool Regroup(int32 Host);
    bool Relaunch(int32 Host,int32 Map,const FGuid& Previous);
    bool Start(int32 Host);
    bool Leave(int32 Id);
    bool DetachBots(int32 RoomId,int32 EliminatedOwner);
    bool Disconnect(int32 Id);
    bool Reconnect(int32 Id);
    bool Checkpoint(int32 RoomId,int32 Stage);
    bool Die(int32 Id);
    bool Finish(int32 RoomId,bool Won);
    void Tick(double DeltaSeconds);

    int32 Ban(int32 Id) const;
    int32 Grace(int32 Id) const;
    int32 RoomOf(int32 Id) const;
    bool Eligible(int32 RoomId,int32 Id) const;
    bool Invited(int32 RoomId,int32 Id) const;
    bool CanAct(int32 Id) const;
    FFrontierRoom Room(int32 RoomId) const;
    FFrontierMember Member(int32 Id) const;
    TArray<FFrontierRoom> List() const;

private:
    friend class UFrontierSession;
    friend class FFrontierReliefTest;
    // Only the local session may replace its temporary callsign after a save.
    bool SetLocalCallsign(const FString& Name);
    struct FAccount
    {
        FString Name;
        int32 Guild=0;
        TSet<int32> Friends;
        int32 Current=0;
        double BannedUntil=0;
        double ReconnectBy=0;
    };
    struct FLobby
    {
        FFrontierRoom View;
        FString Pin;
        TSet<int32> Invitations;
        TSet<int32> Kicked;
        FFrontierMember* Find(int32 Id);
        void CheckDefeat();
    };

    double Clock=0;
    int32 NextRoom=1;
    TMap<int32,FAccount> Accounts;
    TMap<FString,int32> Names;
    TMap<int32,FLobby> Rooms;

    bool Available(int32 Id) const;
    bool Offer(int32 Host,int32 Id);
    bool Depart(int32 Id,bool Forfeit,double When);
    void Admit(FLobby& Lobby,int32 Id,int32 Role);
    void SelectLeader(FLobby& Lobby);
};
