#include "FrontierSquad.h"
#include "FrontierCallsign.h"
#include "FrontierLoadoutRules.h"
#include "FrontierMissions.h"
#include "Internationalization/TextChar.h"

namespace FrontierSquadRules
{
    static bool ValidRole(int32 Role)
    {
        return Role>=0 && Role<FrontierStash::RoleCount;
    }

    static bool ValidPin(const FString& Pin)
    {
        if (Pin.Len()!=3) return false;
        for (TCHAR C : Pin) if (C<TEXT('0') || C>TEXT('9')) return false;
        return true;
    }

    // FChar::ToLower works only for ASCII. FTextChar uses Unicode lowercasing
    // independent of the UI locale. Retain the Polish letters on non-ICU hosts.
    static FString LookupName(const FString& Name)
    {
        if (!FrontierCallsign::Valid(Name)) return FString();
        FString Key;
        for (int32 Pos=0;Pos<Name.Len();)
        {
            int32 Width=0;
            const UTF32CHAR Code=FTextChar::GetCodepoint(*Name+Pos,&Width);
            if (Width<1 || Pos+Width>Name.Len() || Code<32 || Code==127) return FString();
            UTF32CHAR Lower=FTextChar::ToLower(Code);
#if !UE_ENABLE_ICU
            constexpr TCHAR UpperPL[]=TEXT("ĄĆĘŁŃÓŚŹŻ");
            constexpr TCHAR LowerPL[]=TEXT("ąćęłńóśźż");
            for (int32 N=0;N<9;++N) if (Code==UTF32CHAR(UpperPL[N])) Lower=UTF32CHAR(LowerPL[N]);
#endif
            if (!FTextChar::AppendCodepointToString(Lower,Key)) return FString();
            Pos+=Width;
        }
        return Key;
    }
}

FFrontierMember* FFrontierSquad::FLobby::Find(int32 Id)
{
    return View.Members.FindByPredicate([Id](const FFrontierMember& M){return M.Id==Id;});
}

void FFrontierSquad::FLobby::CheckDefeat()
{
    if (!View.bStarted || View.bFinished) return;
    for (const auto& M : View.Members) if (!M.bLeft && M.Lives>0) return;
    View.bFinished=true;
}

bool FFrontierSquad::Register(int32 Id,const FString& Name)
{
    const FString Key=FrontierSquadRules::LookupName(Name);
    if (Id<=0 || Key.IsEmpty()) return false;
    if (const int32* Existing=Names.Find(Key)) return *Existing==Id;
    if (Accounts.Contains(Id)) return false;
    Names.Add(Key,Id);
    Accounts.Add(Id).Name=Name;
    return true;
}

bool FFrontierSquad::SetLocalCallsign(const FString& Name)
{
    using FrontierSquadRules::LookupName;
    const FString Key=LookupName(Name);
    if (Key.IsEmpty() || !Accounts.Contains(1)) return false;
    // Rebuild local aliases together, so Mira -> Mira02 -> Mira never leaves
    // permanent suffixes. Validate the entire change before updating any room.
    const TCHAR* Bots[]={TEXT("Mira"),TEXT("Atlas"),TEXT("Żmija")};
    FString Proposed[4]={Name};
    for(int32 I=1;I<4;++I)
    {
        Proposed[I]=Bots[I-1];
        if(Key==LookupName(Proposed[I])) Proposed[I]+=TEXT("02");
    }
    for(int32 I=0;I<4;++I)
    {
        if(!Accounts.Contains(I+1)) continue;
        const int32* Taken=Names.Find(LookupName(Proposed[I]));
        if(Taken && (*Taken<1 || *Taken>4)) return false;
    }
    for(int32 I=1;I<=4;++I)
        if(const auto* User=Accounts.Find(I)) Names.Remove(LookupName(User->Name));
    for(int32 I=1;I<=4;++I)
        if(auto* User=Accounts.Find(I))
        {
            User->Name=Proposed[I-1];
            Names.Add(LookupName(User->Name),I);
            if(FLobby* Lobby=Rooms.Find(User->Current))
                if(auto* Entry=Lobby->Find(I)) Entry->Name=User->Name;
        }
    return true;
}

bool FFrontierSquad::Friend(int32 A,int32 B)
{
    if (A==B || !Accounts.Contains(A) || !Accounts.Contains(B)) return false;
    Accounts.FindChecked(A).Friends.Add(B);
    Accounts.FindChecked(B).Friends.Add(A);
    return true;
}

bool FFrontierSquad::SetGuild(int32 Id,int32 Guild)
{
    FAccount* User=Accounts.Find(Id);
    if (!User || Guild<0) return false;
    User->Guild=Guild;
    return true;
}

