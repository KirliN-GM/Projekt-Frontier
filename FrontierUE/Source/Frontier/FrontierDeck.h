#pragma once
#include "CoreMinimal.h"
#include "FrontierBaseRules.h"
#include "FrontierMissions.h"

namespace FrontierDeck
{
    struct FInspection;
    struct FAres;
    enum class EPage : uint8 { Home, Classes, Maps, Weapons, Options, Profile, Controls, Leave, Exit, Stash, Import, Account, Base, Bench, Guide, Storage, Builds, Inspection, Sticks, Coop, PvE, Versus, Endless };
    enum class EAction : uint8 { None, Home, Classes, Maps, Weapons, Options, Profile, Controls,
        Start, Resume, Leave, Confirm, Quit, Role, Face, Browse, Map, Apply, Language, Swap, Mute, Rate, Camera, Stash, PickItem, Equip, Import, ImportConfirm, Range, Quality, Meter, Effects, Music,
        Filter, Sort, Fit, Account, Nick, Links, Read, Remove, ConfirmRemove, AccountPage, Topic, Describe, Submit, AimMode, Rotate, Portraits, Rarity, Collection, Secondary, Favorite, GradeDown, GradeUp, Details, Talent, Slot,
        Base, BaseTab, BaseSite, BaseRole, BaseSlot, Develop, Research, RaidStart, RaidLane, RaidBoost, RaidShield, RaidRepair, RaidClaim,
        Bench, Recipe, Variant, ConfirmWork, CommitWork, Guide, Entry, GuideMap, Storage, Inbound, Outbound, Exchange,
        Builds, BuildSlot, BuildRequest, BuildConfirm, Briefing,
        InspectWeapon, InspectKind, InspectGrade, InspectStep, InspectZoom, InspectReset, InspectPan, InspectOrbit,
        Sticks, PilotVoice, VoiceSample, AimPriority, Dialogue, CrewReplies, Battery, Adaptive, Dossier, SuitZoom,
        BaseCamera, BaseOrbit, BaseService, BaseScan, BaseClose,
        CrewOpen, CrewBack, CrewBoard, CrewSeat, CrewNew, CrewLock, CrewDigit, CrewCreate, CrewJoin, CrewPin,
        CrewLeave, CrewChoose, CrewKick, CrewInvite, CrewOffer, CrewNick, CrewMap, CrewStart, CrewLoot,
        CrewNet, CrewSize, CrewChannel, CrewConnect, CrewPvP, Track, Altitude, Format, TeamMaps, Survival, Deploy, ArenaMode, Train, Requeue,
        RecycleOpen, RecycleFlag, RecycleSave, FieldKit };

    struct FTarget
    {
        EAction Action;
        int32 Index;
        FBox2D Rect;
    };

    // Coordinates for input and drawing share one letterbox transform.
    struct FLayout
    {
        float Scale;
        FVector2D Offset;
        FLayout(float W, float H)
            : Scale(FMath::Max(.01f,FMath::Min(W/1440.f,H/810.f))),
              Offset((W-1440.f*Scale)/2,(H-810.f*Scale)/2) {}
        FVector2D ToDeck(FVector2D Pos) const { return (Pos-Offset)/Scale; }
    };

