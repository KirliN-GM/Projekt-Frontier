#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierWatch.h"
#include "FrontierMissions.h"
#include "FrontierRewards.h"
#include "FrontierBotRuns.h"
#include "Engine/GameInstance.h"
#include "Misc/Paths.h"
#include "FrontierDeferred.h"
#include "FrontierCareer.h"
#include "FrontierMenuSave.h"
#include "FrontierField.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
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
    const bool TestBots=bCheckRun && FParse::Param(Args,TEXT("FrontierBotPersistence"));
    if (!TestUI && !TestLife && !TestBots) { CrewFrame=-1; return; }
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
        if (!Check(int32(TestUI)+int32(TestLife)+int32(TestBots)==1 && FParse::Value(Args,TEXT("UserDir="),SaveRoot)
            && !SaveRoot.IsEmpty() && !GIsEditor,TEXT("use CheckCoop.ps1 with a dedicated UserDir"))) return;
        if(TestBots)
        {
            FPaths::NormalizeDirectoryName(SaveRoot);
            if(!Check(!FPaths::IsRelative(SaveRoot) && FPaths::GetCleanFilename(SaveRoot).StartsWith(TEXT("C9Bots-")) &&
                FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()),SaveRoot) &&
                !CoopSize() && Career && !Career->IsTransientCareer(),TEXT("invalid bot persistence profile"))) return;
        }
    }
    if(TestBots)
    {
        // Two deterministic late-room fixtures, one survivor and one wipe.
        // The first process closes before either battle reaches its outcome.
        ++CrewFrame;
        if(CrewFrame==1)
        {
            const bool Read=FParse::Param(Args,TEXT("FrontierBotResume"));
            if(!Read)
            {
                auto* Jobs=GetGameInstance()->GetSubsystem<UFrontierBotRuns>();
                if(!Check(Jobs && !Career->HasSavedOwner(),TEXT("expected a fresh bot test profile"))) return;
                for(int32 I=0;I<2;++I)
                {
                    FFrontierBotRun Job;
                    Job.Ticket={Career->OwnerId(),FGuid::NewGuid(),I?15:1,I?2:5,2,0,false};
                    Job.Transit=5.f;
                    Job.Reward.XP=35;
                    Job.Reward.Credits=55;
                    Job.Reward.Objectives=1;
                    Job.Enemies.Add({1,1,I?120.f:5.f,0.f,I?120.f:5.f});
                    auto& Fighter=Job.Bots.AddDefaulted_GetRef();
                    Fighter.HP=Fighter.MaxHP=I?1.f:100.f;
                    Fighter.Lives=1;
                    Fighter.Hit=20;
                    Fighter.Rate=5;
                    Fighter.Delay=I?10.f:0.f;
                    Fighter.Capacity=Fighter.Ammo=3;
                    Fighter.Reload=1.f;
                    if(!Check(Jobs->Detach(*Career,MoveTemp(Job)),TEXT("could not queue bot battle"))) return;
                }
            }
            const auto Pending=FrontierDeferred::Collect(*Career);
            if(!Check(Pending.Waiting==2 && !Pending.Granted && !Pending.Lost && !Pending.Failed &&
                !Career->ForRole(5).Chests && !Career->ForRole(2).Chests,TEXT("premature bot settlement"))) return;
            if(!Read)
            {
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_BOT_SAVED PASS waiting=2 rewards=0"));
                CrewFrame=-1;
                FPlatformMisc::RequestExit(false);
            }
        }
        else if(CrewFrame==300)
        {
            const auto End=FrontierDeferred::Collect(*Career);
            auto* Reloaded=UFrontierCareer::Read();
            if(!Check(End.Granted==1 && End.Lost==1 && !End.Waiting && !End.Failed && Reloaded &&
                Reloaded->OwnerId()==Career->OwnerId() && Reloaded->ForRole(5).Chests==1 &&
                Reloaded->ForRole(5).Deaths==3 && !Reloaded->ForRole(2).Chests &&
                Reloaded->MapReward(1,false) && !Reloaded->MapReward(15,false),
                TEXT("restarted battles did not settle to original role"))) return;
            const auto Repeat=FrontierDeferred::Collect(*Reloaded);
            if(!Check(!Repeat.Granted && !Repeat.Lost && !Repeat.Already && !Repeat.Waiting && !Repeat.Failed,
                TEXT("duplicate settlement after save reload"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_BOT_RESUME PASS won=1 lost=1 chests=1 duplicate=0 deaths=3"));
            CrewFrame=-1;
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if (!Check(NetworkDesk && !bCareerWriteError && !Deck.bSaveError,TEXT("session or save failure")) || Shared->Shuttle) return;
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
        const bool ExitTest=FParse::Param(Args,TEXT("FrontierCrewObserverExit"));
        if(CrewFrame==435 && !ExitTest)
        {
            if(!Check(Shared->bFinal && Shared->Crew.Lost && Shared->Settlements==1 &&
                !Shared->bCleared && !CanEndObservation() && !CanAcceptInput() && !bChest && !CanClaimCoop() &&
                Rules.Room(Shared->Crew.Room).bFinished && !Rules.Room(Shared->Crew.Room).bWon &&
                !Rules.Member(1).Lives && !Rules.Member(2).Lives && !Rules.Member(3).Lives &&
                !Rules.Ban(1) && ActiveAccount()==1 && !SubmitRetry(),TEXT("wipe or settlement"))) return;
            Shot(TEXT("defeat"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREW_LIFE PASS lives=0 retries=2 guest_idle_hit=1 checkpoint=1 observer=1 control=1 guest_rejoin=1 wipe=3 rewards=0"));
            CrewFrame=-1;
            return;
        }
        if (!Check(!Deck.bOpen && !Deck.bPaused && !CanRecordCareer() && !Shared->Crew.Lost && !Shared->bCleared &&
            Shared->Crew.Count==3 && Shared->MapId==4 && Shared->Crew.Room==Rules.RoomOf(1) && Shared->Crew.Room>0 &&
            !Rules.Room(Shared->Crew.Room).bFinished,TEXT("unexpected instance state"))) return;
        switch (CrewFrame)
        {
        case 5:
            if (!Check(Shared->Crew.Seat[0].Id==1 && RoleIndex==1 && PilotGear->Life>0 && Rules.Member(1).Lives==3 &&
                Rules.CanAct(1),TEXT("initial owner"))) return;
            {
                auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
                auto* Guest=Shared->Pilots[1].Get();
                auto* GuestState=Shared->Member(2);
                if(!Check(Mode && Guest && GuestState && CanAcceptInput() &&
                    !Mode->AdmitOrder(*GuestState,*this,NextMissionCommand()) &&
                    !Mode->AdmitOrder(*Shared->Member(1),*Guest,Guest->NextMissionCommand()) &&
                    !Guest->SubmitMissionCommand(Guest->NextMissionCommand()),TEXT("foreign input while alive"))) return;
                auto* ControllerProbe=Cast<APlayerController>(GetController());
                if (!Check(ControllerProbe && ControllerProbe->GetPawn()==this,TEXT("original controller"))) return;
                ControllerProbe->Possess(Guest);
                if (!Check(ControllerProbe->GetPawn()==this && !Guest->GetController() &&
                    Guest->GetPlayerState()==GuestState,TEXT("engine possession while alive"))) return;
                {
                    TGuardValue<FGuid> ChangedProfile(Shared->Member(1)->BoundProfile,GuestState->BoundProfile);
                    if(!Check(!CanAcceptInput() && !SubmitMissionCommand(NextMissionCommand()),TEXT("foreign profile"))) return;
                }
                // Even a corrupted slot must not grant access to the guest.
                TGuardValue<int32> Changed(Shared->Crew.Seat[0].Id,2);
                if(!Check(!IsMissionRoleValid() && ActiveAccount()==1 && !CanAcceptInput(),TEXT("mutable owner binding"))) return;
            }
            OpenPause();
            CrewVerifyAge=Shared->Crew.Age;
            break;
        case 14:
            if (!Check(Shared->Crew.Status && Shared->Crew.Age>CrewVerifyAge && Rules.Disconnect(1),TEXT("status froze mission"))) return;
            CrewVerifyAge=Shared->Crew.Age;
            break;
        case 22:
            if (!Check(Shared->Crew.Status && Shared->Crew.Age>CrewVerifyAge && Shared->Debrief.ActiveSeconds>.35 &&
                Rules.Member(1).bIdle && Rules.Grace(1)>0 && !Rules.CanAct(1) &&
                Shared->Crew.Seat[1].Id==2 && Shared->Crew.Seat[1].Age>0 && Rules.Disconnect(2),
                TEXT("disconnect idle state"))) return;
            CrewVerifyAge=Shared->Crew.Seat[1].Age;
            Shot(TEXT("status-idle"));
            break;
        case 28:
            if (!Check(Shared->Crew.Seat[1].Age==CrewVerifyAge && !Rules.CanAct(2) && CoopAllyAlive(1),
                TEXT("idle guest moved or became untargetable"))) return;
            CoopAllyDamage(1,100000.f);
            if (!Check(Shared->Crew.Seat[1].HP<=0 && Rules.Member(2).Lives==2 && Rules.Reconnect(2) &&
                !CoopAllyAlive(1),TEXT("idle damage or premature guest revival"))) return;
            if (!Check(Rules.Reconnect(1) && Rules.CanAct(1) && !Rules.Grace(1) && Rules.Member(1).Lives==3,
                TEXT("reconnect changed lives or permissions"))) return;
            OpenPause();
            break;
        case 36: case 121: case 206:
        {
            const int32 Remaining=3-(CrewFrame-36)/85;
            if (!Check(!Shared->Crew.Status && PilotGear->Life>0 && Shared->Crew.Down<=0 && Rules.Member(1).Lives==Remaining &&
                Shared->Crew.Seat[0].Id==1,TEXT("unexpected life before hit"))) return;
            if (CrewFrame==121 && !Check(Shared->CapturedStage==1 && !Shared->CheckpointObjects.IsEmpty(),
                TEXT("missing validated checkpoint snapshot"))) return;
            // Supply a lethal hit. The ordinary crew step must handle the
            // entire down timer, checkpoint retry and spectator transition.
            PilotGear->Life=0.f;
            break;
        }
        case 47: case 132:
            if (!Check(PilotGear->Life<=0.f && Shared->Crew.Down>0.f && Rules.Member(1).Lives==(CrewFrame==47?2:1),
                TEXT("down timer or duplicate life charge"))) return;
            if (CrewFrame==47) Shot(TEXT("down"));
            break;
        case 111: case 196:
        {
            const FVector Delta=Feet()-(Shared->Crew.Stage>0?Shared->Crew.Checkpoint:Campaign.Spawn);
            if (!Check(!Delta.ContainsNaN() && Delta.Size2D()<100. && FMath::Abs(Delta.Z)<130. &&
                PilotGear->Life>0 && Shared->Crew.Down<=0 && Rules.Member(1).Lives==(CrewFrame==111?2:1) && Rules.CanAct(1),
                TEXT("invalid checkpoint respawn"))) return;
            if (CrewFrame==111)
            {
                if (!Check(CoopAllyAlive(1) && Rules.Member(2).Lives==2 && Shared->Crew.Seat[1].Age>CrewVerifyAge,
                    TEXT("guest failed to respawn or lost extra life"))) return;
                Shot(TEXT("respawn"));
            }
            else Shot(TEXT("checkpoint"));
            break;
        }
        case 115:
        {
            // Resolve the first squad through the normal damage and gate paths.
            // Assigning a stage while its guards live would invalidate the snapshot.
            auto& Field=Shared->Field;
            if (!Check(CoopStage()==0 && Shared->CapturedStage==0 && Shared->CheckpointObjects.IsEmpty(),
                TEXT("unexpected checkpoint before first squad"))) return;
            for (int32 Id:Field.Lines[0].Squad.Post)
            {
                if (!Check(Field.Agents.IsValidIndex(Id),TEXT("missing checkpoint guard"))) return;
                auto& Guard=Field.Agents[Id];
                if (Guard.HP>0.f) Field.HitAgent(*this,Guard,Guard.Feet,FVector::ForwardVector,Guard.HP+10.f);
            }
            Field.UnlockCoop(*this);
            Check(Shared->Crew.Stage==1 && Rules.Room(Shared->Crew.Room).Stage==1 &&
                (Shared->Crew.Checkpoint-Campaign.Spawn).Size2D()>=200.,TEXT("checkpoint event"));
            break;
        }
        case 287:
            if(!Check(Shared->Crew.CanCycle && Shared->Crew.Watching==1 && CanEndObservation() &&
                !CanAcceptInput(),TEXT("observer controls not ready"))) return;
            Shared->Crew.WatchStep=FrontierWatch::TapDirection(FrontierWatch::ButtonOffset,FrontierWatch::ButtonY);
            break;
        case 288:
        case 290:
            if(!Check(Shared->Crew.Watching==2 && !CanAcceptInput() && ActiveAccount()==1 &&
                !Shared->Pilots[2]->GetController(),TEXT("observer next or persistent selection"))) return;
            if(CrewFrame==290) Shared->Crew.WatchStep=FrontierWatch::TapDirection(
                -FrontierWatch::ButtonOffset,FrontierWatch::ButtonY);
            break;
        case 292:
            if(!Check(Shared->Crew.Watching==1 && ActiveAccount()==1 && !CanAcceptInput(),
                TEXT("previous camera changed owner"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_WATCH cycle=1 persistent=1 control=0"));
            break;
        case 294:
        {
            auto* Original=Shared->Member(1);
            auto* GuestState=Shared->Member(2);
            auto* Guest=Shared->Pilots[1].Get();
            auto* Mode=GetWorld()->GetAuthGameMode<AFrontierMode>();
            auto* PC=Cast<APlayerController>(GetController());
            if(!Check(PC && PC->GetPawn()==this && PC->GetViewTarget()==this && View && View->IsActive() &&
                ActiveAccount()==1 && Shared->Crew.Seat[0].Id==1 && RoleIndex==1 && Shared->Crew.OwnerRole==1 &&
                !Shared->Crew.Down && !Rules.Member(1).Lives && !Rules.CanAct(1) && !Rules.Ban(1) &&
                Shared->Crew.Spectating && Shared->Crew.Watching==1 && CanEndObservation() && PilotGear->Life<=0 &&
                Original && !Original->LivesRemaining && Original->ClassIndex==1 && GuestState && Mode &&
                Guest && !Guest->GetController() && Guest->ActiveAccount()==2 && Guest->RoleIndex==GuestState->ClassIndex &&
                !Shared->Pilots[2]->GetController(),TEXT("spectator or seat identity"))) return;
            const FVector Focus=CoopAllyFeet(1)+FVector(0,0,85);
            CastChecked<APlayerController>(GetController())->Possess(Guest);
            if (!Check(PC->GetPawn()==this && !Guest->GetController() &&
                Guest->GetPlayerState()==GuestState,TEXT("engine possession after death"))) return;
            const auto Sight=(Focus-View->GetComponentLocation()).GetSafeNormal();
            if(!Check(FVector::DotProduct(Sight,View->GetForwardVector())>.99,TEXT("camera not aimed at survivor"))) return;
            const auto Revision=Career->CurrentRevision();
            const auto HP=Guest->PilotGear->Life;
            const auto Ammo=Guest->PilotGear->Ammo;
            const auto Location=Guest->GetActorLocation();
            const auto OriginalDamage=Original->Contribution.Damage;
            const auto GuestDamage=GuestState->Contribution.Damage;
            auto Order=NextMissionCommand();
            Order.Input.Fire=Order.Input.Power=true;
            Order.Input.Forward=1;
            Order.Input.Slot=0;
            if(!Check(!CanAcceptInput() && !CanActivatePower() && !SubmitMissionCommand(Order) && !SubmitRetry() &&
                !SubmitConsole(EFrontierConsoleAction::Open,0) && !PilotGear->Commands.Waiting() &&
                !Mode->AdmitOrder(*GuestState,*this,Order) &&
                !Mode->AdmitOrder(*Original,*Guest,Guest->NextMissionCommand()) &&
                !Guest->SubmitMissionCommand(Guest->NextMissionCommand()) &&
                !Mode->Resolve(*this,true),TEXT("observing enabled combat or control"))) return;
            {
                TGuardValue<bool> PermitTestInventory(bCheckRun,false);
                UseFirstAid(0);
            }
            FFrontierMotion::FStep Step;
            SimulateMission(1.f/30.f,Order.Input,Step);
            if(!Check(Career->CurrentRevision()==Revision && PilotGear->Life<=0 &&
                Guest->PilotGear->Life==HP && Guest->PilotGear->Ammo==Ammo && Location.Equals(Guest->GetActorLocation()) &&
                Original->Contribution.Damage==OriginalDamage && GuestState->Contribution.Damage==GuestDamage,
                TEXT("blocked action affected pilot state"))) return;
            {
                TGuardValue<int32> BotHit(Shared->AttackAccount,2);
                CreditDamage(20.f,0.f,TEXT("probe/crew"));
            }
            if(!Check(Original->Contribution.Damage==OriginalDamage && GuestState->Contribution.Damage==GuestDamage+20.,
                TEXT("AI attack credited to spectator"))) return;
            Shot(TEXT("observer"));
            CrewVerifyAge=float(Shared->Debrief.ActiveSeconds);
            break;
        }
        case 296:
            if(!Check(Shared->Debrief.ActiveSeconds>CrewVerifyAge && Rules.Disconnect(2) &&
                !CanAcceptInput() && !Rules.Grace(1),TEXT("guest disconnect while observing"))) return;
            break;
        case 297:
            if(!Check(Shared->Crew.Watching==2 && !Shared->Crew.CanCycle && !Shared->Crew.Status && ActiveAccount()==1 &&
                !CanAcceptInput() && Rules.Reconnect(2) && !CanAcceptInput() &&
                Rules.Disconnect(1) && !CanEndObservation(),TEXT("guest reconnect transferred authority"))) return;
            break;
        case 300:
            if(!Check(Shared->Crew.Status && Shared->Crew.Watching==2 && Rules.Grace(1) && !CanAcceptInput() && Rules.Reconnect(1) &&
                !CanAcceptInput() && !Rules.Member(1).Lives && CanEndObservation(),TEXT("observer rejoin"))) return;
            Shot(TEXT("observer-status"));
            break;
        case 304:
            OpenPause();
            if(ExitTest)
            {
                if(!Check(Rules.Disconnect(2),TEXT("second guest disconnect"))) return;
                Rules.Tick(FFrontierSquad::GraceSeconds);
            }
            else
            {
                if(!Check(CoopAllyAlive(1) && CoopAllyAlive(2) && Rules.Member(2).Lives==2 && Rules.Member(3).Lives==3,
                    TEXT("unexpected guest lives before damage"))) return;
                CoopAllyDamage(1,100000.f);
                CoopAllyDamage(2,100000.f);
            }
            break;
        case 305:
            if(ExitTest)
            {
                FGuid Run;
                if(!Check(FGuid::Parse(CoopRunId(),Run),TEXT("missing spectator ticket id"))) return;
                const FrontierDeferred::FTicket Ticket{Career->OwnerId(),Run,Shared->MapId,RoleIndex,3,0,false};
                if(!Check(!Rules.RoomOf(2) && Rules.Ban(2)>0 && !CoopAllyAlive(1) && Shared->Crew.Seat[1].HP<=0 &&
                    Shared->Crew.Watching==2 && Rules.CanAct(3) && ActiveAccount()==1 && !CanAcceptInput() &&
                    EndLocalObservation() && !EndLocalObservation() && !Shared->bFinal && !Shared->Settlements &&
                    !bChest && !CanClaimCoop() && !Rules.Ban(1) && !Rules.RoomOf(1) && !Rules.RoomOf(3) &&
                    FrontierDeferred::Pending(Ticket) && Rules.Create(1,Shared->MapId,1) &&
                    Rules.Join(3,Rules.RoomOf(1),0) && Rules.Leave(3) && Rules.Leave(1),
                    TEXT("local observation exit, pending payout or instant matchmaking"))) return;
                Deck.bTravel=true;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_WATCH deferred=1 requeue=1 premature=0"));
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREW_LIFE PASS lives=0 retries=2 guest_idle_hit=1 checkpoint=1 observer=1 control=1 guest_rejoin=1 guest_timeout=1 exit=1 rewards=0"));
                CrewFrame=-1;
            }
            else if(!Check(Shared->Crew.Watching==INDEX_NONE && !Shared->Crew.Lost && !CanAcceptInput() &&
                Rules.Member(2).Lives==1 && Rules.Member(3).Lives==2,TEXT("waiting for respawns"))) return;
            break;
        case 369: case 434:
            if(!Check(CoopAllyAlive(2) && (CrewFrame==369?CoopAllyAlive(1):!CoopAllyAlive(1)) &&
                Shared->Crew.Spectating && !CanAcceptInput() && ActiveAccount()==1 &&
                Rules.Member(3).Lives==(CrewFrame==369?2:1),TEXT("non-owner respawn"))) return;
            if(CrewFrame==369) CoopAllyDamage(1,100000.f);
            CoopAllyDamage(2,100000.f);
            break;
        default: break;
        }
        return;
    }

    const bool Travel=FParse::Param(Args,TEXT("FrontierCrewTravel"));
    const bool ContinueQA=Travel && FParse::Param(Args,TEXT("FrontierCrewPay")) &&
        FParse::Param(Args,TEXT("FrontierCrewContinue"));
    if(ContinueQA && Service.ContinueStep==3 && !Shared->Crew.Count)
    {
        const auto Room=Rules.Room(Rules.RoomOf(1));
        if(!Check(Deck.bOpen && Deck.Page==P::Home && !Service.LaunchRoom && Service.Run.IsEmpty() &&
            Room.Id>0 && Room.Map==17 && Room.bPrivate && !Room.bStarted && !Room.bFinished &&
            Room.Members.Num()==3 && Room.Host==1 && Rules.RoomOf(2)==Room.Id && Rules.RoomOf(4)==Room.Id &&
            Rules.Member(1).Lives==3 && Rules.Member(2).Lives==3 && Rules.Member(4).Lives==3 &&
            Rules.Member(1).Role==5 && Rules.Member(2).Role==2 && Rules.Member(4).Role==5 &&
            Career->ForRole(5).Chests>=3 && !Rules.Ban(1),TEXT("menu lost party or rewards"))) return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_CONTINUE PASS maps=4,4,17 chests=9 party=3 home=1"));
        CrewFrame=-1;
        return;
    }
    const bool Leave=FParse::Param(Args,TEXT("FrontierCrewForfeit"));
    const bool Timeout=FParse::Param(Args,TEXT("FrontierCrewTimeout"));
    if(Travel && (Leave || Timeout) && !Shared->Crew.Count && Rules.Ban(1))
    {
        const auto SavedUntil=UFrontierMenuSave::Read()->CoopBlockedUntil-FDateTime::UtcNow().ToUnixTimestamp();
        if(!Check(!Service.LaunchRoom && Rules.RoomOf(1)==0 && !Rules.Create(1,4,0) &&
            SavedUntil>160 && SavedUntil<=180 && Rules.Ban(1)>160 &&
            !bChest && Career->ForRole(5).Chests==0,TEXT("penalty or premature chest"))) return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_FORFEIT PASS timeout=%d remaining=%d"),int32(Timeout),Rules.Ban(1));
        CrewFrame=-1;
        return;
    }
    if (Shared->Crew.Count>0)
    {
        // OpenLevel creates a new pilot. The directory and identities must
        // survive travel, including the owner and both bot loadouts.
        if (CrewFrame==12)
        {
            const int32 ExpectedMap=ContinueQA && Service.ContinueStep==2?17:4;
            if (!Check(Travel && Shared->MapId==ExpectedMap && Shared->Crew.Count==3 && Shared->Crew.Room>0 && Shared->Crew.Room==Service.LaunchRoom &&
                (!ContinueQA || (Service.Run!=Service.PriorCrewRun && !Shared->Crew.Stage && !Shared->Settlements)) &&
                !Service.Run.IsEmpty() && !Deck.bOpen && !Deck.bPaused && Rules.Room(Shared->Crew.Room).bStarted &&
                Shared->Crew.Seat[0].Id==1 && Shared->Crew.Seat[1].Id==2 && Shared->Crew.Seat[2].Id==4 &&
                Shared->Crew.Seat[0].Role==5 && Shared->Crew.Seat[1].Role==2 && Shared->Crew.Seat[2].Role==5 &&
                RoleIndex==5 && Rules.CanAct(1) && Rules.CanAct(2) && Rules.CanAct(4) && !Rules.RoomOf(3) &&
                Shared->Crew.Age>0 && PilotGear->Life>0,TEXT("OpenLevel lost crew, loadout or mission"))) return;
            Shot(TEXT("arrival"));
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_LOBBY PASS transfer=1 map=%d size=3"),Shared->MapId);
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
            SettleMission(0,false);
            if(!Check(!Shared->bFinal && !Shared->Settlements && !bChest,TEXT("premature win"))) return;
            for(int32 N=1;N<=3;++N) OnCoopCheckpoint(N,Feet());
            Shared->JobIndex=Campaign.Jobs.Num();
            Shared->bCheckpoint=true;
            Shared->Duel.HP=Shared->Duel.Armor=0;
            SetActorLocation(Campaign.Exit+FVector(0,0,98),false,nullptr,ETeleportType::TeleportPhysics);
            // Controlled feature probe. A guest with less damage wins on objective work.
            for(auto& Person:Shared->Roster)
            {
                auto& Row=Person->Contribution;
                Row.Damage=Row.Team=Row.Objectives=0.;
            }
            Shared->RecordHit(1,TEXT("probe/boss"),1000.,510.,490.);
            Shared->RecordHit(2,TEXT("probe/boss"),490.,490.,0.);
            Shared->CompleteGoal(2,1001);
            Shared->CompleteGoal(2,1001);
            TSet<FGuid> Profiles;
            int32 Chests[3]{};
            // Introduce a real concurrent revision in the isolated QA slot.
            if (!Check(Career->RecordObjective(0),TEXT("bind owner before stale writer"))) return;
            auto* ParallelSave=UFrontierCareer::Read();
            if (!Check(ParallelSave && ParallelSave->OwnerId()==Career->OwnerId() && ParallelSave->RecordObjective(0),
                TEXT("competing write"))) return;
            const auto CountIssued=[](const UFrontierCareer& Profile)
            {
                int32 Count=0;
                for (const auto& Item:Profile.GetItems()) if (Item.IsIssued()) ++Count;
                return Count;
            };
            const int32 PriorIssue=CountIssued(*ParallelSave);
            const int32 PriorLevel=ParallelSave->ForRole(5).Level;
            const auto ExpectedRevision=ParallelSave->CurrentRevision()+1;
            for(int32 I=0;I<3;++I)
            {
                const auto& Seat=Shared->Crew.Seat[I];
                const auto* Person=Shared->Member(Seat.Id);
                if(!Check(Person && Person->ClassIndex==Seat.Role && Person->Recipient &&
                    (Person->Recipient.Get()==Career.Get())==(I==0) &&
                    Person->BoundProfile.IsValid() && Person->BoundProfile==Person->Recipient->OwnerId() &&
                    !Profiles.Contains(Person->BoundProfile),TEXT("recipient binding"))) return;
                Profiles.Add(Person->BoundProfile);
                Chests[I]=Person->Recipient->ForRole(Seat.Role).Chests;
                if(ContinueQA)
                {
                    if(!Service.ContinueStep) Service.ContinueProfiles[I]=Person->BoundProfile;
                    if(!Check(Service.ContinueProfiles[I]==Person->BoundProfile && Chests[I]==Service.ContinueStep,
                        TEXT("party profile or accumulated reward changed on travel"))) return;
                }
            }
            SettleMission(0,false);
            SettleMission(0,false);
            Shared->CompleteGoal(1,1002);
            for(int32 I=0;I<3;++I)
            {
                const auto& Seat=Shared->Crew.Seat[I];
                const auto* Person=Shared->Member(Seat.Id);
                if(!Check(Person && Person->Recipient && Person->BoundProfile==Person->Recipient->OwnerId() &&
                    Profiles.Remove(Person->BoundProfile)==1 && Person->Recipient->ForRole(Seat.Role).Chests==Chests[I]+1,
                    TEXT("missing or duplicate personal chest"))) return;
            }
            auto* Saved=UFrontierCareer::Read();
            // The grant is one additional, independently retryable transaction
            // only if a level-up added actual items. Never allow a second chest.
            const int32 Added=CountIssued(*Career)-PriorIssue;
            const bool Advanced=Career->ForRole(5).Level>PriorLevel;
            if(!Check(Added>=0 && (!Added || Advanced) && Saved &&
                CountIssued(*Saved)==CountIssued(*Career) && !bCareerWriteError &&
                Career->EnsureFieldKit() && Career->CurrentRevision()==Saved->CurrentRevision(),
                TEXT("milestone issue lost or repeated"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SETTLEMENT issue=%d before=%d after=%d"),
                Added,PriorLevel,Career->ForRole(5).Level);
            if(!Check(Shared->Settlements==1 && Shared->Winner.Id==2 && Shared->Winner.Objectives==1. &&
                Shared->Member(1)->Contribution.Objectives==0. && Shared->Winner.Team>0 &&
                CanClaimCoop() && Shared->bCleared && bChest && CoopGuestRoles().Num()==2 &&
                Saved && Saved->OwnerId()==Career->OwnerId() && Saved->ForRole(5).Chests==Chests[0]+1 &&
                Saved->CurrentRevision()==ExpectedRevision+(Added>0?1:0) && Saved->ForRole(0).Objectives==ParallelSave->ForRole(0).Objectives,
                TEXT("settlement did not persist once"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SETTLEMENT PASS owner=1 duplicate=0 mvp=2 profiles=3 chests=3 conflict=1"));
        }
        if(Shared->bCleared && OutcomeAge>2.3f)
        {
            if(!ContinueQA || Service.PriorCrewRun!=Service.Run)
            {
                Shot(TEXT("mvp"));
                if(ContinueQA)
                {
                    // Capture the settled frame before launching a new run.
                    Service.PriorCrewRun=Service.Run;
                    return;
                }
            }
            if(ContinueQA)
            {
                if(!Check(NextDestination()==FrontierMissions::Next(Shared->MapId),TEXT("next action unavailable"))) return;
                if(Service.ContinueStep==1 && !bShowCrewMaps)
                {
                    ResultTap(22,FrontierRewards::Center(true));
                    if(!Check(bShowCrewMaps && !Deck.bTravel,TEXT("map picker unavailable"))) return;
                    ResultTap(423,-249);
                    if(!Check(!bShowCrewMaps && !Deck.bTravel,TEXT("could not cancel selection"))) return;
                    ResultTap(22,FrontierRewards::Center(true));
                    Shot(TEXT("map-picker"));
                    return;
                }
                switch(Service.ContinueStep++)
                {
                case 0:
                    ResultTap(-233,FrontierRewards::Center(true));
                    break;
                case 1:
                    ResultTap(403.5f,125);
                    break;
                default:
                    ResultTap(-449,FrontierRewards::Center(true));
                    break;
                }
                if(!Check(Deck.bTravel,TEXT("result tap did not travel"))) return;
            }
            CrewFrame=-1;
        }
        return;
    }
    const P Expected=CrewFrame<=3?P::Home:CrewFrame==4?P::PvE:CrewFrame==5?P::Maps:P::Coop;
    if (!Check(Deck.bOpen && !Deck.bPaused && !Service.LaunchRoom &&
        Deck.Page==Expected,TEXT("unexpected page"))) return;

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
    case 3: Click(A::CrewOpen,0); break;
    case 4: Click(A::TeamMaps); break;
    case 5:
        if(!Check(Deck.bTeamMaps && Deck.Destination==1 && Target(A::Map,1)!=INDEX_NONE &&
            !RoomId,TEXT("co-op picker or premature room"))) return;
        Click(A::Start);
        if(!Check(Deck.Page==P::Coop && Lobby.Mode==V::Board && !Lobby.FromPvP && Lobby.Map==1 &&
            !Rules.RoomOf(1),TEXT("co-op picker did not transfer selection"))) return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_LOBBY picker=team map=1 board=1"));
        break;
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
    case 6: Click(A::CrewNet); break;
    case 7:
        if(!Check(Lobby.Mode==V::Network && Target(A::CrewSize,FrontierLocal::Duel)!=INDEX_NONE &&
            Target(A::CrewSize,2)!=INDEX_NONE &&
            Target(A::CrewSize,3)!=INDEX_NONE && Target(A::CrewSize,6)!=INDEX_NONE &&
            Target(A::CrewSize,10)!=INDEX_NONE && Target(A::CrewMap,1)!=INDEX_NONE &&
            Target(A::CrewConnect,0)!=INDEX_NONE && Target(A::CrewConnect,1)!=INDEX_NONE,
            TEXT("C9 local match controls"))) return;
        for(int32 N=1;N<=8;++N) if(Target(A::CrewChannel,N)==INDEX_NONE) return;
        Click(A::CrewSize,10);
        CoopAction(A::CrewChannel,8);
        CoopAction(A::CrewMap,-1);
        CoopAction(A::CrewChannel,9);
        CoopAction(A::CrewSize,4);
        if(!Check(LinkFormat==10 && Channel==8 && Lobby.Map==FrontierMissions::Last && !Deck.bTravel,
            TEXT("C9 channel, team size or map bounds"))) return;
        CoopAction(A::CrewMap,1);
        Shot(TEXT("local-link"));
        break;
    case 8:
        if(!Check(Lobby.Map==1 && !RoomId,TEXT("C9 map wrap or accidental room creation"))) return;
        Click(A::CrewBack);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_WATCH lobby=1 channels=8 formats=5"));
        break;
#endif
    case 9:
        if (!Check(Lobby.Mode==V::Board && !RoomId && Rules.List().IsEmpty(),TEXT("board not empty"))) return;
        Shot(TEXT("board")); break;
    case 11: Click(A::CrewNew); break;
    case 12: case 13: case 14: Click(A::CrewMap,1); break;
    case 15: Click(A::CrewLock,1); break;
    case 16: case 17: Click(A::CrewDigit,0); break;
    case 18: Click(A::CrewDigit,7); break;
    case 21:
        if (!Check(Lobby.Mode==V::Create && Lobby.Map==4 && Lobby.Locked && Lobby.Pin.Len()==3,
            TEXT("private room form"))) return;
        Shot(TEXT("private-form")); break;
    case 23: Click(A::CrewCreate); break;
    case 24:
        if (!Check(RoomId && Rules.Room(RoomId).Host==1 && Rules.Room(RoomId).bPrivate &&
            Lobby.Pin.IsEmpty(),TEXT("create private"))) return;
        Click(A::CrewChoose,5); break;
    case 25:
        if(!Check(!Deck.Targets.ContainsByPredicate([](const FrontierDeck::FTarget& T){return T.Action==A::CrewSeat;}),
            TEXT("account switch offered"))) return;
        CoopAction(A::CrewSeat,2);
        if(!Check(ActiveAccount()==1 && Rules.Member(1).Role==5 && Lobby.Mode==V::Lobby,TEXT("account switch"))) return;
        Click(A::CrewBoard); break;
    case 29:
        if (!Check(Lobby.Mode==V::Board && Rules.List().Num()==1 && Rules.List()[0].bPrivate &&
            !Deck.Targets.ContainsByPredicate([](const FrontierDeck::FTarget& T){return T.Action==A::CrewNet;}),
            TEXT("private listing hidden"))) return;
        Shot(TEXT("locked-list")); break;
    case 30: Click(A::CrewJoin,RoomId); break;
    case 33:
        // Simulate an independent remote join on the directory. The local
        // UI must never impersonate that account, even for this test.
        if(!Check(Lobby.Mode==V::Lobby && !Rules.Join(2,RoomId,5,TEXT("888")) &&
            !Rules.RoomOf(2) && Rules.Member(1).Role==5,TEXT("wrong PIN not rejected"))) return;
        Shot(TEXT("owner-locked")); break;
    case 43:
        if(!Check(Rules.Join(2,RoomId,5,TEXT("007")) && Rules.RoomOf(2)==RoomId,TEXT("valid PIN not accepted"))) return;
        break;
    case 49:
        if(!Check(Rules.Member(1).Role==5 && Rules.Member(2).Role==5,TEXT("duplicate classes refused"))) return;
        Shot(TEXT("duplicates")); break;
    case 51: Click(A::CrewKick,2); break;
    case 52:
        if (!Check(!Rules.RoomOf(2) && !Rules.Ban(2),TEXT("lobby kick"))) return;
        Click(A::CrewInvite); break;
    case 54: Click(A::CrewOffer,2); break;
    case 55: Click(A::CrewOffer,-3); break;
    case 58:
        if (!Check(Lobby.Mode==V::Invite && Rules.RoomOf(2)==RoomId && Rules.RoomOf(3)==RoomId &&
            Rules.Room(RoomId).Members.Num()==3 && !Rules.Invited(RoomId,2) && !Rules.Invited(RoomId,3) &&
            !InviteByName(TEXT("żMIJA")),TEXT("friend, guild or full room"))) return;
        Shot(TEXT("invitations")); break;
    case 63: Click(A::CrewBack); break;
    case 70: Click(A::CrewKick,3); break;
    case 72: Click(A::CrewInvite); break;
    case 74:
        if(!Check(Target(A::CrewNick)!=INDEX_NONE && InviteByName(TEXT("żMIJA")) &&
            Rules.RoomOf(4)==RoomId && !Rules.Invited(RoomId,4),TEXT("nickname invitation"))) return;
        break;
    case 76: Click(A::CrewBack); break;
    case 77:
        CoopAction(A::CrewSeat,4); // Stale command must not redirect a class change.
        Click(A::CrewChoose,0); break;
    case 78:
        if(!Check(Rules.Member(1).Role==0 && Rules.Member(4).Role==5 && Rules.Member(2).Role==2,
            TEXT("changed another pilot's class"))) return;
        Click(A::CrewChoose,5); break;
    case 80: Click(A::CrewBoard); break;
    case 82: Click(A::CrewLoot); break;
    case 88:
        if (!Check(Lobby.Mode==V::Loot,TEXT("loot view"))) return;
        Shot(TEXT("loot")); break;
    case 91: Click(A::CrewBack); break;
    case 130:
    {
        const auto Room=Rules.Room(RoomId);
        if (!Check(Lobby.Mode==V::Lobby && ActiveAccount()==1 && Room.Host==1 && Room.Members.Num()==3 &&
            Room.Members[0].Id==1 && Rules.RoomOf(2)==RoomId && Rules.RoomOf(4)==RoomId &&
            !Rules.RoomOf(3) && Rules.Member(1).Role==5 && Rules.Member(2).Role==2 &&
            Rules.Member(4).Role==5 && Target(A::CrewStart)!=INDEX_NONE,TEXT("full roster"))) return;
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