void FFrontierSquad::RestorePenalty(int32 Id,int32 RemainingSeconds)
{
    FAccount* User=Accounts.Find(Id);
    if (!User || User->Current || RemainingSeconds<=0) return;
    User->BannedUntil=FMath::Max(User->BannedUntil,Clock+FMath::Min(PenaltySeconds,RemainingSeconds));
}

bool FFrontierSquad::Available(int32 Id) const
{
    const FAccount* User=Accounts.Find(Id);
    return User && !User->Current && Clock>=User->BannedUntil;
}

void FFrontierSquad::Admit(FLobby& Lobby,int32 Id,int32 Role)
{
    FAccount& User=Accounts.FindChecked(Id);
    User.Current=Lobby.View.Id;
    Lobby.View.Members.Add(FFrontierMember{Id,User.Name,Role,LivesPerPlayer});
    // An invite is single use. Entering a different room also declines it.
    for (auto& Pair : Rooms) Pair.Value.Invitations.Remove(Id);
}

bool FFrontierSquad::Create(int32 Id,int32 Map,int32 Role,const FString& Pin)
{
    if (!Available(Id) || !FrontierMissions::Playable(Map) || !FrontierSquadRules::ValidRole(Role) ||
        (!Pin.IsEmpty() && !FrontierSquadRules::ValidPin(Pin)) || NextRoom==MAX_int32) return false;
    const int32 RoomId=NextRoom++;
    FLobby& Lobby=Rooms.Add(RoomId);
    Lobby.View.Id=RoomId;
    Lobby.View.Map=Map;
    Lobby.View.Host=Id;
    Lobby.View.bPrivate=!Pin.IsEmpty();
    Lobby.Pin=Pin;
    Admit(Lobby,Id,Role);
    return true;
}

bool FFrontierSquad::Join(int32 Id,int32 RoomId,int32 Role,const FString& Pin)
{
    FLobby* Lobby=Rooms.Find(RoomId);
    if (!Lobby || !Available(Id) || Lobby->View.bStarted || Lobby->View.Members.Num()>=Capacity ||
        Lobby->Kicked.Contains(Id) || !FrontierSquadRules::ValidRole(Role)) return false;
    if (Lobby->View.bPrivate && !Lobby->Invitations.Contains(Id) &&
        (!FrontierSquadRules::ValidPin(Pin) || !Lobby->Pin.Equals(Pin,ESearchCase::CaseSensitive))) return false;
    Admit(*Lobby,Id,Role);
    return true;
}

bool FFrontierSquad::Offer(int32 Host,int32 Id)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Host));
    if (!Lobby || Lobby->View.Host!=Host || Lobby->View.bStarted ||
        Lobby->View.Members.Num()>=Capacity || !Available(Id)) return false;
    Lobby->Kicked.Remove(Id);
    Lobby->Invitations.Add(Id);
    return true;
}

bool FFrontierSquad::Invite(int32 Host,const FString& Name)
{
    const int32* Id=Names.Find(FrontierSquadRules::LookupName(Name));
    return Id && Offer(Host,*Id);
}

bool FFrontierSquad::InviteFriend(int32 Host,int32 Id)
{
    const FAccount* Sender=Accounts.Find(Host);
    return Sender && Sender->Friends.Contains(Id) && Offer(Host,Id);
}

bool FFrontierSquad::InviteGuild(int32 Host,int32 Id)
{
    const FAccount* Sender=Accounts.Find(Host);
    const FAccount* Target=Accounts.Find(Id);
    return Sender && Target && Sender->Guild && Sender->Guild==Target->Guild && Offer(Host,Id);
}

bool FFrontierSquad::Kick(int32 Host,int32 Id)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Host));
    if (!Lobby || Host==Id || Lobby->View.Host!=Host || Lobby->View.bStarted ||
        RoomOf(Id)!=Lobby->View.Id) return false;
    Lobby->Kicked.Add(Id);
    return Depart(Id,false,Clock);
}

bool FFrontierSquad::Choose(int32 Id,int32 Role)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (!Lobby || Lobby->View.bStarted || !FrontierSquadRules::ValidRole(Role)) return false;
    Lobby->Find(Id)->Role=Role;
    return true;
}

bool FFrontierSquad::SetMap(int32 Host,int32 Map)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Host));
    if(!Lobby || Lobby->View.Host!=Host || Lobby->View.bStarted || !FrontierMissions::Playable(Map)) return false;
    Lobby->View.Map=Map;
    return true;
}

