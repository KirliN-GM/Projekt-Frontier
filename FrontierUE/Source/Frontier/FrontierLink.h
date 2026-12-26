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

// C9 uses localhost only. Network input never contains a target seat or position.
// The server and clients are the same build. No platform ABI is used for online play.
struct FFrontierLink
{
    static bool Boot(AFrontierPilot& P);
    static bool TestClient(const AFrontierPilot& P);
    static bool Open(AFrontierPilot& P,bool Create);
    static void Poll(AFrontierPilot& P,float Dt);
    static bool Draw(AFrontierHUD& HUD,AFrontierPilot& P);
    void Step(AFrontierPilot& P,APlayerController* PC,float Dt);
    ~FFrontierLink();
private:
    enum { Max=10, Targets=3, Hello=1, Input=2, State=3, Leave=4, Busy=5, Settled=6, Confirm=7 };
    struct FRow
    {
        float X=0,Y=0,Z=0,Yaw=0,HP=0;
        int32 Role=0,Lives=3,Team=0,Online=1,Fire=0;
        FVector At() const { return FVector(X,Y,Z); }
        void Place(FVector V){ X=V.X; Y=V.Y; Z=V.Z; }
    };
    struct FPacket
    {
        uint32 Magic=0x46523903,Op=0,Sequence=0,Ack=0,Mask=0;
        FGuid Run,Key;
        int32 Map=0,Count=0,Seat=-1,Joined=0,Started=0,Winner=-1,Stage=0;
        float Forward=0,Right=0,Angle=0;
        int32 Firing=0;
        FRow Rows[Max+Targets];
    };
    struct FSeat
    {
        FGuid Owner,Key;
        TSharedPtr<FInternetAddr> Address;
        double Last=0,NextShot=0,Respawn=0;
        uint32 Ack=0;
        FVector Motion=FVector::ZeroVector,Origin=FVector::ZeroVector;
        int32 Ammo=0;
        bool Fire=false,Departed=false,Published=false,Confirmed=false,ReadyToPlay=false;
    };
    FSocket* Socket=nullptr;
    TSharedPtr<FInternetAddr> ServerAddress;
    FPacket World,View;
    FSeat Seats[Max];
    FCrewSeat Models[Max];
    FFrontierCreature Foes[Targets];
    double Attack[Targets]={};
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
    bool PvP() const { return World.Count>=6; }
    bool StartSocket(int32 Port);
    void Close();
    void Send(const FPacket& Data,const FInternetAddr& To);
    void Receive(AFrontierPilot& P);
    void Register(AFrontierPilot& P,const FGuid& Owner,int32 Role,TSharedPtr<FInternetAddr> From);
    FrontierDeferred::FTicket Ticket(int32 Index) const;
    void Accept(AFrontierPilot& P,const FPacket& Data);
    void Command(AFrontierPilot& P,const FPacket& Data,int32 Index);
    void Snapshot(AFrontierPilot& P);
    void Simulate(AFrontierPilot& P,float Dt);
    void Wave(AFrontierPilot& P);
    void Hit(AFrontierPilot& P,int32 Target,float Damage);
    void End(AFrontierPilot& P,int32 WinningTeam);
    void Controls(AFrontierPilot& P,APlayerController* PC,float Dt);
    void Return(AFrontierPilot& P,bool Final);
    void Present(AFrontierPilot& P,APlayerController* PC,float Dt);
    void Report(AFrontierPilot& P);
    void ContinueTest(AFrontierPilot& P);
    void Fail(const TCHAR* What);
};
