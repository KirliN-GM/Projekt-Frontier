#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierCareer.h"
#include "FrontierMenuSave.h"
#include "FrontierColony.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"

// Opt-in Development package checks. The runner supplies a private save root
// and 30 fixed frames/s. The lobby exercise uses the real HUD input targets.
void AFrontierPilot::VerifyCrew()
{
    using A=FrontierDeck::EAction;
    using P=FrontierDeck::EPage;
    using V=ECrewUI;
    if (CrewFrame<0 || Deck.bTravel) return;
    const TCHAR* Args=FCommandLine::Get();
    const bool TestUI=FParse::Param(Args,TEXT("FrontierLobbyTest"));
    const bool TestLife=bCheckRun && FParse::Param(Args,TEXT("FrontierCrewLife"));
    if (!TestUI && !TestLife) { CrewFrame=-1; return; }
    auto Check=[&](bool OK,const TCHAR* Reason)
    {
        if (!OK && CrewFrame>=0)
        {
            UE_LOG(LogTemp,Error,TEXT("%s FAIL frame=%d reason=%s mode=%d"),
                TestUI?TEXT("FRONTIER_LOBBY"):TEXT("FRONTIER_CREW_LIFE"),CrewFrame,Reason,int32(Lobby.Mode));
            CrewFrame=-1;
        }
        return OK;
    };
    if (CrewFrame==0)
    {
        FString SaveRoot;
        if (!Check(TestUI!=TestLife && FParse::Value(Args,TEXT("UserDir="),SaveRoot)
            && !SaveRoot.IsEmpty() && !GIsEditor,TEXT("use CheckCoop.ps1 with a dedicated UserDir"))) return;
    }
    if (!Check(NetworkDesk && !bCareerWriteError && !Deck.bSaveError,TEXT("session or save failure")) || Shuttle) return;
    auto& Service=*NetworkDesk;
    auto& Rules=Service.Directory;
    ++CrewFrame;
    auto Shot=[&](const TCHAR* Label)
    {
        if (CrewFrame<0) return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREW_SHOT frame=%d %s"),CrewFrame,Label);
        FScreenshotRequest::RequestScreenshot(false);
    };

    if (TestLife)
    {
        if (!Check(!Deck.bOpen && !Deck.bPaused && !CanRecordCareer() && !Crew.Lost && !bCleared &&
            Crew.Count==3 && MapId==4 && Crew.Room==Rules.RoomOf(1) && Crew.Room>0 &&
            !Rules.Room(Crew.Room).bFinished,TEXT("unexpected instance state"))) return;
        switch (CrewFrame)
        {
        case 5:
            if (!Check(Crew.Seat[0].Id==1 && RoleIndex==1 && Life>0 && Rules.Member(1).Lives==3 &&
                Rules.CanAct(1),TEXT("initial owner"))) return;
            OpenPause();
            CrewVerifyAge=Crew.Age;
            break;
        case 14:
            if (!Check(Crew.Status && Crew.Age>CrewVerifyAge && Rules.Disconnect(1),TEXT("status froze mission"))) return;
            CrewVerifyAge=Crew.Age;
            break;
        case 22:
            if (!Check(Crew.Status && Crew.Age>CrewVerifyAge && Debrief.ActiveSeconds>.35 &&
                Rules.Member(1).bIdle && Rules.Grace(1)>0 && !Rules.CanAct(1) &&
                Crew.Seat[1].Id==2 && Crew.Seat[1].Age>0 && Rules.Disconnect(2),
                TEXT("disconnect idle state"))) return;
            CrewVerifyAge=Crew.Seat[1].Age;
            Shot(TEXT("status-idle"));
            break;
        case 28:
            if (!Check(Crew.Seat[1].Age==CrewVerifyAge && !Rules.CanAct(2) && CoopAllyAlive(1),
                TEXT("idle guest moved or became untargetable"))) return;
            CoopAllyDamage(1,100000.f);
            if (!Check(Crew.Seat[1].HP<=0 && Rules.Member(2).Lives==2 && Rules.Reconnect(2) &&
                !CoopAllyAlive(1),TEXT("idle damage or premature guest revival"))) return;
            if (!Check(Rules.Reconnect(1) && Rules.CanAct(1) && !Rules.Grace(1) && Rules.Member(1).Lives==3,
                TEXT("reconnect changed lives or permissions"))) return;
            OpenPause();
            break;
        case 36: case 121: case 206:
        {
            const int32 Remaining=3-(CrewFrame-36)/85;
            if (!Check(!Crew.Status && Life>0 && Crew.Down<=0 && Rules.Member(1).Lives==Remaining &&
                Crew.Seat[0].Id==1,TEXT("unexpected life before hit"))) return;
            // Supply a lethal hit. The ordinary crew step must handle the
            // entire down timer, checkpoint retry and final controller change.
            Life=0.f;
            break;
        }
        case 47: case 132:
            if (!Check(Life<=0.f && Crew.Down>0.f && Rules.Member(1).Lives==(CrewFrame==47?2:1),
                TEXT("down timer or duplicate life charge"))) return;
            if (CrewFrame==47) Shot(TEXT("down"));
            break;
        case 111: case 196:
        {
            const FVector Delta=Feet()-(Crew.Stage>0?Crew.Checkpoint:Campaign.Spawn);
            if (!Check(!Delta.ContainsNaN() && Delta.Size2D()<100. && FMath::Abs(Delta.Z)<130. &&
                Life>0 && Crew.Down<=0 && Rules.Member(1).Lives==(CrewFrame==111?2:1) && Rules.CanAct(1),
                TEXT("invalid checkpoint respawn"))) return;
            if (CrewFrame==111)
            {
                if (!Check(CoopAllyAlive(1) && Rules.Member(2).Lives==2 && Crew.Seat[1].Age>CrewVerifyAge,
                    TEXT("guest failed to respawn or lost extra life"))) return;
                Shot(TEXT("respawn"));
            }
            else Shot(TEXT("checkpoint"));
            break;
        }
        case 115:
            // Inject a checkpoint event 2 m ahead of spawn to make the two
            // retry paths distinguishable. -Route exercises the actual guards.
            OnCoopCheckpoint(1,FFrontierColony::Route(MapId,8.));
            Check(Crew.Stage==1 && Rules.Room(Crew.Room).Stage==1 &&
                (Crew.Checkpoint-Campaign.Spawn).Size2D()>=200.,TEXT("checkpoint event"));
            break;
        case 294:
        {
            const int32 Survivor=Crew.Seat[0].Id;
            if (!Check((Survivor==2 || Survivor==3) && Rules.CanAct(Survivor) && RoleIndex==Rules.Member(Survivor).Role &&
                Life>0 && Crew.OwnerRole==1 && Rules.Member(1).Lives==0 && !Rules.CanAct(1) && !Rules.Ban(1),
                TEXT("eliminated owner or handover"))) return;
            Shot(TEXT("survivor"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREW_LIFE PASS lives=0 retries=2 guest_idle_hit=1 checkpoint=1 survivor=%d"),Survivor);
            CrewFrame=-1;
            break;
        }
        default: break;
        }
        return;
    }

    const bool Travel=FParse::Param(Args,TEXT("FrontierCrewTravel"));
    const bool Leave=FParse::Param(Args,TEXT("FrontierCrewForfeit"));
    const bool Timeout=FParse::Param(Args,TEXT("FrontierCrewTimeout"));
    if(Travel && (Leave || Timeout) && !Crew.Count && Rules.Ban(1))
    {
        const auto SavedUntil=UFrontierMenuSave::Read()->CoopBlockedUntil-FDateTime::UtcNow().ToUnixTimestamp();
        if(!Check(!Service.LaunchRoom && Rules.RoomOf(1)==0 && !Rules.Create(1,4,0) &&
            SavedUntil>160 && SavedUntil<=180 && Rules.Ban(1)>160 &&
            !bChest && Career->ForRole(5).Chests==0,TEXT("penalty or premature chest"))) return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_FORFEIT PASS timeout=%d remaining=%d"),int32(Timeout),Rules.Ban(1));
        CrewFrame=-1;
        return;
    }
    if (Crew.Count>0)
    {
        // OpenLevel creates a new pilot. The directory and identities must
        // survive travel, including classes selected by each local seat.
        if (CrewFrame==12)
        {
            if (!Check(Travel && MapId==4 && Crew.Count==3 && Crew.Room>0 && Crew.Room==Service.LaunchRoom &&
                !Service.Run.IsEmpty() && !Deck.bOpen && !Deck.bPaused && Rules.Room(Crew.Room).bStarted &&
                Crew.Seat[0].Id==1 && Crew.Seat[1].Id==2 && Crew.Seat[2].Id==4 &&
                Crew.Seat[0].Role==5 && Crew.Seat[1].Role==2 && Crew.Seat[2].Role==0 &&
                RoleIndex==5 && Rules.CanAct(1) && Rules.CanAct(2) && Rules.CanAct(4) && !Rules.RoomOf(3) &&
                Crew.Age>0 && Life>0,TEXT("OpenLevel lost crew, loadout or mission"))) return;
            Shot(TEXT("arrival"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LOBBY PASS transfer=1 map=4 size=3"));
            if(!Leave && !Timeout && !FParse::Param(Args,TEXT("FrontierCrewPay"))) CrewFrame=-1;
        }
        if(CrewFrame==18)
        {
            if(Timeout)
            {
                if(!Check(Rules.Disconnect(1) && Rules.Grace(1)==30,TEXT("grace window"))) return;
                Rules.Tick(30.);
                return; // Normal crew tick detects expiry, leaves and writes the penalty.
            }
            if(Leave) {CrewExit(true);return;}
            // Exercise the real isolated save transaction. The separate
            // traversal suite must earn all three checkpoints in combat.
            for(int32 N=1;N<=3;++N) OnCoopCheckpoint(N,Feet());
            const int32 Before=Career->ForRole(5).Chests;
            SettleMission(0,false);
            SettleMission(0,false);
            if(!Check(CanClaimCoop() && bCleared && bChest && CoopGuestRoles().Num()==2 &&
                UFrontierCareer::Read()->ForRole(5).Chests==Before+1,TEXT("settlement did not persist once"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SETTLEMENT PASS owner=1 duplicate=0"));
            CrewFrame=-1;
        }
        return;
    }
    if (!Check(Deck.bOpen && !Deck.bPaused && !Service.LaunchRoom &&
        Deck.Page==(CrewFrame<=5?P::Home:P::Coop),TEXT("unexpected page"))) return;

    auto Target=[&](A Action,int32 Choice=INDEX_NONE) -> int32
    {
        const int32 Index=Deck.Targets.IndexOfByPredicate([&](const FrontierDeck::FTarget& T)
        {
            return T.Action==Action && (Choice==INDEX_NONE || T.Index==Choice);
        });
        if (!Check(Deck.Targets.IsValidIndex(Index),TEXT("missing button"))) return INDEX_NONE;
        const FVector2D Center=Deck.Targets[Index].Rect.GetCenter();
        if (!Check(Center.X>=0 && Center.X<=1440 && Center.Y>=0 && Center.Y<=810 && Deck.Hit(Center)==Index,
            TEXT("button outside viewport or covered"))) return INDEX_NONE;
        return Index;
    };
    auto Click=[&](A Action,int32 Choice=INDEX_NONE)
    {
        const int32 Index=Target(Action,Choice);
        if (Index==INDEX_NONE) return;
        const auto Button=Deck.Targets[Index];
        DeckAction(Button.Action,Button.Index);
    };
    const int32 RoomId=Rules.RoomOf(1);
    switch (CrewFrame)
    {
    case 5: Click(A::CrewOpen); break;
    case 9:
        if (!Check(Lobby.Mode==V::Board && !RoomId && Rules.List().IsEmpty(),TEXT("board not empty"))) return;
        Shot(TEXT("board")); break;
    case 11: Click(A::CrewNew); break;
    case 12: case 13: case 14: Click(A::CrewMap,1); break;
    case 15: Click(A::CrewLock,1); break;
    case 16: case 17: case 39: case 40: Click(A::CrewDigit,0); break;
    case 18: case 41: Click(A::CrewDigit,7); break;
    case 21:
        if (!Check(Lobby.Mode==V::Create && Lobby.Map==4 && Lobby.Locked && Lobby.Pin.Len()==3,
            TEXT("private room form"))) return;
        Shot(TEXT("private-form")); break;
    case 23: Click(A::CrewCreate); break;
    case 24:
        if (!Check(RoomId && Rules.Room(RoomId).Host==1 && Rules.Room(RoomId).bPrivate &&
            Lobby.Pin.IsEmpty(),TEXT("create private"))) return;
        Click(A::CrewChoose,5); break;
    case 25: case 61: case 76: Click(A::CrewSeat,2); break;
    case 29:
        if (!Check(Lobby.Mode==V::Board && Rules.List().Num()==1 && Rules.List()[0].bPrivate,
            TEXT("private listing hidden"))) return;
        Shot(TEXT("locked-list")); break;
    case 30: case 62: case 65: case 73: Click(A::CrewJoin,RoomId); break;
    case 31: case 32: case 33: Click(A::CrewDigit,8); break;
    case 34: case 42: Click(A::CrewPin); break;
    case 37:
        if (!Check(Lobby.Mode==V::Pin && !Rules.RoomOf(2) && !Lobby.Notice.IsEmpty() &&
            Lobby.Pin.IsEmpty(),TEXT("wrong PIN not rejected"))) return;
        Shot(TEXT("pin-rejected")); break;
    case 43:
        if (!Check(Lobby.Mode==V::Lobby && Rules.RoomOf(2)==RoomId && Lobby.Pin.IsEmpty(),
            TEXT("valid PIN not accepted"))) return;
        Click(A::CrewChoose,5); break;
    case 49:
        if (!Check(Rules.Member(1).Role==5 && Rules.Member(2).Role==5,TEXT("duplicate classes refused"))) return;
        Shot(TEXT("duplicates")); break;
    case 50: case 69: case 78: Click(A::CrewSeat,1); break;
    case 51: Click(A::CrewKick,2); break;
    case 52:
        if (!Check(!Rules.RoomOf(2) && !Rules.Ban(2),TEXT("lobby kick"))) return;
        Click(A::CrewInvite); break;
    case 54: Click(A::CrewOffer,2); break;
    case 55: Click(A::CrewOffer,-3); break;
    case 58:
        if (!Check(Lobby.Mode==V::Invite && Rules.Invited(RoomId,2) && Rules.Invited(RoomId,3) &&
            Target(A::CrewNick)!=INDEX_NONE && InviteByName(TEXT("żMIJA")) && Rules.Invited(RoomId,4),
            TEXT("friend, guild or nickname invite"))) return;
        Shot(TEXT("invitations")); break;
    case 64: Click(A::CrewSeat,3); break;
    case 68:
        Check(Rules.RoomOf(2)==RoomId && Rules.RoomOf(3)==RoomId && Rules.Room(RoomId).Members.Num()==3 &&
            !Rules.Invited(RoomId,2) && !Rules.Invited(RoomId,3),TEXT("accepted invites")); break;
    case 70: Click(A::CrewKick,3); break;
    case 72: Click(A::CrewSeat,4); break;
    case 75: Click(A::CrewChoose,0); break;
    case 77: Click(A::CrewChoose,2); break;
    case 80: Click(A::CrewBoard); break;
    case 82: Click(A::CrewLoot); break;
    case 88:
        if (!Check(Lobby.Mode==V::Loot,TEXT("loot view"))) return;
        Shot(TEXT("loot")); break;
    case 91: Click(A::CrewBack); break;
    case 130:
    {
        const auto Room=Rules.Room(RoomId);
        if (!Check(Lobby.Mode==V::Lobby && Service.Acting==1 && Room.Host==1 && Room.Members.Num()==3 &&
            Room.Members[0].Id==1 && Rules.RoomOf(2)==RoomId && Rules.RoomOf(4)==RoomId &&
            !Rules.RoomOf(3) && Rules.Member(1).Role==5 && Rules.Member(2).Role==2 &&
            Rules.Member(4).Role==0 && Target(A::CrewStart)!=INDEX_NONE,TEXT("full roster"))) return;
        // A studio can be allocated even when model loading failed. Check
        // its existing capture as well as the three independent textures.
        TSet<UTexture*> Portraits;
        const float Yaw[]={13.f,53.f,0.f};
        for (int32 Slot=0;Slot<3;++Slot)
        {
            auto& Stand=Lobby.Stand[Slot];
            if (!Check(Stand.Studio.IsValid(),TEXT("missing 3D preview"))) return;
            UTexture* Portrait=Stand.Preview(*this,Room.Members[Slot].Role,Yaw[Slot]);
            if (!Check(Portrait && !Portraits.Contains(Portrait),TEXT("missing or reused portrait"))) return;
            Portraits.Add(Portrait);
        }
        Shot(TEXT("full-ready")); break;
    }
    case 136:
        if (Travel) Click(A::CrewStart);
        else
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LOBBY PASS transfer=0 map=4 size=3"));
            CrewFrame=-1;
        }
        break;
    default: break;
    }
}
#endif