bool FFrontierSquad::Regroup(int32 Host)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Host));
    if(!Lobby || Lobby->View.Host!=Host || !Lobby->View.bStarted || !Lobby->View.bFinished) return false;
    auto& View=Lobby->View;
    // Never pull an eliminated spectator back from another mission or
    // silently clear an outstanding reconnect deadline.
    for(const auto& M:View.Members)
        if(RoomOf(M.Id)==View.Id && (M.bLeft || M.bIdle || Ban(M.Id))) return false;
    const int32 RoomId=View.Id;
    View.Members.RemoveAll([this,RoomId](const FFrontierMember& M){return RoomOf(M.Id)!=RoomId;});
    for(auto& M:View.Members) M.Lives=LivesPerPlayer;
    View.Stage=0;
    View.Run.Invalidate();
    View.bStarted=View.bFinished=View.bWon=false;
    // Keep the host who successfully authorized this action at centre.
    SelectLeader(*Lobby);
    return true;
}

bool FFrontierSquad::Relaunch(int32 Host,int32 Map,const FGuid& Previous)
{
    const FLobby* Lobby=Rooms.Find(RoomOf(Host));
    // A delayed press from an earlier result must never retire a newer result.
    if(!Previous.IsValid() || !Lobby || Lobby->View.Run!=Previous ||
        !FrontierMissions::Playable(Map) || !Regroup(Host)) return false;
    return SetMap(Host,Map) && Start(Host);
}

bool FFrontierSquad::Start(int32 Host)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Host));
    if (!Lobby || Lobby->View.Host!=Host || Lobby->View.bStarted) return false;
    Lobby->View.bStarted=true;
    Lobby->View.Run=FGuid::NewGuid();
    // The same private lobby reopens between instances. Keep its PIN and
    // kick list inside the authority, never in the public room snapshot.
    Lobby->Invitations.Reset();
    return true;
}

bool FFrontierSquad::Checkpoint(int32 RoomId,int32 Stage)
{
    FLobby* Lobby=Rooms.Find(RoomId);
    if (!Lobby || !Lobby->View.bStarted || Lobby->View.bFinished ||
        Stage!=Lobby->View.Stage+1 || Stage>3) return false;
    Lobby->View.Stage=Stage;
    return true;
}

bool FFrontierSquad::Die(int32 Id)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (!Lobby || !Lobby->View.bStarted || Lobby->View.bFinished) return false;
    FFrontierMember& M=*Lobby->Find(Id);
    // Idle players can still take lethal damage. Reconnection cannot add lives.
    if (!M.Lives) return false;
    --M.Lives;
    Lobby->CheckDefeat();
    return true;
}

bool FFrontierSquad::Finish(int32 RoomId,bool Won)
{
    FLobby* Lobby=Rooms.Find(RoomId);
    if (!Lobby || !Lobby->View.bStarted || Lobby->View.bFinished ||
        (Won && Lobby->View.Stage!=3)) return false;
    Lobby->View.bFinished=true;
    Lobby->View.bWon=Won;
    return true;
}

bool FFrontierSquad::Depart(int32 Id,bool Forfeit,double When)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (!Lobby) return false;
    FAccount& User=Accounts.FindChecked(Id);
    FFrontierRoom& View=Lobby->View;
    // Exhausted seats retain their personal result in this room. Clearing
    // Current below lets them queue elsewhere without carrying a penalty.
    if (Forfeit && View.bStarted && Lobby->Find(Id)->Lives==0) Forfeit=false;
    User.Current=0;
    User.ReconnectBy=0;
    if (Forfeit) User.BannedUntil=When+PenaltySeconds;
    if (View.bStarted)
    {
        FFrontierMember& M=*Lobby->Find(Id);
        M.bIdle=false;
        M.bLeft=Forfeit;
        Lobby->CheckDefeat();
    }
    else
    {
        View.Members.RemoveAll([Id](const FFrontierMember& M){return M.Id==Id;});
    }
    // A spectator can still manage their own party. A different pilot
    // leaving must not hand the lobby to a bot or change the seat order.
    if(View.Host==Id)
    {
        Lobby->Invitations.Reset();
        SelectLeader(*Lobby);
    }
    if(!View.Host) { const int32 Empty=View.Id; Rooms.Remove(Empty); }
    return true;
}

void FFrontierSquad::SelectLeader(FLobby& Lobby)
{
    auto& View=Lobby.View;
    int32 Successor=INDEX_NONE, Highest=INDEX_NONE;
    for(int32 I=0;I<View.Members.Num();++I)
    {
        const auto& Candidate=View.Members[I];
        if(RoomOf(Candidate.Id)!=View.Id || Candidate.bLeft) continue;
        const int32 Priority=(Candidate.bIdle ? 0 : 2)+(Candidate.Lives>0 ? 1 : 0);
        if(Priority>Highest || (Priority==Highest && Candidate.Id==View.Host))
        {
            Highest=Priority;
            Successor=I;
        }
    }
    // Runtime slots stay tied to their owner. Only the lobby presentation
    // changes order, and only after the previous run has been retired.
    if(Successor==INDEX_NONE) { View.Host=0; return; }
    View.Host=View.Members[Successor].Id;
    if(!View.bStarted && Successor) View.Members.Swap(0,Successor);
}