    struct FDeck
    {
        EPage Page = EPage::Home;
        TArray<FTarget> Targets;
        int32 Role = 4;
        int32 Destination = FrontierMissions::Last;
        static constexpr int32 PageSize=3;
        static constexpr int32 MapPages=(FrontierMissions::Count+PageSize-1)/PageSize;
        // Previewing locked artwork must not change the mission selected for launch.
        int32 PreviewLocked=0,PreviewOrigin=0;
        int32 MapPage() const { return (FrontierMissions::Ordinal(PreviewLocked?PreviewLocked:Destination)-1)/PageSize; }
        bool bTeamMaps=false;
        int32 RivalSize=3, MapOrigin=1;
        float Swipe=0;
        int32 MatchArtwork = INDEX_NONE;
        int32 Focus = INDEX_NONE;
        int32 Item = 0;
        int32 ImportResult = 0;
        int32 Filter = 0, Sort = 0, Rarity = -1, SlotFilter = -1;
        bool bPortraits = false, bCollection = false, bFromProfile = false, bBriefing=false, bDossier=false;
        bool bSuitZoom=false;
        int32 BaseTab=0,BaseSite=0,BaseSlot=0,BaseRole=0,BaseStatus=0;
        int32 BaseScanMap=1;
        bool bSiteOpen=false,bBaseMoved=false;
        FVector2D BasePress=FVector2D::ZeroVector;
        float BaseYaw=24.f, BaseZoom=1.f, BaseLeft=0.f;
        TSharedPtr<FAres> Ares;
        FrontierBase::FRaid Raid;
        int32 Recipe=0, Variant=0, BenchStatus=0;
        int64 BenchRevision=-1;
        FString BenchSerial;
        int32 BuildSlot=0,BuildOp=0,BuildStatus=0;
        int64 BuildRevision=-1;
        bool bBuildFromStash=false;
        int32 Entry=0, GuideMap=1;
        // Card keys are UI-only. Never index the 48-entry journal or the texture atlas with them.
        static constexpr int32 BossCard(int32 Map){return Map>=17?48+Map-17:25+Map;}
        int32 Inbound=0,Outbound=0, StorageStatus=0;
        int64 StorageRevision=-1;
        int64 RecycleRevision=-1;
        int32 RecycleDraft=0;
        bool bRecycleError=false;
        TArray<int32> Shipments,SpareSlots;
        int32 ProfileTab = 0;
        float PreviewYaw = 0.f, DragX = 0.f;
        TSharedPtr<FInspection> Inspector;
        int32 CatalogGrade = 0;
        bool bFit = false;
        TArray<int32> ItemOrder;
        int32 AccountSection = 0, AccountDetail = INDEX_NONE, UpdatePage = 0;
        int32 Topic = INDEX_NONE, Feedback = 0;
        bool bDelete = false, bFromAccount = false;
        FString Report;
        EAction Drag = EAction::None;
        bool bDragTouch = false;
        int32 PointerFinger = INDEX_NONE;
        static constexpr float BarStart=814.f, BarWidth=392.f;
        static constexpr float HeightStart=316.f, HeightWidth=808.f;
        bool bEquipError = false;
        FVector2D Pointer = FVector2D(-1,-1);
        bool bOpen = false;
        bool bPaused = false;
        bool bTravel = false;
        bool bSuppressFire = false;
        bool bSaveError = false;
        bool bKeyboard = false;
    static bool Playable(int32 Id) { return FrontierMissions::Playable(Id); }
        void Go(EPage NewPage)
        {
            // A stable team composition while browsing. Pick another on the next visit.
            if (NewPage==EPage::Home && (Page!=NewPage || MatchArtwork==INDEX_NONE))
                MatchArtwork=MatchArtwork==INDEX_NONE ? FMath::RandRange(0,2) : (MatchArtwork+FMath::RandRange(1,2))%3;
            if (NewPage!=EPage::Inspection) Inspector.Reset();
            if (NewPage!=Page) RecycleRevision=-1;
            if (NewPage!=EPage::Base || BaseTab!=0) { Ares.Reset(); bSiteOpen=false; }
            if (Page!=NewPage) bDossier=bSuitZoom=false;
            if (NewPage!=EPage::Maps) PreviewLocked=0;
            Page = NewPage;
            Focus = INDEX_NONE;
            Targets.Reset();
        }
        int32 Hit(FVector2D Point) const
        {
            for (int32 I=Targets.Num()-1; I>=0; --I)
                if (Targets[I].Rect.IsInsideOrOn(Point)) return I;
            return INDEX_NONE;
        }
    };
}
