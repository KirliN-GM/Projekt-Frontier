#include "FrontierGame.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontierMobile.h"
#include "FrontierGlyphs.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontierArsenal.h"
#include "FrontierInspection.h"
#include "FrontierAres.h"
#include "Misc/DateTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "FrontierMenuSave.h"
#include "FrontierPlaylist.h"
#include "FrontierPilotVoice.h"
#include "FrontierReactions.h"
#include "Engine/Engine.h"
#include "LegacyScreenPercentageDriver.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UnrealClient.h"

// Drive the targets from the previous rendered frame. Never retain a target
// reference through DeckAction, which can discard the entire layout.
void AFrontierPilot::InspectDeck()
{
    using A = FrontierDeck::EAction;
    using P = FrontierDeck::EPage;
    if (MenuFrame < 0 || MenuFrame >= 307) return;
    if(MenuHold>0)
    {
        if((MenuFrame==11 || MenuFrame==24 || MenuFrame==86) &&
            FParse::Param(FCommandLine::Get(),TEXT("FrontierBasePerf12")))
        {
            const double Now=FPlatformTime::Seconds();
            if(MenuHold<=100)SweepTimes.Add(float((Now-SweepTick)*1000.));
            SweepTick=Now;
            if(MenuHold==1 && SweepTimes.Num()==100)
            {
                SweepTimes.Sort();
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_BASEPERF phase=%d n=100 p95=%.3f p99=%.3f max=%.3f"),
                    MenuFrame,SweepTimes[94],SweepTimes[98],SweepTimes[99]);
                SweepTimes.Reset();
            }
        }
        --MenuHold;
        return;
    }
    ++MenuFrame;
    if(MenuFrame==24 || MenuFrame==56 || MenuFrame==58 || MenuFrame==60 || MenuFrame==62 || MenuFrame==68)MenuHold=6;
    auto Check = [&](bool bOk, const TCHAR* Reason)
    {
        if (!bOk && MenuFrame >= 0)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_MENU_TEST FAIL frame=%d page=%d reason=%s"),
                MenuFrame, int32(Deck.Page), Reason);
            MenuFrame = -1;
        }
        return bOk;
    };
    auto Click = [&](A Action, int32 Choice = MIN_int32)
    {
        const int32 Index = Deck.Targets.IndexOfByPredicate([&](const FrontierDeck::FTarget& T)
        {
            return T.Action == Action && (Choice == MIN_int32 || Choice == T.Index);
        });
        if (!Check(Deck.bOpen && Deck.Targets.IsValidIndex(Index), TEXT("missing button"))) return;
        const auto Target = Deck.Targets[Index];
        const FVector2D Center = Target.Rect.GetCenter();
        const double Left=Deck.Page==P::Base && Deck.BaseTab==0?Deck.BaseLeft:0.;
        if (!Check(Center.X >= Left && Center.X <= 1440-Left && Center.Y >= 0 && Center.Y <= 810
            && Deck.Hit(Center) == Index, TEXT("button outside viewport or covered"))) return;
        DeckAction(Target.Action, Target.Index);
    };
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierArenaMenu")))
    {
        if(!Check(NetworkDesk && Career && !Career->IsTransientCareer(),TEXT("persistent training profile"))) return;
        auto& Team=NetworkDesk->ArenaParty;
        if(Team.QAVisits>=2)
        {
            if(MenuFrame==11)
            {
                const bool Kept=Deck.bOpen && Deck.Page==P::Home && Team.Size==3 &&
                    Team.Pick==FrontierArena::Centre && Team.Owner==Career->OwnerId() && Career->HasSavedOwner();
                if(Check(Kept,TEXT("lost team on return to menu")))
                    UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARENA MENU PASS saved=1 party=3 visits=2"));
                FPlatformMisc::RequestExit(false);
            }
            return;
        }
        switch(MenuFrame)
        {
        case 8: if(Check(Deck.Page==P::Home && !Career->HasSavedOwner(),TEXT("test needs a new profile"))) Click(A::CrewPvP); break;
        case 11: Click(A::ArenaMode,FrontierArena::Centre); break;
        case 15: FScreenshotRequest::RequestScreenshot(false); break;
        case 18: Click(A::Format,3); break;
        case 22: FScreenshotRequest::RequestScreenshot(false); break;
        case 25:
            Click(A::Train);
            Check(Deck.bTravel && Team.Size==3 && Team.Pick==FrontierArena::Centre &&
                  Career->HasSavedOwner() && Team.Owner==Career->OwnerId(),TEXT("first launch from menu"));
            break;
        }
        return;
    }