bool FFrontierSquad::DetachBots(int32 RoomId,int32 EliminatedOwner)
{
    FLobby* Lobby=Rooms.Find(RoomId);
    if (!Lobby || !Lobby->View.bStarted || Lobby->View.bFinished || Lobby->View.Members.Num()<2 ||
        (RoomOf(EliminatedOwner) && RoomOf(EliminatedOwner)!=RoomId) || Grace(EliminatedOwner)) return false;
    const auto* Original=Lobby->Find(EliminatedOwner);
    if(!Original || Original->Lives || Original->bLeft || Original->bIdle) return false;
    // The local session has already been transferred to the game instance.
    // Release only seats of this offline room, including its reusable bots.
    for (const FFrontierMember& M:Lobby->View.Members)
        if (RoomOf(M.Id)==RoomId)
        {
            auto& User=Accounts.FindChecked(M.Id);
            User.Current=0;
            User.ReconnectBy=0;
        }
    Rooms.Remove(RoomId);
    return true;
}

bool FFrontierSquad::Leave(int32 Id)
{
    const FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (!Lobby) return false;
    return Depart(Id,Lobby->View.bStarted && (!Lobby->View.bFinished || Grace(Id)>0),Clock);
}

bool FFrontierSquad::Disconnect(int32 Id)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (!Lobby) return false;
    FFrontierMember& M=*Lobby->Find(Id);
    if (M.bIdle) return false;
    if (!Lobby->View.bStarted || Lobby->View.bFinished) return Leave(Id);
    M.bIdle=true;
    Accounts.FindChecked(Id).ReconnectBy=Clock+GraceSeconds;
    return true;
}

bool FFrontierSquad::Reconnect(int32 Id)
{
    FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (!Lobby) return false;
    FAccount& User=Accounts.FindChecked(Id);
    if (Clock>=User.ReconnectBy) return false;
    User.ReconnectBy=0;
    Lobby->Find(Id)->bIdle=false;
    return true;
}

void FFrontierSquad::Tick(double DeltaSeconds)
{
    if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds<=0 || !FMath::IsFinite(Clock+DeltaSeconds)) return;
    Clock+=DeltaSeconds;
    // Depart never mutates the set of accounts. Count the penalty from the
    // original deadline even after a hitch or a long suspension.
    for (const auto& Pair : Accounts)
    {
        const double Due=Pair.Value.ReconnectBy;
        if (Due>0 && Due<=Clock) Depart(Pair.Key,true,Due);
    }
}

int32 FFrontierSquad::RoomOf(int32 Id) const
{
    const FAccount* User=Accounts.Find(Id);
    return User ? User->Current : 0;
}

int32 FFrontierSquad::Ban(int32 Id) const
{
    const FAccount* User=Accounts.Find(Id);
    return User && User->BannedUntil>Clock ? int32(FMath::CeilToInt(User->BannedUntil-Clock)) : 0;
}

int32 FFrontierSquad::Grace(int32 Id) const
{
    const FAccount* User=Accounts.Find(Id);
    return User && User->ReconnectBy>Clock ? int32(FMath::CeilToInt(User->ReconnectBy-Clock)) : 0;
}

FFrontierRoom FFrontierSquad::Room(int32 RoomId) const
{
    const FLobby* Lobby=Rooms.Find(RoomId);
    return Lobby ? Lobby->View : FFrontierRoom{};
}

FFrontierMember FFrontierSquad::Member(int32 Id) const
{
    if (const FLobby* Lobby=Rooms.Find(RoomOf(Id)))
        for (const auto& M : Lobby->View.Members) if (M.Id==Id) return M;
    if (const FAccount* User=Accounts.Find(Id)) return FFrontierMember{Id,User->Name};
    return FFrontierMember{};
}

TArray<FFrontierRoom> FFrontierSquad::List() const
{
    TArray<FFrontierRoom> Result;
    for (const auto& Pair : Rooms)
        if (!Pair.Value.View.bStarted) Result.Add(Pair.Value.View);
    Result.Sort([](const FFrontierRoom& A,const FFrontierRoom& B){return A.Id<B.Id;});
    return Result;
}

bool FFrontierSquad::Invited(int32 RoomId,int32 Id) const
{
    const FLobby* Lobby=Rooms.Find(RoomId);
    return Lobby && Lobby->Invitations.Contains(Id);
}

bool FFrontierSquad::Eligible(int32 RoomId,int32 Id) const
{
    const FLobby* Lobby=Rooms.Find(RoomId);
    if (Lobby && Lobby->View.bWon)
        for (const auto& M : Lobby->View.Members)
            if (M.Id==Id) return !M.bLeft && !M.bIdle;
    return false;
}

