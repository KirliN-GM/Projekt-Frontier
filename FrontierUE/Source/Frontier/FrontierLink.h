#pragma once
#include "CoreMinimal.h"
#include "FrontierSession.h"
#include "FrontierDeferred.h"
#include "FrontierCreature.h"

class AFrontierPilot;
class AFrontierHUD;
class APlayerController;
class FSocket;
class FInternetAddr;
struct FFrontierLineQuality;
struct FFrontierClass;
struct FFrontierLinkedLoadout;

// UE local integration runs use localhost only. Network input never contains a target seat or position.
// The server and clients are the same build. No platform ABI is used for online play.
struct FFrontierLink
{
    static bool Requeue(AFrontierPilot& P);
    static bool Train(AFrontierPilot& P,int32 Size,int32 Role);
    static bool Boot(AFrontierPilot& P);
    static bool TestClient(const AFrontierPilot& P);
    static bool Open(AFrontierPilot& P,bool Create);
    static void Poll(AFrontierPilot& P,float Dt);
    static bool Draw(AFrontierHUD& HUD,AFrontierPilot& P);
    void Step(AFrontierPilot& P,APlayerController* PC,float Dt);
    ~FFrontierLink();
private:
    friend class FFrontierLinkedGearTest;
    enum { Max=10, Targets=3, Hello=1, Input=2, State=3, Leave=4, Busy=5, Settled=6, Confirm=7 };
    struct FRow
    {
        float X=0,Y=0,Z=0,Yaw=0,HP=0;
        int32 Role=0,Lives=3,Team=0,Online=1,Fire=0;
        // Pilot: cast anchor, remaining time and cooldown. Hostile: locked attack point and tell.
        float AX=0,AY=0,AZ=0,PowerLeft=0,PowerCooldown=0,Armor=0,Reload=0;
        uint16 Ammo=0,Effects=0;
        float TraceCm=0;
        FVector At() const { return FVector(X,Y,Z); }
        FVector Anchor() const { return FVector(AX,AY,AZ); }
        void Lock(FVector V){ AX=V.X; AY=V.Y; AZ=V.Z; }
        void Place(FVector V){ X=V.X; Y=V.Y; Z=V.Z; }
    };
    struct FCanister
    {
        float X=0,Y=0,Z=0,HP=0;
        uint32 Bursts=0;
        FVector At() const { return FVector(X,Y,Z); }
    };
    enum EPhase : uint8 { Lobby, Landing, Defence, Uplink, Transit, Finale, Extraction, Summary };
    struct FRoute
    {
        float X=0,Y=0,Z=0,Progress=0;
        uint8 Phase=Lobby,ReadyMask=0,TerminalMask=0,TransitMask=0;
        uint8 Actions=0,Campaign=0,Resumed=0,Split=0;
        uint8 Kits[3]={2,2,2},Retries=0;
        uint8 Hop[3]={},Jumps=0;
        // The authority selects a fixture and publishes its checksum. Only
        // Pocket and Expected (last seen total stock) are read from input.
        uint8 Gear=0,Stock[3][3]={},Pocket=255,Expected=0;
        uint32 LoadoutCRC=0;
        FVector Goal() const { return FVector(X,Y,Z); }
        void Mark(FVector Point){ X=Point.X; Y=Point.Y; Z=Point.Z; }
    };
    struct FPacket
    {
        uint32 Magic=0x46523C02,Op=0,Sequence=0,Ack=0,Mask=0;
        FGuid Run,Key;
        int32 Map=0,Count=0,Duel=0,Seat=-1,Joined=0,Started=0,Winner=-1,Stage=0;
        float Forward=0,Right=0,Angle=0;
        int32 Firing=0;
        uint32 Cast=0,Menu=0,FinalBoss=0,BossKills=0;
        FCanister Fuel;
        uint32 BrokenLo=0,BrokenHi=0;
        uint64 Broken() const { return (uint64(BrokenHi)<<32)|BrokenLo; }
        FRoute Route;
        FrontierArena::FBoard Board;
        FRow Rows[Max+Targets];
    };
    struct FSeat
    {
        FGuid Owner,Key;
        TSharedPtr<FInternetAddr> Address;
        double Last=0,Respawn=0;
        uint32 Ack=0,Cast=0;
        FVector Motion=FVector::ZeroVector,Origin=FVector::ZeroVector;
        float Delay=0;
        float RushLeft=0;
        FVector RushAxis=FVector::ZeroVector;
        uint32 Contacts=0;
        double DodgeUntil=0,HealUntil=0,HopUntil=0;
        FVector Launch=FVector::ZeroVector,LandingSpot=FVector::ZeroVector;
        bool PendingCast=false,Menu=false;
        bool Fire=false,Departed=false,Published=false,Confirmed=false,ReadyToPlay=false;
    };
    TSharedPtr<FrontierArena::FMatch> Arena;
    bool Practice=false,Audit=false,Reforming=false;
    FGuid LastKeys[Max],LastOwners[Max];
    int32 LastRoles[Max]={};
    void ReopenArena(AFrontierPilot& P);
    void Retain(AFrontierPilot& P);
    double RetryAt=0;
    int32 AuditTicks=0;
    void BeginArena(AFrontierPilot& P,const FrontierArena::FBoard& B);
    void TrainBots(AFrontierPilot& P,float Dt);
    void MarkArena(AFrontierHUD& HUD,AFrontierPilot& P);
    bool Expedition=false,ReadyVote=false,DodgeTap=false,KitTap=false,JumpTap=false,ReloadTap=false;
    FGuid Proof;
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
    TSharedPtr<struct FFrontierC13Roster> LocalRoster;
    // Loopback QA only. Each synthetic seat has its own UDP endpoint and save.
    struct FProbeSeat
    {
        TSharedPtr<FFrontierLink> Connection;
        TStrongObjectPtr<UFrontierCareer> Profile;
        int32 Role=0;
    };
    TArray<FProbeSeat> ProbeSeats;
    bool IsProbeSeat=false;
#endif
    TSharedPtr<FFrontierLineQuality> Quality;
    // Keep each tap alive until one of its input packets is acknowledged.
    uint32 ActionFirst[4]={};
    double ActionUntil[4]={};
    double PhaseTime=0,NextSave=0;
    FVector SectorCentre=FVector::ZeroVector;
    int32 Respawns=0,HostExits=0;
    bool SavedRestored=false,LeftForTest=false;
    void StartHop(AFrontierPilot& P,int32 I,FVector Intent);
    void CampaignStep(AFrontierPilot& P,float Dt);
    void CampaignInput(AFrontierPilot& P,FPacket& D);
    bool LocateSector(AFrontierPilot& P,int32 Index);
    void SetPhase(EPhase Phase);
    bool UsesTouch() const;
    void ReadPads(AFrontierPilot& P,APlayerController& PC,FPacket& D,float Dt);
    void DrawPads(AFrontierHUD& HUD,AFrontierPilot& P);
    bool Persist(AFrontierPilot& P,bool Load,int32 Decision=-1);
    bool Remember(AFrontierPilot& P,bool Load);
    void AuditMission(AFrontierPilot& P);
    FSocket* Socket=nullptr;
    TSharedPtr<FInternetAddr> ServerAddress;
    FPacket World,View;
    TSharedPtr<FFrontierLinkedLoadout> Loadouts[3];
    uint8 ChosenPocket=255,ExpectedStock=0;
    bool EquipSeat(const TArray<FFrontierClass>& Classes,int32 Index,int32 Role,const FPacket& V,bool Fresh);
    bool MatchLoadouts(const TArray<FFrontierClass>& Classes,const FPacket& V);
    const FFrontierClass& Loadout(const AFrontierPilot& P,int32 Index,int32 Role) const;
    uint32 GearDigest(int32 Joined) const;
    void UseEquippedKit(int32 I,uint8 Slot,uint8 Expected);
    bool GearAudit(const TArray<FFrontierClass>& Classes);