#endif
    auto Shot = [&](P Expected, const TCHAR* Name, bool bMenu = true)
    {
        if (!Check(Deck.Page == Expected && Deck.bOpen == bMenu && !Deck.bTravel
            && (!bMenu || Expected==P::Sticks || !Deck.Targets.IsEmpty()), Name)) return;
        if (FrontierMobile::Enabled())
        {
            const auto* Viewport=GetWorld()->GetGameViewport();
            const auto* Typeface=FrontierDeck::CaptionFont();
            const bool Hide=bMenu && !Range.Active();
            if (!Check(Viewport && bool(Viewport->bDisableWorldRendering)==Hide,TEXT("mobile world visibility")) ||
                !Check(Typeface && Typeface->RuntimeFontSource==ERuntimeFontSource::Asset &&
                    Typeface->GetPathName()==TEXT("/Engine/EngineFonts/Roboto.Roboto"),TEXT("mobile font asset"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_MOBILE_VIEW %s backdropHidden=%d font=Roboto"),Name,Hide);
        }
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_MENU_SHOT frame=%d %s"),MenuFrame,Name);
        // Optional capture-free timing keeps all UI/input checks, but avoids the
        // blocking readback and PNG encoding at each scripted screenshot.
        if(!FParse::Param(FCommandLine::Get(),TEXT("FrontierTimingOnly")))
            FScreenshotRequest::RequestScreenshot(false);
    };
    if (Shared->bShip)
    {
        if (MenuFrame == 8 && Check(bReady && RoleIndex == 3 && !Deck.bOpen && !Deck.bTravel, TEXT("ship transfer")))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_MENU_TEST PASS"));
            MenuFrame = -1;
        }
        return;
    }
    if (!Check(Preferences && bReady && !Shared->bShip && !Deck.bSaveError, TEXT("startup or save failed"))) return;
#if WITH_DEV_AUTOMATION_TESTS
    // Isolated QA profile. Only change the in-memory preview copy and never save it.
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierDropQA")) && FParse::Param(FCommandLine::Get(),TEXT("FrontierMenuTest")))
    {
        MenuHold=0;
        if(MenuFrame==6) Click(A::Stash);
        if(MenuFrame==8)
        {
            if(!Check(Deck.Page==P::Stash && Career && Career->Items.IsValidIndex(Deck.Item),TEXT("roll preview"))) return;
            Career=DuplicateObject<UFrontierCareer>(Career.Get(),this);
            auto& Item=Career->Items[Deck.Item];
            Item.Grade=5;
            Item.SourceMap=10;
            Item.BonusSeed=7263;
            Preferences->bEnglish=false;
        }
        if(MenuFrame==17) Preferences->bEnglish=true;
        if(MenuFrame==14 || MenuFrame==22)
        {
            if(!Check(Career && Career->Items.IsValidIndex(Deck.Item) && Career->Items[Deck.Item].BonusCount()==4,TEXT("four visible bonuses"))) return;
            FScreenshotRequest::RequestScreenshot(Preferences->bEnglish?TEXT("Drop-EN.png"):TEXT("Drop-PL.png"),false,false);
            if(MenuFrame==22) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_DROP_QA PASS")); MenuFrame=-1; }
        }
        return;
    }
#endif
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierChestQA")))
    {
        MenuHold=0;
        if(MenuFrame<5) return;
        const bool Video=FParse::Param(FCommandLine::Get(),TEXT("FrontierChestVideo"));
        const int Tier=Video?5:FMath::Min(5,(MenuFrame-5)/47);
        const int Frame=MenuFrame-5-(Video?0:Tier*47);
        if(MenuFrame==5)
        {
            if(!Check(Career && Career->GetItems().Num()>=3 && !Shared->bCleared,TEXT("chest fixtures"))) return;
            SetDeckOpen(false);
            Preferences->bMuted=false;
            Preferences->EffectsLevel=87;
            Shared->bCleared=bChest=true;
            OutcomeFirst=0;
            SumXP=1750; SumCredits=2360; SumMats=14; SumPremium=3; SumSmall=5; SumLarge=2;
            Shared->Debrief.ActiveSeconds=486.3; Shared->Debrief.Shots=1249; Shared->Debrief.Enemies=64;
            Shared->Debrief.bSide=true;
        }
        if(Frame==0)
        {
            Preferences->bEnglish=Tier%2==0;
            TArray<FFrontierItem> Sample;
            for(int32 I=0;I<3;++I)
            {
                auto& Item=Sample.Add_GetRef(Career->GetItems()[I]);
                Item.Grade=Tier;
                Item.SourceMap=Shared->MapId;
                Item.BonusSeed=7263+I;
                Item.bPending=I==1;
            }
            Shared->Debrief.Snapshot(Sample,0);
        }
        OutcomeAge=Frame>=44 && Tier<5?2.f:Frame/30.f;
        if(!Check(!Deck.bOpen && Shared->bCleared && Shared->Debrief.Gear.Num()==3 &&
            Shared->Debrief.Gear[0].Grade==Tier,TEXT("chest sequence"))) return;
        if(Video || Frame==7 || Frame==29 || Frame==42 || Frame==(Tier==5?61:46))
        {
            const FString Photo=Video?FString::Printf(TEXT("Cargo-%03d.png"),Frame):
                FString::Printf(TEXT("Chest-%d-%02d.png"),Tier,Frame);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_CHEST_QA tier=%d seconds=%.3f frame=%s"),Tier,OutcomeAge,*Photo);
            FScreenshotRequest::RequestScreenshot(Photo,false,false);
        }
        if(Tier==5 && Frame==(Video?74:64))
        {
            if(Video) { UE_LOG(LogTemp,Display,TEXT("FRONTIER_CHEST_VIDEO PASS 75 frames at 30 Hz, presentation only")); }
            else { UE_LOG(LogTemp,Display,TEXT("FRONTIER_CHEST_QA PASS 6 tiers, 24 screenshot requests, presentation only")); }
            MenuFrame=-1;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierDialogueProbe")))
    {
        if(MenuFrame==3) Click(A::Options);
        if(MenuFrame<4)return;
        if(MenuFrame<4+FrontierPilotVoice::Voices)
        {
            const int32 ButtonId=MenuFrame-4;
            Click(A::PilotVoice,ButtonId);
            if(!Check(Preferences->PilotVoice==ButtonId && !PilotSubtitle.IsEmpty(),TEXT("select voice button")))return;
            Click(A::VoiceSample);
            if(!Check(!PilotSubtitle.IsEmpty(),TEXT("listen to selected voice")))return;
            if(ButtonId==FrontierPilotVoice::Voices-1)Shot(P::Options,TEXT("voice selector"));
            return;
        }
        if(!Check(Career && Career->IsTransientCareer() && Campaign.Classes.Num()==6,TEXT("isolated dialogue profile")))return;
        // One class / language / voice per frame. Use the actual mixer and
        // partner bank loader, advancing only the playback clock in this probe.
        const int32 Sample=MenuFrame-4-FrontierPilotVoice::Voices;
        if(Sample==0 && !Check(VerifySpeechReturn(),TEXT("pause and app lifecycle"))) return;
        const int32 Id=Sample/(2*FrontierPilotVoice::Voices);
        const int32 Style=Sample%FrontierPilotVoice::Voices;
        const bool English=(Sample/FrontierPilotVoice::Voices)%2!=0;
        // Replicated snapshot path: ignore rejoining with an active skill,
        // speak once on a fresh cast, then stop on status/death.
        Preferences->PilotVoice=Style;
        Preferences->bEnglish=English;
        TickLinkedVoice(.02f,Id,100.f,30,false,false,false);
        TickLinkedVoice(.02f,Id,100.f,30,true,false,true);
        if(!Check(PilotSubtitle.IsEmpty(),TEXT("no stale call on joining")))return;
        TickLinkedVoice(25.f,Id,100.f,30,false,false,true);
        TickLinkedVoice(.02f,Id,100.f,30,true,false,true);
        if(!Check(!PilotSubtitle.IsEmpty(),TEXT("network skill voice")))return;
        TickLinkedVoice(.02f,Id,0.f,30,true,false,false);
        if(!Check(PilotSubtitle.IsEmpty(),TEXT("network voice cleared")))return;
        FrontierPilotVoice::FPlayback Test;
        FString Caption;
        for(int32 I=0;I<FrontierPilotVoice::Voices;++I)
        {
            const auto Old=Test.Channel;
            Test.Play(this,Id,English,(Style+I)%FrontierPilotVoice::Voices,0,.8f,true,Caption);
            Test.RespondLater(true,0);
            if(!Check(!Caption.IsEmpty() && Test.Channel.IsValid() && Test.Channel->IsPlaying() &&
                (!Old.IsValid() || !Old->IsPlaying()) && !Test.Loading.IsValid(),TEXT("exclusive preview")))return;
        }
        Test.Update(.01f,false,true,Id,English,Style,.8f,Caption);
        if(!Check(Caption.IsEmpty() && !Test.Channel.IsValid(),TEXT("leave preview")))return;
        Test.Director.Random.Initialize(3517);
        FrontierPilotVoice::FSnapshot Situation{100,0,20,false,false,false,false};
        Test.Observe(Situation,.01f,true,false);
        Situation.Powered=true;
        const int32 Call=Test.Observe(Situation,.01f,true,false);
        if(!Check(Call==0 || Call==1,TEXT("fresh call")))return;
        auto StartExchange=[&](int32 Cue)
        {
            Test.Director.Random.Initialize(128);
            Test.Play(this,Id,English,Style,Cue,.8f,false,Caption);
            for(int32 Retry=0;Retry<8 && !Test.Loading.IsValid();++Retry)Test.RespondLater(true,Cue);
            return Check(!Caption.IsEmpty() && Test.Channel.IsValid() && Test.Channel->IsPlaying() &&
                Test.Exchange.Next.Valid() && Test.Loading.IsValid() &&
                Test.Loading.WaitFor(FTimespan::FromSeconds(3)),TEXT("caller and async partner"));
        };
        if(!StartExchange(Call))return;
        constexpr float Step=1.f/30.f;
        for(int32 I=0;I<1230;++I)
        {
            if(I<30)Situation={99.f-I,I+1,19-I%20,(I%2)!=0,(I%3)!=0,(I%4)!=0,false};
            Test.Update(Step,false,true,Id,English,Style,.8f,Caption);
            const int32 Reaction=Test.Observe(Situation,Step,true,false);
            Test.UpdateReply(this,Step,true,Id,Style,English,.8f,Caption);
            if(!Check(Reaction==INDEX_NONE && Test.ReplyRole==INDEX_NONE &&
                !Test.Loading.IsValid() && !Test.Exchange.Next.Valid(),TEXT("stale reaction during burst or silence")))return;
        }
        if(!Check(Caption.IsEmpty() && !Test.Channel.IsValid(),TEXT("silent after burst")))return;
        // Positive control: normal speech and one matching crew response survive.
        Situation.Powered=false;
        Test.Observe(Situation,Step,true,false);
        Situation.Powered=true;
        const int32 Fresh=Test.Observe(Situation,Step,true,false);
        if(!Check(Fresh==(Call^1),TEXT("fresh call after silence")) || !StartExchange(Fresh))return;
        const auto Expected=Test.Exchange.Next;
        const float Delay=Test.Exchange.Wait+.01f;
        Test.Update(Delay,false,true,Id,English,Style,.8f,Caption);
        Test.UpdateReply(this,Delay,true,Id,Style,English,.8f,Caption);
        Test.RespondLater(true,Fresh);
        if(!Check(Test.ReplyRole==Expected.Role && Test.ReplyRole!=Id && Test.Channel.IsValid() &&
            Test.Channel->IsPlaying() && !Caption.IsEmpty() && !Test.Exchange.Next.Valid(),TEXT("one fresh reply")))return;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_DIALOGUE sample=%d role=%d en=%d voice=%d"),Sample,Id,int32(English),Style);
        if(Sample+1==Campaign.Classes.Num()*2*FrontierPilotVoice::Voices)
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_DIALOGUE PASS samples=%d burst=30 idle=1200 stale=0"),Sample+1);
            MenuFrame=-1;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierAresQA")))
    {
        if((MenuFrame==11 || MenuFrame==24 || MenuFrame==86) &&
           FParse::Param(FCommandLine::Get(),TEXT("FrontierBasePerf12"))) MenuHold=132;
        if(!Check(Career && Career->IsTransientCareer(),TEXT("isolated Ares profile"))) return;
        // Move only the disposable order's deadline. No device clock changes,
        // special billing path or wall-clock sleeps in the visual probe.
        auto FinishOrder=[&]()
        {
            if(Career->WorkSite<0) return false;
            Career->WorkDueUtc=FDateTime::UtcNow().ToUnixTimestamp()-1;
            return Career->AdvanceConstruction() && !Career->AdvanceConstruction();
        };
        if(MenuFrame==4)
        {
            Preferences->bEnglish=FParse::Param(FCommandLine::Get(),TEXT("FrontierAresEN"));
            Career->Materials.Init(50000,6);
            Career->Credits=500000;
            Click(A::Base);
        }
        if(MenuFrame==11)
        {
            if(!Check(Deck.Ares && Deck.Ares->Frames>=2 && !Deck.bSiteOpen && Deck.BaseSite==0 &&
                Career->GetColony().Levels[0]==0 && !Career->DevelopBase(1,0) &&
                !Career->DevelopBase(2,0),TEXT("ruins before reconstruction"))) return;
            Shot(P::Base,TEXT("foundation"));
        }
        if(MenuFrame==12) Click(A::BaseSite,0);
        if(MenuFrame==14)
        {
            if(!Check(Deck.bSiteOpen && Deck.BaseSite==0,TEXT("command reconstruction dialog"))) return;
            // Neither a tap on the backdrop nor a stale command may orbit
            // behind the dialog, even before the next layout is generated.
            const float YawBefore=Deck.BaseYaw, ZoomBefore=Deck.BaseZoom;
            DeckAction(A::BaseCamera,1);
            DeckAction(A::BaseCamera,2);
            if(!Check(Deck.bSiteOpen && Deck.BaseYaw==YawBefore && Deck.BaseZoom==ZoomBefore,
                TEXT("modal camera isolation"))) return;
            Shot(P::Base,TEXT("command-dialog"));
        }
        if(MenuFrame==16) Click(A::Develop,0);
        if(MenuFrame==18)
        {
            const auto Cost=Career->GetColony();
            if(!Check(Deck.Ares && !Deck.bSiteOpen && Deck.Ares->IsBuilding() && Cost.Site==0 &&
                Cost.Levels[0]==0 && Cost.Duration==15 && Cost.Credits==500000 && Cost.Stock[0]==50000 &&
                !Career->DevelopBase(0,0) && !Career->DevelopBase(1,0),TEXT("free command repair"))) return;
            Career->WorkDueUtc=FDateTime::UtcNow().ToUnixTimestamp()+8;
        }
        if(MenuFrame==24) Shot(P::Base,TEXT("command-works"));
        if(MenuFrame==27 && !Check(FinishOrder(),TEXT("command deadline"))) return;
        if(MenuFrame==31)
        {
            if(!Check(Deck.Ares && Career->GetColony().Levels[0]==1 && !Deck.Ares->IsBuilding(),TEXT("command reopened"))) return;
            Shot(P::Base,TEXT("command-repaired"));
        }
        if(MenuFrame==33) Click(A::BaseSite,1);
        if(MenuFrame==35)
        {
            if(!Check(Deck.bSiteOpen && Deck.BaseSite==1,TEXT("warehouse construction dialog"))) return;
            Shot(P::Base,TEXT("warehouse-dialog"));
        }
        if(MenuFrame==37) Click(A::Develop,0);
        if(MenuFrame==39)
        {
            const auto Cost=Career->GetColony();
            if(!Check(Deck.Ares && !Deck.bSiteOpen && Deck.Ares->IsBuilding() && Cost.Site==1 &&
                Cost.Levels[1]==0 && Cost.Credits==499920 &&
                Cost.Stock[0]==49990 && !Career->DevelopBase(1,0),TEXT("single debit"))) return;
            Career->WorkDueUtc=FDateTime::UtcNow().ToUnixTimestamp()+10;
        }
        if(MenuFrame==45) Shot(P::Base,TEXT("assembly"));
        if(MenuFrame==54 && !Check(FinishOrder(),TEXT("warehouse completion"))) return;
        if(MenuFrame==55) Click(A::BaseSite,0);
        if(MenuFrame==56) Click(A::Develop,1);
        if(MenuFrame==57 && !Check(FinishOrder(),TEXT("command restoration"))) return;
        if(MenuFrame==61)
        {
            if(!Check(Deck.Ares && Career->GetColony().Levels[0]==2 && !Deck.Ares->IsBuilding(),TEXT("command restored"))) return;
            Shot(P::Base,TEXT("command-restored"));
        }
        if(MenuFrame==62) Click(A::BaseSite,1);
        if(MenuFrame==63) Click(A::BaseClose);
        if(MenuFrame>=64 && MenuFrame<=68) Click(A::BaseCamera,1);
        if(MenuFrame==74)
        {
            if(!Check(Deck.Ares && !Deck.Ares->IsBuilding() && Deck.BaseZoom>2,TEXT("assembly finished"))) return;
            Shot(P::Base,TEXT("warehouse-detail"));
        }
        if(MenuFrame==75) Click(A::BaseCamera,0);
        if(MenuFrame==77) Click(A::BaseService,1);
        if(MenuFrame==79)
        {
            if(!Check(Deck.Page==P::Storage && !Deck.Ares,TEXT("warehouse service and release"))) return;
            for(int32 Target=1;Target<=20;++Target)
            {
                for(int32 I=0;I<6;++I)
                {
                    if(I>Target) continue;
                    while(Career->GetColony().Levels[I]<Target)
                        if(!Check(Career->DevelopBase(I,Career->GetColony().Levels[I]) && FinishOrder(),TEXT("progression"))) return;
                }
            }
            for(int32 I=0;I<6;++I)
                if(!Check(Career->GetColony().Levels[I]==20 && !Career->DevelopBase(I,20),TEXT("level cap"))) return;
            DeckAction(A::Base,0);
        }
        if(MenuFrame==86)
        {
            if(!Check(Deck.Ares && Deck.BaseZoom==1.f && !Deck.bSiteOpen,TEXT("colony overview"))) return;
            Shot(P::Base,TEXT("colony"));
        }
        if(MenuFrame==87)
        {
            if(!Check(Deck.Ares.IsValid(),TEXT("colony picking scene"))) return;
            const int32 Picked=Deck.Ares->Pick(FVector2D(Deck.Ares->ViewWidth*.5,FrontierDeck::FAres::Height*.5-29.));
            if(!Check(Picked==0 && Deck.Ares->Pick(FVector2D(-1,315))==INDEX_NONE &&
                Deck.Ares->Pick(FVector2D(570,FrontierDeck::FAres::Height+1))==INDEX_NONE,TEXT("command center and viewport bounds"))) return;
            // Projected roof markers, shifted down onto visible building surfaces.
            for(int32 Index=1;Index<6;++Index)
            {
                bool Visible=false;
                for(double Drop:{21.,48.,82.,110.})
                    if(Deck.Ares->Pick(Deck.Ares->Markers[Index]+FVector2D(0.,Drop))==Index) {Visible=true;break;}
                if(!Visible) UE_LOG(LogTemp,Error,TEXT("FRONTIER_ARES missed site=%d"),Index);
                if(!Check(Visible,TEXT("visible district picking"))) return;
            }
            DeckAction(A::BaseSite,Picked);
        }
        if(MenuFrame==88)
        {
            if(!Check(Deck.bSiteOpen && Deck.BaseSite==0,TEXT("pick opens HQ"))) return;
            Click(A::BaseClose);
        }
        if(MenuFrame==89 && !Check(!Deck.bSiteOpen && Deck.BaseSite==0,TEXT("close retains site"))) return;
        if(MenuFrame==90) Click(A::BaseSite,3);
        if(MenuFrame==92) Click(A::BaseScan,1);
        if(MenuFrame==93) Click(A::BaseScan,-1);
        if(MenuFrame==94) Click(A::BaseClose);
        if(MenuFrame==95) Click(A::BaseCamera,2);
        if(MenuFrame>=96 && MenuFrame<=99) Click(A::BaseCamera,1);
        if(MenuFrame==105)
        {
            if(!Check(Deck.BaseZoom>2 && Deck.BaseYaw!=24 && Deck.BaseScanMap==Deck.Destination,TEXT("zoom and scan"))) return;
            Shot(P::Base,TEXT("radar"));
        }
        if(MenuFrame==107) Click(A::BaseCamera,0);
        if(MenuFrame==108) Click(A::BaseService,3);
        if(MenuFrame==110)
        {
            if(!Check(Deck.Page==P::Guide && Deck.Entry==Deck.BossCard(Deck.BaseScanMap) && !Deck.Ares,TEXT("target dossier"))) return;
            DeckAction(A::Base,0);
        }
        if(MenuFrame==114) Click(A::BaseSite,4);
        if(MenuFrame==116)
        {
            if(!Check(Deck.bSiteOpen && Deck.BaseSite==4,TEXT("laboratory dialog"))) return;
            Shot(P::Base,TEXT("laboratory-dialog"));
        }
        if(MenuFrame==118) Click(A::BaseService,4);
        if(MenuFrame==120)
        {
            if(!Check(Deck.BaseTab==1 && !Deck.bSiteOpen && !Deck.Ares,TEXT("laboratory"))) return;
            Click(A::BaseTab,0);
        }
        if(MenuFrame==123) Click(A::BaseSite,5);
        if(MenuFrame==125) Click(A::BaseService,5);
        if(MenuFrame==127)
        {
            if(!Check(Deck.BaseTab==2 && !Deck.bSiteOpen && !Deck.Ares,TEXT("fort"))) return;
            Click(A::BaseTab,0);
        }
        if(MenuFrame==129) Click(A::BaseSite,2);
        if(MenuFrame==131) Click(A::BaseService,2);
        if(MenuFrame==133)
        {
            if(!Check(Deck.Page==P::Stash && !Deck.bSiteOpen && !Deck.Ares,TEXT("armory"))) return;
            DeckAction(A::Base,0);
        }
        if(MenuFrame==136) Click(A::BaseSite,0);
        if(MenuFrame==138) Click(A::BaseService,0);
        if(MenuFrame==140)
        {
            if(!Check(Deck.BaseSite==1 && !Deck.bSiteOpen && Deck.Ares,TEXT("command center"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_ARES PASS upgrades=120 sites=6 services=6 pick=6 modal=1 cameraBlocked=1 clock=1"));
            MenuFrame=-1;
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierSurvivalPreview")))
    {
        MenuHold=0;
        if(!Check(Shared->Survival.Active && !Deck.bOpen && Career && Career->IsTransientCareer(),TEXT("survival preview")))return;
        if(MenuFrame==96 || MenuFrame==142 || MenuFrame==175 || MenuFrame==225 || MenuFrame==290)
        {
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir()/FString::Printf(TEXT("Frontier-Fala-%d.png"),MenuFrame),false,false);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_WAVE frame=%d age=%.1f hp=%.1f alive=%d kills=%d"),
                MenuFrame,Shared->Survival.Age,PilotGear->Life,Shared->Survival.Alive(),Shared->Survival.Kills);
        }
        if(MenuFrame==300)
        {
            if(Check(Shared->Survival.Spawned>=6 && Shared->Survival.Age>=4.f,TEXT("wave did not spawn")))
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_WAVE PASS"));
            MenuFrame=-1;
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierMilestonePreview")))
    {
        MenuHold=0;
        if(!Check(Career && Career->IsTransientCareer(),TEXT("Preview requires isolated profile"))) return;
        auto CaptureMilestone=[&](int32 Id,bool Details)
        {
            if(!Check(Deck.bOpen && !Deck.bTravel && Deck.Page==P::Maps && Deck.PreviewLocked==Id &&
                Deck.bBriefing==Details && Deck.Destination==1 && !Career->SoloUnlocked(Id),
                TEXT("Locked boss preview cannot start mission"))) return;
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir()/FString::Printf(
                TEXT("Colossus-%d-%d.png"),Id,int32(Details)),false,false);
        };
        switch(MenuFrame)
        {
        case 8: Click(A::CrewOpen,0); break;
        case 12: Click(A::Maps); break;
        case 15: case 17: case 19: case 34: case 36: case 38: Click(A::Browse,1); break;
        case 22: CaptureMilestone(10,false); break;
        case 25: case 31: case 45: Click(A::Briefing); break;
        case 28: CaptureMilestone(10,true); break;
        case 40: Click(A::Map,20); break;
        case 43: CaptureMilestone(20,false); break;
        case 49: CaptureMilestone(20,true); break;
        case 53:
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_COLOSSUS_MENU PASS previews=4 locked=2"));
            FPlatformMisc::RequestExit(false);
            break;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierModesPreview")))
    {
        MenuHold=0;
        if(!Check(Career && Career->IsTransientCareer(),TEXT("preview requires isolated QA profile"))) return;
        auto Capture=[&](P Expected,const TCHAR* Caption)
        {
            if(!Check(Deck.bOpen && !Deck.bTravel && Deck.Page==Expected && !Deck.Targets.IsEmpty(),Caption)) return;
            FScreenshotRequest::RequestScreenshot(FPaths::ScreenShotDir()/FString::Printf(TEXT("Frontier-%s.png"),Caption),false,false);
        };
        switch(MenuFrame)
        {
        case 8: Capture(P::Home,TEXT("Menu")); break;
        case 11: Click(A::CrewPvP); break;
        case 16: Capture(P::Versus,TEXT("PvP")); break;
        case 19: Click(A::Home); break;
        case 21: Click(A::CrewOpen,0); break;
        case 26: Capture(P::PvE,TEXT("PvE")); break;
        case 29: Click(A::Maps); break;
        case 34: Capture(P::Maps,TEXT("Start")); break;
        case 37:
        {
            FrontierPersonalLoot::FExtraction Entry;
            Entry.Players=1; Entry.Role=Deck.Role; Entry.Map=1; Entry.bEligible=true;
            const FFrontierSoloRun Sample{42,1,14560.,302.7};
            Entry.Match=FGuid::NewGuid().ToString();
            Check(Career->Settle(Career->OwnerId(),Entry,{0},true,&Sample)==FrontierPersonalLoot::EClaim::Granted,TEXT("sample run"));
            break;
        }
        case 42: Capture(P::Maps,TEXT("Kampania")); break;
        case 45: Click(A::Briefing); break;
        case 50: Capture(P::Maps,TEXT("Odprawa")); break;
        case 53: Click(A::Home); break;
        case 55: Click(A::Home); break;
        case 57: Click(A::TeamMaps); break;
        case 61: Capture(P::Maps,TEXT("Kooperacja")); break;
        case 63: case 65: case 67: case 69: case 71: case 73: Click(A::Browse,1); break;
        case 77: Capture(P::Maps,TEXT("Finisz")); break;
        case 79: Click(A::Home); break;
        case 81: Click(A::Survival); break;
        case 85: Capture(P::Endless,TEXT("Survival")); break;
        case 89:
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_MODE_PREVIEW PASS"));
            MenuFrame=-1;
            FPlatformMisc::RequestExit(false);
            break;
        default: break;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierDeckTracks")))
    {
        // Exercise the real targets on the previous rendered frame in an isolated profile.
        if(MenuFrame==4)
        {
            const auto At=[&](double X,double Y,A Action)
            {
                const int32 Hit=Deck.Hit({X,Y});
                return Deck.Targets.IsValidIndex(Hit) && Deck.Targets[Hit].Action==Action;
            };
            if(!Check(At(650,132,A::Classes) && At(650,638,A::Start) && At(1076,186,A::CrewPvP)
                && At(1299,456,A::CrewOpen) && At(1189,561,A::CrewOpen) && At(1188,646,A::Range)
                && At(463,42,A::Track) && At(837,42,A::Track),TEXT("home layout hit tests"))) return;
            Deck.MatchArtwork=0;
        }
        if(MenuFrame==8) Shot(P::Home,TEXT("home1"));
        if(MenuFrame==10) Deck.MatchArtwork=1;
        if(MenuFrame==14) Shot(P::Home,TEXT("home2"));
        if(MenuFrame==16) Deck.MatchArtwork=2;
        if(MenuFrame==20) Shot(P::Home,TEXT("home3"));
        if(MenuFrame>=22 && MenuFrame<=58 && (MenuFrame-22)%4==0)
        {
            const int32 Before=Preferences->MusicTrack;
            Click(A::Track,1);
            if(!Check(Preferences->MusicTrack==FrontierPlaylist::Step(Before,1) && !Deck.bSaveError &&
                Deck.Page==P::Home,TEXT("next local track"))) return;
        }
        if(MenuFrame==60) Click(A::Track,-1);
        if(MenuFrame==62 && Check(Preferences->MusicTrack==9,TEXT("previous wrap"))) Click(A::Options);
        if(MenuFrame==64) Click(A::Track,1);
        if(MenuFrame==66 && Check(Preferences->MusicTrack==0,TEXT("options track wrap"))) Click(A::Language);
        if(MenuFrame==68) Click(A::Home);
        if(MenuFrame==74) Shot(P::Home,TEXT("homeEN"));
        if(MenuFrame==76) Click(A::CrewPvP);
        if(MenuFrame==77) Click(A::Format,3);
        if(MenuFrame==78)
        {
            if(!Check(Lobby.FromPvP && Deck.Page==P::Coop && !Deck.bTravel,TEXT("PvP destination"))) return;
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
            if(!GIsEditor && !FrontierMobile::Enabled())
            {
                if(!Check(Lobby.Mode==ECrewUI::Network && LinkFormat==6,TEXT("3v3 selected"))) return;
                Click(A::CrewSize,10);
                CoopAction(A::CrewSize,2);
                if(!Check(LinkFormat==10,TEXT("PvP format filter"))) return;
            }
            else
#endif
            if(!Check(Lobby.Mode==ECrewUI::Loot,TEXT("offline PvP preview"))) return;
        }
#if PLATFORM_WINDOWS && !UE_BUILD_SHIPPING
        if(MenuFrame==79 && !GIsEditor && !FrontierMobile::Enabled())
        {
            Click(A::CrewSize,FrontierLocal::Duel);
            if(!Check(LinkFormat==FrontierLocal::Duel && FrontierLocal::Players(LinkFormat)==2 &&
                FrontierLocal::Versus(LinkFormat) && !FrontierLocal::Versus(2),TEXT("Duel is a distinct match type"))) return;
        }
#endif
        if(MenuFrame==80) Shot(P::Coop,TEXT("pvp"));
        if(MenuFrame==82) Click(A::CrewBack);
        if(MenuFrame==84 && Check(Deck.Page==P::Versus,TEXT("PvP back"))) Click(A::Home);
        if(MenuFrame==85) Click(A::CrewOpen,0);
        if(MenuFrame==88) Click(A::TeamMaps);
        if(MenuFrame==91) Click(A::Start);
        if(MenuFrame==94 && Check(!Lobby.FromPvP && Lobby.Mode==ECrewUI::Board,TEXT("PvE board")))
            Shot(P::Coop,TEXT("pve"));
        if(MenuFrame==96) Click(A::CrewBack);
        if(MenuFrame==98) Click(A::Home);
        if(MenuFrame==100) Click(A::Home);
        if(MenuFrame==102 && Check(Deck.Page==P::Home && Preferences->bEnglish &&
            !Deck.bTravel && !Deck.bSaveError,TEXT("home restored")))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_DECK_TRACKS PASS cards=9 modes=2 tracks=10"));
            MenuFrame=-1;
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierShowSuits")))
    {
        static const TCHAR* Names[]={TEXT("Pathfinder"),TEXT("Vanguard"),TEXT("Lifeline"),TEXT("Relay"),TEXT("Bulwark"),TEXT("Breacher")};
        if(MenuFrame==3) Click(A::Classes);
        if(MenuFrame>=5 && MenuFrame<59)
        {
            const int32 SuitIndex=(MenuFrame-5)/9;
            switch((MenuFrame-5)%9)
            {
            case 0: Click(A::Role,SuitIndex); MenuHold=26; break;
            case 1: if(Check(Deck.Role==SuitIndex && !Deck.bSuitZoom,TEXT("suit selection"))) Shot(P::Classes,Names[SuitIndex]); break;
            case 2: Click(A::SuitZoom); MenuHold=20; break;
            case 3: if(Check(Deck.Role==SuitIndex && Deck.bSuitZoom,TEXT("suit detail"))) Shot(P::Classes,*(FString(Names[SuitIndex])+TEXT("Detail"))); break;
            case 4: Click(A::SuitZoom); break;
            case 5: Click(A::Dossier,0); MenuHold=4; break;
            case 6: if(Check(Deck.bDossier,TEXT("class illustration"))) Shot(P::Classes,*(FString(Names[SuitIndex])+TEXT("Art"))); break;
            case 7: Click(A::Dossier,0); break;
            }
        }
        if(MenuFrame==60)
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_SUIT_QA PASS"));
            MenuFrame=-1;
        }
        return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("FrontierPowerQA")))
    {
        // This scenario runs in real time. Read the engine limits back after
        // each transition instead of testing only the labels or constants.
        auto Limits=[&](int32 Mode,int32 Cap)
        {
            const float Fraction=100.f*FLegacyScreenPercentageDriver::GetCVarResolutionFraction();
            const int32 Target=FrontierMobile::RenderPercent(2,Mode);
            return Check(GEngine && Preferences->FrameRate==60 && Preferences->Quality==2 &&
                Preferences->BatteryMode==Mode && FMath::IsNearlyEqual(GEngine->GetMaxFPS(),float(Cap),.05f)
                && FMath::IsNearlyEqual(Fraction,float(Target),.1f),TEXT("battery mode cap or resolution"));
        };
        if(MenuFrame==3) Click(A::Options);
        if(MenuFrame==5)
        {
            Click(A::Quality,2);
            if(!Limits(1,60))return;
            if(FrontierMobile::Enabled())
            {
                // Allow the startup grace, five measurement windows and their cooldowns.
                for(int32 I=0;I<8*34;++I)TrackFrameTime(1./34.,60);
                const int32 Floor=FrontierMobile::ScaleFloor(74);
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_RENDER_QA requested=%d actual=%.1f expected=%d"),
                    SceneScale.Current,100.f*FLegacyScreenPercentageDriver::GetCVarResolutionFraction(),Floor);
                if(!Check(SceneScale.Current==Floor &&
                    FMath::IsNearlyEqual(100.f*FLegacyScreenPercentageDriver::GetCVarResolutionFraction(),float(Floor),.1f),
                    TEXT("3D scale under load")))return;
                Click(A::Adaptive);
                if(!Check(!Preferences->bAdaptiveResolution,TEXT("lock 3D scale")) || !Limits(1,60))return;
                Click(A::Adaptive);
                for(int32 I=0;I<130;++I)TrackFrameTime(1./38.,60);
                const int32 Low=SceneScale.Current;
                for(int32 I=0;I<2900;++I)TrackFrameTime(1./60.,60);
                if(!Check(Preferences->bAdaptiveResolution && Low<74 && SceneScale.Current==74,
                    TEXT("automatic recovery")) || !Limits(1,60))return;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_RENDER_QA PASS floor=%d recovery=%d -> %d"),Floor,Low,SceneScale.Current);
            }
            Click(A::Battery);
            if(!Limits(2,30))return;
        }
        if(MenuFrame==6)
        {
            if(!bDeckLimited){--MenuFrame;return;}
            if(!Limits(2,20))return;
            PaceDeck(true);
            if(!Limits(2,30))return;
            Click(A::Battery);
            if(!Limits(0,60))return;
        }
        if(MenuFrame==7) Click(A::Battery);
        if(MenuFrame==8)
        {
            if(FrontierMobile::Enabled() && !bDeckLimited){--MenuFrame;return;}
            if(!Limits(1,FrontierMobile::Enabled()?30:60))return;
            PaceDeck(true);
            if(!Limits(1,60))return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_POWER_QA PASS mobile=%d"),FrontierMobile::Enabled());
            MenuFrame=-1;
            FPlatformMisc::RequestExit(false);
        }
        return;
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("ArmoryProbe")))
    {
        // Optional isolated capture run. The normal deck test still yields the
        // normal set of captures in order, including all six operators.
        auto CaptureWeapon=[&](int32 Kind,int32 Grade,bool Catalog)
        {
            if (!Check(Deck.Page==P::Inspection && Deck.Inspector && Deck.Inspector->Ready(),TEXT("weapon capture"))) return;
            const auto& Inspector=*Deck.Inspector;
            const auto& Model=Inspector.Entries[Inspector.Index];
            if (!Check((Kind<0 || Model.Kind==Kind) && Inspector.Grade==Grade && Inspector.bCatalog==Catalog,TEXT("model or grade"))) return;
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_INSPECTION_SHOT model=%s kind=%d grade=%d zoom=%.2f yaw=%.1f catalog=%d"),
                *Model.Id,Model.Kind,Inspector.Grade,Inspector.Zoom,Inspector.Yaw,Catalog);
            FScreenshotRequest::RequestScreenshot(false);
        };
        if (MenuFrame==3) Click(A::Weapons);
        if (MenuFrame==5) Click(A::InspectWeapon);
        if (MenuFrame==7) Check(Deck.Inspector && Deck.Inspector->Entries.Num()==UE_ARRAY_COUNT(FrontierArsenal::Designs),TEXT("complete arsenal"));
        if (MenuFrame>=8 && MenuFrame<62)
        {
            const int32 Kind=(MenuFrame-8)/6;
            const int32 Grades[]={1,3,4,0,2,5,4,3,5};
            switch ((MenuFrame-8)%6)
            {
                case 0: Click(A::InspectKind,Kind); break;
                case 1: Click(A::InspectGrade,Grades[Kind]); break;
                case 5: CaptureWeapon(Kind,Grades[Kind],true); break;
                default: break;
            }
        }
        if (MenuFrame==62) Click(A::InspectStep,1);
        if (MenuFrame==63) Click(A::InspectZoom,1);
        if (MenuFrame>=64 && MenuFrame<=68) Click(A::InspectOrbit,30);
        if (MenuFrame==70)
        {
            if (Check(Deck.Inspector && Deck.Inspector->Zoom>1 && Deck.Inspector->Yaw>160,TEXT("weapon orbit and zoom")))
                CaptureWeapon(8,5,true);
        }
        if (MenuFrame==71) Click(A::InspectReset);
        if (MenuFrame==72) Click(A::Home);
        if (MenuFrame==73 && Check(!Deck.Inspector && Deck.Page==P::Weapons,TEXT("armory closed"))) Click(A::Stash);
        if (MenuFrame==75) Click(A::InspectWeapon);
        if (MenuFrame==76) DeckAction(A::InspectGrade,5);
        if (MenuFrame==79) CaptureWeapon(-1,0,false);
        if (MenuFrame==80) Click(A::Home);
        if (MenuFrame==82 && Check(!Deck.Inspector && Deck.Page==P::Stash,TEXT("back to inventory")))
        {
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_INSPECTION PASS"));
            MenuFrame=-1;
        }
        return;
    }
    switch (MenuFrame)
    {
    case 3: Click(A::Base); break;
    case 4: Shot(P::Base,TEXT("base")); break;
    case 5: Click(A::BaseTab,1); break;
    case 6: Click(A::BaseRole,5); break;
    case 7:
        if(Check(Deck.BaseRole==5,TEXT("Breacher research available"))) Shot(P::Base,TEXT("research"));
        break;
    case 8: Click(A::BaseTab,2); break;
    case 9: Click(A::Home); break;
    case 10: Click(A::Range); break;
    case 20: Shot(P::Home,TEXT("range")); break;
    case 22: Check(Range.VerifyBench(*this),TEXT("firing range")); break;
    case 23: Click(A::Storage); break;
    case 24: Click(A::Home); break;
    case 25: Shot(P::Home, TEXT("home")); break;
    case 27: Click(A::Quit); break;
    case 29:
        if (Check(Deck.Page == P::Exit, TEXT("confirm quit"))) Click(A::Home);
        break;
    case 31: Click(A::Profile); break;
    case 34: Click(A::Portraits); break;
    case 37: Click(A::Face, 8); break;
    case 43:
        if (Check(Preferences->Portrait == 8, TEXT("portrait"))) Shot(P::Profile, TEXT("profile"));
        break;
    case 44: Click(A::Builds); break;
    case 45: Click(A::BuildRequest,1); break;
    case 46: Click(A::BuildConfirm); break;
    case 47: if (Check(Deck.BuildStatus==1 && !Deck.BuildOp,TEXT("save build"))) Shot(P::Builds,TEXT("builds")); break;
    case 48: Click(A::Home); break;
    case 49: Click(A::Home); break;
    case 50: Click(A::Guide); break;
    case 51: Shot(P::Guide,TEXT("species")); break;
    case 52: Click(A::Entry,26); break;
    case 53: Shot(P::Guide,TEXT("regent")); break;
    case 54: Click(A::Home); break;
    case 55: Click(A::Classes); break;
    case 56: Click(A::Role, 0); break;
    case 57: Shot(P::Classes, TEXT("recon")); break;
    case 58: Click(A::Role, 1); break;
    case 59: Shot(P::Classes, TEXT("assault")); break;
    case 60: Click(A::Role, 2); break;
    case 61: Shot(P::Classes, TEXT("medic")); break;
    case 62: Click(A::Role, 3); break;
    case 63: Click(A::SuitZoom); break;
    case 64:
        if(Check(Deck.Role==3 && Deck.bSuitZoom,TEXT("original suit close-up"))) Shot(P::Classes,TEXT("technicianDetail"));
        break;
    case 65: Click(A::SuitZoom); break;
    case 67:
        if (Check(Deck.Role == 3 && !Deck.bSuitZoom, TEXT("pilot selection"))) Shot(P::Classes, TEXT("classes"));
        break;
    case 68:
        Click(A::Role,5);
        // Let asynchronous character mips settle before taking the portrait.
        // Only the test driver waits. The HUD and streaming manager keep ticking.
        MenuHold=45;
        break;
    case 69:
        if(Check(Deck.Role==5 && Campaign.Classes.IsValidIndex(Deck.Role) && !Deck.bDossier,TEXT("Breacher model")))
            Shot(P::Classes,TEXT("breacher"));
        break;
    case 70:
        Preferences->bEnglish=true;
        Click(A::Dossier,0);
        break;
    case 71:
        if(Check(Deck.Role==5 && Deck.bDossier,TEXT("Breacher class portrait"))) Shot(P::Classes,TEXT("breacherEN"));
        break;
    case 72:
        Preferences->bEnglish=false;
        Click(A::Dossier,0);
        break;
    case 73: Click(A::SuitZoom); break;
    case 74:
        if(Check(Deck.Role==5 && Deck.bSuitZoom && !Deck.bDossier,TEXT("Breacher detail camera")))
            Shot(P::Classes,TEXT("breacherDetail"));
        break;
    case 75: Click(A::Role,3); break;
    case 77:
        if(Check(!Deck.bSuitZoom && Deck.Role==3,TEXT("class change resets detail camera"))) Click(A::Apply);
        break;
    case 79:
        if (Check(Preferences->Role == 3, TEXT("apply pilot"))) Click(A::Weapons);
        break;
    case 85: Shot(P::Weapons, TEXT("weapons")); break;
    case 86: Click(A::InspectWeapon); break;
    case 87: Click(A::InspectKind,6); break;
    case 88: Click(A::InspectGrade,4); break;
    case 89: Check(Deck.Inspector && Deck.Inspector->Ready() && Deck.Inspector->Grade==4,TEXT("3D catalog")); break;
    case 90: Click(A::Home); break;
    case 91: Click(A::Home); break;
    case 92: Click(A::Stash); break;
    case 93: Click(A::Bench); break;
    case 94: Shot(P::Bench,TEXT("workshop")); break;
    case 95: Click(A::Home); break;
    case 96: Click(A::Home); break;
    case 97:
        if(Check(Career->CompletePriorForTests(),TEXT("isolated migrated profile"))) Click(A::CrewOpen,0);
        break;
    case 98: Click(A::Maps); break;
    case 99: case 101: case 103: case 105: Click(A::Browse,1); break;
    case 109:
        Check(!Deck.Playable(16),TEXT("retired mission is not selectable"));
        Click(A::Map,15);
        break;
    case 115:
        if (Check(Deck.Destination == 15, TEXT("final mission selection"))) Shot(P::Maps, TEXT("map15"));
        break;
    case 116: Click(A::Briefing); break;
    case 118:
        if (Check(Deck.Destination==15 && Deck.bBriefing,TEXT("briefing"))) Shot(P::Maps,TEXT("briefing"));
        break;
    case 119: Click(A::Briefing); break;
    case 121: case 123: case 125: case 127: Click(A::Browse,-1); break;
    case 133: Click(A::Map, 2); break;
    case 139:
        if (Check(Deck.Destination == 2 && Deck.Playable(Deck.Destination), TEXT("Khepri available")))
            Shot(P::Maps, TEXT("map2"));
        break;
    case 141: Click(A::Home); break;
    case 142:
        if (Check(Deck.bOpen && !Deck.bTravel && Deck.Page==P::PvE && Preferences->Map==1,
                  TEXT("preview does not change solo mission"))) Click(A::Maps);
        break;
    case 143: case 145: case 147: case 149: Click(A::Browse,1); break;
    case 151: Click(A::Map,15); break;
    case 157: Click(A::Home); break;
    case 160: Click(A::Home); break;
    case 163:
        if (Check(Preferences->Map == 1 && Deck.Page == P::Home, TEXT("campaign return"))) Click(A::Options);
        break;
    case 164: Click(A::Quality,1); break;
    case 165: Click(A::Music,-2); Click(A::Dialogue,-1); break;
    case 166: Click(A::Effects,-1); Click(A::CrewReplies); break;
    case 167:
        Check(Preferences->Quality==1 && Preferences->MusicLevel==40 && Preferences->EffectsLevel==95 &&
            Preferences->DialogueLevel==80 && !Preferences->bCrewReplies,
            TEXT("independent volumes and quality"));
        Click(A::CrewReplies);
        for(int32 Priority=1;Priority<=4;++Priority)
        {
            Click(A::AimPriority);
            Check(Preferences->AimPriority==Priority%4,TEXT("priority cycle"));
        }
        Click(A::Quality,2); break;
    case 168:
        if(!Check(Preferences->BatteryMode==1,TEXT("default auto energy")))break;
        Click(A::Battery);
        if(!Check(Preferences->BatteryMode==2 && Preferences->FrameRate==60,TEXT("saver preserves preference")))break;
        if (Check(Preferences->bAutoAim && Preferences->PilotVoice==0 &&
                  Preferences->StickLSize==1.5f && Preferences->StickRSize==1.f,TEXT("new defaults")))
            Click(A::PilotVoice,1);
        break;
    case 169:
        if (FParse::Param(FCommandLine::Get(),TEXT("FrontierVoiceTest")))
        {
            if (!Check(!PilotSubtitle.IsEmpty(),TEXT("voice preview from class button"))) break;
            Click(A::VoiceSample);
            if (!Check(!PilotSubtitle.IsEmpty(),TEXT("voice replay"))) break;
        }
        if (Check(Preferences->PilotVoice==1,TEXT("select Atlas"))) Shot(P::Options, TEXT("options"));
        break;
    case 170: Click(A::Battery); Click(A::Language); break;
    case 171:
        if(!Check(Preferences->BatteryMode==0 && Preferences->Quality==2,TEXT("saver off")))break;
        Click(A::Battery); Click(A::Mute); break;
    case 172: Click(A::Rate); Click(A::Controls); break;
    case 173:
        Click(A::Swap);
        if(!Check(Preferences->TopCameraCm==1200.f,TEXT("initial camera height"))) break;
        Click(A::Altitude,-1);
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_ALTITUDE actual=%.2f"),Preferences->TopCameraCm);
        if(!Check(Preferences->TopCameraCm==1175.f,TEXT("camera height decrement"))) break;
        Click(A::Altitude,-2);
        if(!Check(Preferences->TopCameraCm==1200.f,TEXT("camera height increment"))) break;
        Click(A::Options); break;
    case 174:
        if (FParse::Param(FCommandLine::Get(),TEXT("FrontierVoiceTest")) &&
            !Check(PilotSubtitle.IsEmpty(),TEXT("stop preview on language change"))) break;
        if (Check(Preferences->bEnglish && Preferences->bMuted && bSwap && Preferences->FrameRate == 30 && Preferences->BatteryMode==1,
            TEXT("settings toggles"))) Shot(P::Options, TEXT("english"));
        break;
    case 175: Click(A::AimMode,1); break;
    case 176:
        if (Check(!Preferences->bAutoAim,TEXT("manual Pro"))) Click(A::Sticks);
        break;
    case 177: Shot(P::Sticks,TEXT("sticks")); break;
    case 178:
    {
        const FrontierTouch::FStickPanel Panel{1920.f,1.f};
        auto Touch=[&](const FBox2D& Rect)
        {
            StickEditor.Input(1920,1080,Rect.GetCenter(),true,true);
            StickEditor.Input(1920,1080,Rect.GetCenter(),false,false);
        };
        Touch(Panel.Profile(1));
        if(!Check(StickEditor.ActiveProfile==1 && Preferences->ActiveHudProfile==0,TEXT("profile B draft")))break;
        Touch(Panel.Tab(1));
        for(int32 N=0;N<3;++N)Touch(Panel.Select(true));
        for(int32 N=0;N<5;++N)Touch(Panel.SizeStep(true));
        if(!Check(StickEditor.Selected==3 && StickEditor.Value(3)==125 && Preferences->HudSizes.IsEmpty(),
            TEXT("resize only dodge in draft")))break;
        Shot(P::Sticks,TEXT("stickSize"));
        break;
    }
    case 179: StickEditor.Page=2; Shot(P::Sticks,TEXT("sensitivity")); break;
    case 180: StickEditor.Page=3; Shot(P::Sticks,TEXT("opacity")); break;
    case 181: StickEditor.Apply(Preferences); SaveChoices(); DeckAction(A::Options); break;
    case 182: Click(A::Controls); break;
    case 183: Shot(P::Controls, TEXT("controls")); break;
    case 184: Click(A::Options); break;
    case 185: Click(A::AimMode,0); DeckAction(A::Dialogue,0); break;
    case 186:
        if (Check(Preferences->bAutoAim,TEXT("restore automatic fire"))) Click(A::PilotVoice,2);
        break;
    case 187:
        if (FParse::Param(FCommandLine::Get(),TEXT("FrontierVoiceTest")))
        {
            if (!Check(PilotSubtitle.IsEmpty(),TEXT("zero dialogue blocks preview"))) break;
            DeckAction(A::Dialogue,80);
            Click(A::PilotVoice,2);
            if (!Check(!PilotSubtitle.IsEmpty() && Preferences->bMuted,TEXT("English preview with muted effects"))) break;
            // Drive the real channel and asynchronous bank read. Advance the
            // conversation clock in this test only, without blocking live play.
            for(int32 Id=0;Id<Campaign.Classes.Num();++Id)
            {
                FrontierPilotVoice::FPlayback Test;
                Test.Director.Random.Initialize(128);
                FString Caption;
                const bool English=(Id&1)!=0;
                Test.Play(this,Id,English,0,2,.8f,false,Caption);
                if(!Check(!Caption.IsEmpty() && Test.Channel.IsValid(),TEXT("crew caller")))break;
                Test.RespondLater(false,2);
                if(!Check(!Test.Loading.IsValid(),TEXT("crew disabled")))break;
                for(int32 Retry=0;Retry<8 && !Test.Loading.IsValid();++Retry)Test.RespondLater(true,2);
                const auto Expected=Test.Exchange.Next;
                if(!Check(Expected.Valid() && Test.Loading.IsValid() &&
                    Test.Loading.WaitFor(FTimespan::FromSeconds(3)),TEXT("crew async bank")))break;
                const float Delay=Test.Exchange.Wait+.01f;
                Test.Update(Delay,false,true,Id,English,0,.8f,Caption);
                Test.UpdateReply(this,Delay,true,Id,0,English,.8f,Caption);
                if(!Check(Test.ReplyRole==Expected.Role && Test.ReplyRole!=Id && Test.Channel.IsValid() &&
                    Test.Channel->IsPlaying() && !Caption.IsEmpty(),TEXT("crew response did not start")))break;
                Test.UpdateReply(this,.01f,false,Id,0,English,.8f,Caption);
                if(!Check(!Test.Channel.IsValid() && Caption.IsEmpty(),TEXT("interrupt crew reply")))break;
                UE_LOG(LogTemp,Display,TEXT("FRONTIER_CREW_AUDIO PASS caller=%d partner=%d"),Id,Expected.Role);
            }
            Click(A::Mute);
            UE_LOG(LogTemp,Display,TEXT("FRONTIER_PILOT_AUDIO PASS"));
        }
        else DeckAction(A::Dialogue,80);
        if (Check(Preferences->PilotVoice==2,TEXT("select Echo"))) Click(A::Home);
        break;
    case 188: Click(A::Stash); break;
    case 189: Shot(P::Stash,TEXT("stash")); break;
    case 190:
    {
        // Trial profiles now contain prior campaign drops. Select a different
        // visible row, since the initial weapon can be several pages back.
        const int32 At=Deck.ItemOrder.IndexOfByKey(Deck.Item);
        if (!Check(At>=0 && Deck.ItemOrder.Num()>1,TEXT("stash has no selection"))) break;
        const int32 Next=At%5==4 || At+1==Deck.ItemOrder.Num()?At-1:At+1;
        const int32 Item=Deck.ItemOrder[Next];
        Click(A::PickItem,Item);
        Check(Deck.Item==Item,TEXT("stash selection unchanged"));
        break;
    }
    case 191: Click(A::Home); break;
    case 193: Click(A::Start); break;
    case 194: Click(A::Maps); break;
    case 195: case 196: case 197: case 198: Click(A::Browse,1); break;
    case 199: Click(A::Map,15); break;
    case 200:
        if (Check(Deck.Destination == 15, TEXT("wrong departure"))) Click(A::Start);
        break;
    case 210:
        // Only the isolated in-memory menu test. Show actual stock from the
        // award path in the combat captures, including the two separate stacks.
        if (bMenuProbe)
        {
            for(int32 N=0;N<128 && (!Career->Kits(1) || !Career->Kits(2));++N)
                if(!Check(Career->RecordEvacuation(RoleIndex,0,0,Shared->MapId),TEXT("first aid payout")))return;
            if(!Check(Career->Kits(0) && Career->Kits(1) && Career->Kits(2),TEXT("first aid stocks")))return;
        }
        if (Check(RoleIndex == 3 && !Deck.bPaused && GetCharacterMovement()->IsComponentTickEnabled(),
            TEXT("launch"))) Shot(P::Home, TEXT("game"), false);
        break;
    case 211:
        RadioTime=4.2f;
        RadioEvent=FrontierStory::FieldReport;
        RadioHeard|=1<<RadioEvent;
        SpeakRadioLine();
        Shot(P::Home,TEXT("transmission"),false);
        break;
    case 215: RadioTime=.001f; break;
    case 217:
        if(Check(RadioEvent==FrontierStory::FieldResponse && RadioTime>0,TEXT("objective response")))
            Shot(P::Home,TEXT("response"),false);
        break;
    case 219:
        Deck.bPaused = true;
        Deck.Role = RoleIndex;
        Deck.Destination = 15;
        SetDeckOpen(true);
        break;
    case 221: Click(A::Options); break;
    case 222: Click(A::Account,0); break;
    case 223: Click(A::Account,1); break;
    case 224: Click(A::Read,1); break;
    case 225: Click(A::Remove); break;
    case 226:
        if (Check(Deck.bDelete && Preferences->Unread()==1,TEXT("mail status"))) Click(A::Remove);
        break;
    case 227: Click(A::Account,3); break;
    case 228: Click(A::AccountPage,1); break;
    case 229: if (Check(Deck.UpdatePage==1,TEXT("older updates"))) Shot(P::Account,TEXT("updates")); break;
    case 230: Click(A::Options); break;
    case 231: Click(A::Sticks); break;
    case 232:
        if (Check(Deck.bPaused && Deck.Page==P::Sticks && StickEditor.Draft.ButtonSize[1]==125 &&
                  Preferences->ActiveHudProfile==1 && StickEditor.ActiveProfile==1 &&
                  !GetCharacterMovement()->IsComponentTickEnabled(),
                  TEXT("layout editor during pause"))) DeckAction(A::Options);
        break;
    case 233: Click(A::Home); break;
    case 234:
        if (Check(!GetCharacterMovement()->IsComponentTickEnabled(), TEXT("movement on pause")))
            Shot(P::Home, TEXT("pause"));
        break;
    case 244: Click(A::Resume); break;
    case 257: Shot(P::Home, TEXT("resume"), false); break;
    case 258:
    {
        const auto Fwd=GetActorForwardVector(),Right=GetActorRightVector();
        const auto Origin=Feet()+FVector(0,0,100);
        Shared->WorldFx.ArmorHit(*this,Origin+Right*660.+Fwd*460.,16.f);
        Shared->WorldFx.Explosion(*this,Origin+Fwd*415.-Right*175.,215.f,false);
        Shared->WorldFx.Contact(*this,Origin+Fwd*380.+Right*175.,Fwd,Feet().Z,20,0,false,false);
        break;
    }
    case 261: Shot(P::Home,TEXT("combatFx"),false);break;
    case 263:
    {
        // Visual fixtures only, using the existing three first models. Never write a payout.
        if(!Check(Career->GetItems().Num()>=3 && !Shared->bCleared,TEXT("reward fixtures")))break;
        TArray<FFrontierItem> Sample;
        for(int32 I=0;I<3;++I)
        {
            auto& Item=Sample.Add_GetRef(Career->GetItems()[I]);
            Item.Grade=I+1;
            Item.bPending=true;
        }
        Shared->bCleared=bChest=true;
        OutcomeFirst=0;
        OutcomeAge=2.f;
        SumXP=1750; SumCredits=2360; SumMats=14; SumPremium=3; SumSmall=5; SumLarge=2;
        Shared->Debrief.ActiveSeconds=486.3; Shared->Debrief.Shots=1249; Shared->Debrief.Enemies=64;
        Shared->Debrief.bSide=true;
        Shared->Debrief.Snapshot(Sample,0);
        Preferences->bEnglish=false;
        Shot(P::Home,TEXT("debriefPL"),false);
        break;
    }
    case 265:
        Preferences->bEnglish=true;
        Shared->Debrief.bSide=false;
        Shared->Debrief.Gear.Reset();
        Shot(P::Home,TEXT("debriefEmpty"),false);
        break;
    case 267:
        bChest=false;
        OutcomeFirst=INDEX_NONE;
        Shot(P::Home,TEXT("debriefError"),false);
        break;
    case 269:
        Shared->bCleared=false;
        Shared->Debrief=FFrontierDebrief{};
        SumXP=SumCredits=SumMats=SumPremium=SumSmall=SumLarge=0;
        OutcomeAge=0.f;
        break;
    case 270:
        if (Check(!Deck.bOpen && !Deck.bTravel && RoleIndex == 3 && GetCharacterMovement()->IsComponentTickEnabled(),
            TEXT("resume failed"))) SetDeckOpen(true);
        break;
    case 271: Preferences->bEnglish=false; Click(A::Profile); break;
    case 272: Click(A::Role,5); break;
    case 273: Click(A::Details,2); break;
    case 274: Click(A::Dossier); break;
    case 275:
        if(Check(Deck.Role==5 && Preferences->Role==5 && Deck.ProfileTab==2 && Deck.bDossier,
            TEXT("Breacher portrait and talents"))) Shot(P::Profile,TEXT("breacherTalents"));
        break;
    case 276: Click(A::Stash); break;
    case 277:
        if(Check(Deck.Role==5 && Deck.ItemOrder.Contains(Career->EquippedAt(5,0)),TEXT("Breacher equipped shotgun")))
            Shot(P::Stash,TEXT("breacherGear"));
        break;
    case 278:
        Range.Start(*this);
        if (Check(Range.VerifyBench(*this),TEXT("Breacher range, payload and reload"))) Click(A::Role,3);
        break;
    case 279: Click(A::Home); break;
    case 280: Click(A::Home); break;
    case 281:
        if(Check(Deck.Role==3 && Preferences->Role==3,TEXT("restore test pilot"))) Click(A::CrewOpen,0);
        break;
    case 282: Click(A::Maps); break;
    case 283: case 284: case 285: case 286: Click(A::Browse,-1); break;
    case 288: Click(A::Map,1); break;
    case 300:
        if (Check(Deck.Destination == 1 && Deck.Page == P::Maps, TEXT("select ship"))) Click(A::Start);
        break;
    case 307: Check(false, TEXT("ship did not load")); break;
    default: break;
    }
}
#endif