bool FFrontierSquad::CanAct(int32 Id) const
{
    const FLobby* Lobby=Rooms.Find(RoomOf(Id));
    if (Lobby && Lobby->View.bStarted && !Lobby->View.bFinished)
        for (const auto& M : Lobby->View.Members)
            if (M.Id==Id) return !M.bIdle && !M.bLeft && M.Lives>0;
    return false;
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FrontierRewards.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierContinuationTest,"Frontier.Data.Continuation",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierContinuationTest::RunTest(const FString&)
{
    using namespace FrontierRewards;
    TestTrue(TEXT("Campaign skips retired slot and replays the finale"),
        CampaignAfter(1)==2 && CampaignAfter(15)==17 && CampaignAfter(16)==0 &&
        CampaignAfter(FrontierMissions::Last)==FrontierMissions::Last);
    for(int32 I=1;I<FrontierMissions::Count;++I)
        TestEqual(TEXT("Campaign follows playable order"),CampaignAfter(FrontierMissions::Id(I)),FrontierMissions::Id(I+1));
    for(const bool Team:{false,true})
        for(const bool Lost:{false,true})
            for(const bool Ready:{false,true})
                for(const bool Picker:{false,true})
                {
                    if((Lost && !Team) || (Picker && (!Team || !Ready))) continue;
                    TSet<int32> Actions;
                    Buttons(Team,Lost,Ready,Picker,[&](FButton B)
                    {
                        TestFalse(TEXT("Distinct buttons"),Actions.Contains(B.Action));
                        Actions.Add(B.Action);
                        TestTrue(TEXT("Fits 1280 by 720 safe canvas"),FMath::Abs(B.X)+B.W*.5f<=640 &&
                            FMath::Abs(B.Y)+B.H*.5f<=360 && B.H>=54);
                        for(float SX:{-.5f,0.f,.5f})
                            for(float SY:{-.5f,0.f,.5f})
                                TestEqual(TEXT("Full button including edges"),Choice(Team,Lost,Ready,Picker,
                                    B.X+SX*B.W,B.Y+SY*B.H),B.Action);
                        for(float Side:{-1.f,1.f})
                        {
                            TestEqual(TEXT("No horizontal spill"),Choice(Team,Lost,Ready,Picker,
                                B.X+Side*(B.W*.5f+1),B.Y),0);
                            TestEqual(TEXT("No vertical spill"),Choice(Team,Lost,Ready,Picker,
                                B.X,B.Y+Side*(B.H*.5f+1)),0);
                        }
                    });
                    if(Picker)
                    {
                        TestTrue(TEXT("Picker blocks underlying controls"),Actions.Contains(FrontierRewards::Close) &&
                            !Actions.Contains(FrontierRewards::Menu) && !Actions.Contains(FrontierRewards::Proceed));
                        for(int32 I=1;I<=FrontierMissions::Last;++I)
                            TestEqual(TEXT("Exactly playable map IDs"),Actions.Contains(I),FrontierMissions::Playable(I));
                    }
                    else
                    {
                        TestTrue(TEXT("Menu is always available"),Actions.Contains(FrontierRewards::Menu));
                        TestEqual(TEXT("Incomplete claim cannot travel"),Actions.Contains(FrontierRewards::Proceed),Ready && !Lost);
                        TestEqual(TEXT("Only team can switch maps"),Actions.Contains(FrontierRewards::Change),Ready && Team);
                        TestEqual(TEXT("Team replay on victory and loss"),Actions.Contains(FrontierRewards::Again),Ready && Team);
                    }
                }
    FFrontierSquad S;
    if(!TestTrue(TEXT("Private team"),S.Register(1,TEXT("Kora")) && S.Register(2,TEXT("Nova")) &&
        S.Register(3,TEXT("Atlas")) && S.Register(4,TEXT("Echo")) && S.Create(1,4,5,TEXT("007")))) return false;
    const int32 Room=S.RoomOf(1);
    TestTrue(TEXT("Host keeps control"),S.Join(2,Room,2,TEXT("007")) && S.Join(3,Room,3,TEXT("007")) &&
        !S.SetMap(2,5) && !S.SetMap(1,16) && !S.Regroup(1) && S.Start(1));
    TestTrue(TEXT("No travel while active"),!S.SetMap(1,1) && !S.Regroup(1) && S.Room(Room).Map==4);
    for(int32 I=1;I<=3;++I)
        TestTrue(TEXT("Cleared stage despite casualty"),S.Die(2) && S.Checkpoint(Room,I));
    TestTrue(TEXT("Original result locked until host resumes"),S.Finish(Room,true) && S.Eligible(Room,2) &&
        !S.Regroup(2) && !S.SetMap(1,5) && S.Regroup(1) && !S.Regroup(1));
    const auto ReadyRoom=S.Room(Room);
    TestTrue(TEXT("Menu retains roster and resets instance"),ReadyRoom.bPrivate && !ReadyRoom.bStarted &&
        !ReadyRoom.bWon && !ReadyRoom.bFinished && !ReadyRoom.Stage && ReadyRoom.Members.Num()==3 &&
        ReadyRoom.Map==4 && S.Member(1).Role==5 && S.Member(2).Role==2 && S.Member(3).Role==3 &&
        S.Member(2).Lives==3 && !S.Eligible(Room,2) && !S.CanAct(1));
    TestTrue(TEXT("Replay same map without restoring a leaver"),S.Start(1) && S.Leave(3) && S.Ban(3)==180 &&
        S.Finish(Room,false) && S.Regroup(1) && S.Room(Room).Members.Num()==2 && !S.RoomOf(3) && S.Ban(3)==180);
    TestTrue(TEXT("PIN survives reopening"),!S.Join(4,Room,4,TEXT("008")) && S.Join(4,Room,4,TEXT("007")));
    TestTrue(TEXT("Swap map and preserve host and remaining classes"),S.SetMap(1,17) && S.Start(1) &&
        S.Room(Room).Map==17 && S.Member(2).Role==2 && S.Member(4).Role==4 && S.Room(Room).Host==1);
    for(int32 I=0;I<3;++I)
        TestTrue(TEXT("Use all three lives"),S.Die(1) && S.Die(2) && S.Die(4));
    TestTrue(TEXT("Wipe restarts with three lives per player"),S.Room(Room).bFinished && !S.Room(Room).bWon &&
        S.Regroup(1) && S.Start(1) && S.Member(1).Lives==3 && S.Member(2).Lives==3 && S.Member(4).Lives==3);
    TestTrue(TEXT("Outstanding reconnection cannot be bypassed"),S.Disconnect(2) && S.Finish(Room,false) &&
        !S.Regroup(1) && S.Grace(2)==30);
    S.Tick(31);
    TestTrue(TEXT("Timed out member is not pulled back"),S.Regroup(1) && S.Room(Room).Members.Num()==2 &&
        !S.RoomOf(2) && S.Ban(2)>0 && !S.Start(2));
    S.Tick(181.);
    TestTrue(TEXT("Watching host retains their lobby when another guest leaves"),
        S.Join(3,Room,3,TEXT("007")) && S.Start(1) &&
        S.Die(1) && S.Die(1) && S.Die(1) && S.Leave(3) && S.Room(Room).Host==1 &&
        !S.CanAct(1) && S.CanAct(4) && S.Finish(Room,false) &&
        S.Regroup(1) && S.Room(Room).Members.Num()==2 && S.Start(1) && S.Member(1).Lives==3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierCoopPolicyTest,"Frontier.Data.CoopPolicy",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierCoopPolicyTest::RunTest(const FString&)
{
    FFrontierSquad S;
    TestFalse(TEXT("Reject spaces and punctuation"),S.Register(1,TEXT(" Pilot01")) || S.Register(1,TEXT("Łódź_Żuraw")));
    TestTrue(TEXT("Registered a directory"),S.Register(1,TEXT("Aurora")) && S.Register(2,TEXT("7Łódź9Żuraw")) &&
        S.Register(3,TEXT("Rush")) && S.Register(4,TEXT("Mira")) && S.Register(5,TEXT("Astra")));
    TestFalse(TEXT("Case cannot duplicate nick"),S.Register(9,TEXT("7łÓDŹ9żURAW")));
    TestFalse(TEXT("Account cannot swap identity"),S.Register(2,TEXT("Raptor")));
    TestFalse(TEXT("Unknown principal"),S.Create(9,1,1) || S.Invite(9,TEXT("Aurora")) || S.CanAct(9));
    TestFalse(TEXT("Unknown room"),S.Join(1,7,1) || S.Eligible(7,1) || S.Finish(7,true));
    TestFalse(TEXT("Retired map"),S.Create(1,16,2));
    TestFalse(TEXT("Bad role"),S.Create(1,4,6));
    TestFalse(TEXT("Three decimal digits only"),S.Create(1,4,1,TEXT(" 11")) || S.Create(1,4,1,TEXT("00")) ||
        S.Create(1,4,1,TEXT("0000")) || S.Create(1,4,1,TEXT("-00")));
    TestTrue(TEXT("Private and public rooms"),S.Create(1,4,2,TEXT("007")) && S.Create(4,1,1));
    const int32 Match=S.RoomOf(1),Other=S.RoomOf(4);
    auto Public=S.List();
    TestTrue(TEXT("Visible private lobby"),Public.Num()==2 && Public[0].bPrivate && !Public[1].bPrivate);
    if (Public.Num()!=2) return false;
    Public[0].bPrivate=false;
    TestFalse(TEXT("Snapshot cannot open a lock"),S.Join(2,Match,2) || S.Join(2,Match,2,TEXT("700")));
    TestFalse(TEXT("No shared unassigned guild"),S.InviteGuild(1,3));
    TestFalse(TEXT("Friendship is required"),S.InviteFriend(1,3));
    TestFalse(TEXT("Cannot occupy two rooms"),S.Join(1,Other,1));
    TestTrue(TEXT("Direct Polish nick skips PIN once"),S.Invite(1,TEXT("7łÓDŹ9żURAW")) &&
        S.Invited(Match,2) && S.Join(2,Match,2) && !S.Invited(Match,2));
    TestFalse(TEXT("Only host can invite, kick or launch"),S.Invite(2,TEXT("Rush")) || S.Kick(2,1) || S.Start(2));
    TestTrue(TEXT("Join with correct PIN"),S.Join(3,Match,4,TEXT("007")));
    TestFalse(TEXT("Capacity includes host"),S.Join(5,Match,1,TEXT("007")));
    TestTrue(TEXT("Kick has no penalty and blocks immediate rejoin"),S.Kick(1,2) && !S.Ban(2) &&
        !S.Join(2,Match,2,TEXT("007")));
    TestTrue(TEXT("Friend can be invited back"),S.Friend(2,1) && S.InviteFriend(1,2) && S.Join(2,Match,2));
    TestTrue(TEXT("Guild invitation"),S.Leave(3) && S.SetGuild(1,21) && S.SetGuild(3,21) &&
        S.InviteGuild(1,3) && S.Join(3,Match,4) && S.Choose(3,2));
    const FFrontierRoom Seats=S.Room(Match);
    TestTrue(TEXT("Host on centre podium, all same class"),Seats.Members.Num()==3 &&
        Seats.Members[0].Id==1 && Seats.Members[0].Role==2 && Seats.Members[1].Role==2 && Seats.Members[2].Role==2);
    TestTrue(TEXT("Launch seals roster"),S.Start(1) && !S.Start(1) && S.List().Num()==1 &&
        !S.Choose(2,3) && !S.Kick(1,2) && !S.Join(5,Match,4,TEXT("007")));
    TestFalse(TEXT("No early extraction"),S.Finish(Match,true));
    TestTrue(TEXT("Shared ordered checkpoints"),!S.Checkpoint(Match,2) && S.Checkpoint(Match,1) &&
        !S.Checkpoint(Match,1) && S.Checkpoint(Match,2) && S.Room(Match).Stage==2);
    TestTrue(TEXT("Disconnect freezes commands, not damage"),S.CanAct(2) && S.Disconnect(2) &&
        S.Grace(2)==30 && S.Member(2).bIdle && !S.CanAct(2) && S.Die(2));
    S.Tick(29.75);
    TestTrue(TEXT("Reconnect preserves remaining lives"),!S.Disconnect(2) && S.Grace(2)==1 &&
        S.Reconnect(2) && S.CanAct(2) && S.Member(2).Lives==2 && !S.Grace(2));
    TestTrue(TEXT("Three lives with no reset or fourth death"),S.Die(2) && S.Die(2) &&
        !S.Die(2) && !S.CanAct(2) && S.Member(2).Lives==0 && !S.Room(Match).bFinished);
    TestTrue(TEXT("Host departure transfers host"),S.Leave(1) && S.Ban(1)==180 &&
        S.Room(Match).Host==3 && S.Room(Match).Members.Num()==3 && S.CanAct(3));
    TestTrue(TEXT("Penalty applies to another room, invitations and creation"),
        !S.Join(1,Other,0) && !S.Invite(4,TEXT("Aurora")) && !S.Create(1,4,2));
    TestTrue(TEXT("Successful extraction waits for final stage"),S.Checkpoint(Match,3) &&
        !S.Checkpoint(Match,4) && S.Finish(Match,true) && !S.Finish(Match,true));
    TestTrue(TEXT("Only remaining participants eligible"),!S.Eligible(Match,1) &&
        S.Eligible(Match,2) && S.Eligible(Match,3) && !S.Eligible(Match,4));
    TestTrue(TEXT("Results leave without penalty"),S.Leave(2) && S.Leave(3) && !S.Ban(2) &&
        !S.Ban(3) && !S.Room(Match).Id);
    S.Tick(179.75);
    TestTrue(TEXT("Penalty still active"),S.Ban(1)==1 && !S.Join(1,Other,2));
    S.Tick(.25);
    TestTrue(TEXT("Boundary allows rejoining"),S.Join(1,Other,2) && S.Join(3,Other,4) && S.Start(4));
    TestTrue(TEXT("Two disconnected accounts"),S.Disconnect(4) && S.Disconnect(3));
    S.Tick(30);
    TestTrue(TEXT("Timeout at exactly 30 seconds"),!S.Reconnect(4) && !S.RoomOf(4) &&
        S.Ban(4)==180 && S.Ban(3)==180 && S.Room(Other).Host==1 && S.CanAct(1));
    TestTrue(TEXT("Last player exhausts lives"),S.Die(1) && S.Die(1) && S.Die(1) &&
        S.Room(Other).bFinished && !S.Room(Other).bWon && !S.Eligible(Other,1) && S.Leave(1));
    S.RestorePenalty(3,5);
    S.RestorePenalty(2,500);
    TestTrue(TEXT("Restored penalty capped and cannot shorten existing penalty"),S.Ban(3)==180 && S.Ban(2)==180);
    S.Tick(180);
    TestTrue(TEXT("Pending invitations expire with a host change"),
        S.Create(1,3,5,TEXT("052")) && S.Join(2,S.RoomOf(1),5,TEXT("052")) && !S.InviteFriend(2,1) &&
        S.Invite(1,TEXT("Astra")) && S.Leave(1) && !S.Ban(1) &&
        S.Room(S.RoomOf(2)).Host==2 && !S.Join(5,S.RoomOf(2),2) && S.Leave(2));
    TestTrue(TEXT("Empty room expires after last disconnect"),
        S.Create(3,3,0) && S.Start(3) && S.Disconnect(3));
    const int32 Orphan=S.RoomOf(3);
    S.Tick(210);
    TestTrue(TEXT("Large time jump preserves both deadlines"),
        !S.Room(Orphan).Id && !S.Ban(3) && !S.Grace(3) && !S.RoomOf(3));
    for (int32 Position=1;Position<=FrontierMissions::Count;++Position)
    {
        const int32 Map=FrontierMissions::Id(Position);
        TestTrue(TEXT("Campaign room"),S.Create(1,Map,5,TEXT("000")));
        const int32 Id=S.RoomOf(1);
        TestTrue(TEXT("Gate order and idle extraction"),S.Join(2,Id,5,TEXT("000")) && S.Start(1) &&
            S.Checkpoint(Id,1) && S.Checkpoint(Id,2) && S.Checkpoint(Id,3) &&
            S.Disconnect(2) && S.Finish(Id,true) && !S.Eligible(Id,2));
        if (Map%2)
        {
            S.Tick(29.5);
            TestTrue(TEXT("Rejoin in grace can claim"),S.Reconnect(2) && S.Eligible(Id,2) && S.Leave(2));
        }
        else
        {
            S.Tick(35);
            TestTrue(TEXT("Missed grace forfeits despite team victory"),!S.Eligible(Id,2) && S.Ban(2)==175);
            S.Tick(175);
        }
        TestTrue(TEXT("Last exit frees room"),S.Leave(1) && !S.Room(Id).Id);
        TestTrue(TEXT("New mission"),S.Create(1,Map,0));
        const int32 Later=S.RoomOf(1);
        TestTrue(TEXT("Two deaths cannot release players without a forfeit"),
            S.Join(2,Later,3) && S.Start(1) && S.Die(1) && S.Die(1) && !S.DetachBots(Later,1));
        TestTrue(TEXT("Third death releases seat immediately and preserves eligibility"),
            S.Die(1) && S.Leave(1) && !S.Ban(1) && !S.Eligible(Later,1) && !S.CanAct(1) &&
            S.Create(1,Map,2) && S.RoomOf(1)!=Later &&
            S.Checkpoint(Later,1) && S.Checkpoint(Later,2) && S.Checkpoint(Later,3) &&
            S.Finish(Later,true) && S.Eligible(Later,1) && S.Member(1).Lives==3 &&
            S.Leave(2) && S.Leave(1));
        TestTrue(TEXT("Offline observer loses the link after death"),S.Create(1,Map,0));
        const int32 Unattended=S.RoomOf(1);
        TestTrue(TEXT("Only the eliminated observer can hand off"),
            S.Join(2,Unattended,2) && S.Start(1) && S.Die(1) && S.Die(1) && S.Die(1) &&
            S.Disconnect(1) && !S.DetachBots(Unattended,1));
        S.Tick(FFrontierSquad::GraceSeconds);
        TestTrue(TEXT("Observer timeout retains result and allows offline hand-off"),
            !S.Ban(1) && !S.RoomOf(1) && !S.DetachBots(Unattended,2) &&
            S.DetachBots(Unattended,1) && !S.RoomOf(2) && !S.Room(Unattended).Id);
    }
    return true;
}
#endif