    FSeat Seats[Max];
    FCrewSeat Models[Max];
    FFrontierCreature Foes[Targets];
    struct FBrain { float Delay=0; int32 Step=0,Phase=0,Remaining=0; bool Echo=false; };
    FBrain Brains[Targets];
    bool Status=false,SkillTap=false,Trial=false,FullTrial=false;
    uint32 CastSerial=0,LastBurst=0,Casters=0,BarrelShooters=0,BossShooters=0;
    int32 PausedShots=0,Heals=0,Shields=0;
    int32 DuelHits[2]={};
    bool TrialHit=false,FirstVolley=false,BossGate=false;
    bool MouseCaptured=false,FireTap=false;
    int32 BestVolley=0;
    FVector Framing=FVector::ZeroVector;
    FPacket LastSent;
    double SawBurst=0,LastCast=0;
    bool ShortFixture() const { return CombatProbe && !FullTrial; }
    TWeakObjectPtr<class UStaticMeshComponent> Tank;
    TWeakObjectPtr<class UStaticMeshComponent> Guardians[Max][6];
    FPacket Presented;
    int32 LastMap=0,Port=0;
    bool WaitingForTeam=false,CombatProbe=false,Receipt=false;
    double AllConfirmedAt=0;
    int32 ConfirmAttempts=0;
    int32 HitCount=0;
    double TravelAt=0;
    FString SideName;
    FrontierDeferred::FTicket Claim;
    bool Authority=false,Headless=false,Probe=false,Failed=false,Returning=false,Collected=false;
    bool ConfirmingExit=false,Injected=false,Fixed=false,Watching=false,Printed=false,Screen=false;
    double Born=0,Start=0,Now=0,Last=0,Finish=0,LastSend=0,LastState=0,LastReport=0;
    int32 Self=-1,Watched=-1,Switches=0,Seen=0,Sent=0,Skipped=0,Rejected=0,StageHits=0;
    float Distance=0,Turn=0,CurrentYaw=0;
    uint32 Serial=0,Frame=0;
    FVector Predicted=FVector::ZeroVector;
    FString Error;
    bool IsDuel() const { return World.Duel==1; }
    bool PvP() const { return IsDuel() || World.Count>=6; }
    bool DuelSpawns(AFrontierPilot& P);
    bool StartSocket(int32 Port);
    void Close();
    void Send(const FPacket& Data,const FInternetAddr& To);
    void Receive(AFrontierPilot& P);
    void Register(AFrontierPilot& P,const FGuid& Owner,int32 Role,TSharedPtr<FInternetAddr> From,FGuid PreviousKey={},uint32 ResumeCast=0);
    FrontierDeferred::FTicket Ticket(int32 Index) const;
    void Accept(AFrontierPilot& P,const FPacket& Data);
    void Command(AFrontierPilot& P,const FPacket& Data,int32 Index);
    void Snapshot(AFrontierPilot& P);
    void Simulate(AFrontierPilot& P,float Dt);
    void Wave(AFrontierPilot& P,bool Boss=false);
    bool ClearPath(AFrontierPilot& P,FVector From,FVector To,double Height=110.) const;
    void ProjectFields(AFrontierPilot& P,float Dt);
    void Engage(AFrontierPilot& P,float Dt);
    void Rush(AFrontierPilot& P,float Dt);
    FVector Walk(AFrontierPilot& P,const FPacket& V,int32 Index,FVector From,FVector Motion,float Dt) const;
    void EnemyTurn(AFrontierPilot& P,float Dt);
    void CastInput(AFrontierPilot& P,FPacket& D);
    void PresentCombat(AFrontierPilot& P,float Dt);
    void DrawCombat(AFrontierHUD& HUD,AFrontierPilot& P);
    void CombatAudit();
    bool VerifyFields(AFrontierPilot& P);
    void ShootVolley(AFrontierPilot& P,float Dt);
    void DamagePilot(AFrontierPilot& P,int32 Target,float Damage);
    void Hit(AFrontierPilot& P,int32 Target,float Damage);
    void End(AFrontierPilot& P,int32 WinningTeam);
    void Controls(AFrontierPilot& P,APlayerController* PC,float Dt);
    void Return(AFrontierPilot& P,bool Final);
    void Present(AFrontierPilot& P,APlayerController* PC,float Dt);
    void Report(AFrontierPilot& P);
    void ContinueTest(AFrontierPilot& P);
    void Fail(const TCHAR* What);
};
