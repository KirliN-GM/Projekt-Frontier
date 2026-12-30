#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "FrontierAim.h"
#include "FrontierData.h"
#include "FrontierDuel.h"
#include "FrontierMotion.h"
#include "FrontierCommand.h"
#include "FrontierGait.h"
#include "FrontierCommander.h"
#include "FrontierDeck.h"
#include "FrontierTouch.h"
#include "FrontierRig.h"
#include "FrontierPatrol.h"
#include "FrontierField.h"
#include "FrontierRange.h"
#include "FrontierLoadoutRules.h"
#include "FrontierWorld.h"
#include "FrontierRenderBudget.h"
#include "FrontierRadio.h"
#include "FrontierDebrief.h"
#include "FrontierSession.h"
#include "FrontierMissionState.h"
#include "FrontierGame.generated.h"

class AFrontierPilot;
struct FFrontierLink;
class UFrontierMenuSave;
class UFrontierCareer;
class UTexture2D;
class UCameraComponent;
class UChildActorComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
struct FFrontierShuttle;

UCLASS()
class FRONTIER_API AFrontierMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AFrontierMode();
    bool AdmitOrder(AFrontierMemberState& Sender,AFrontierPilot& Pilot,const FFrontierCommand& Order);
    bool Resolve(AFrontierPilot& Pilot,bool Victory);
};

UCLASS()
class FRONTIER_API AFrontierHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    FVector ProjectScene(const FVector& Point) const;
    bool ProjectScene(const FVector& Point,FVector2D& Out) const;
    void DrawLinkedChest(AFrontierPilot& Pilot,float Seconds,int32 Grade,float Left,float Top,float Width);
private:
    TSharedPtr<struct FFrontierCargo> RewardCase;
    FrontierAim::FProjection SceneProjection;
    UTexture2D* ClassArt(int32 OperatorIndex);
    UPROPERTY(Transient) TObjectPtr<UTexture2D> ClassPortrait;
    int32 PortraitOwner=INDEX_NONE;
    friend struct FFrontierPatrol;
    friend struct FFrontierLink;
    friend struct FFrontierField;
    friend struct FFrontierWorld;
    UPROPERTY() TObjectPtr<UTexture2D> GuideAtlas;
    UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> RosterMaterial;
    UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> CrewMaterial;
    void DrawCrew(AFrontierPilot& Pilot,float Scale);
    void DrawResultActions(AFrontierPilot& Pilot,float Scale);
    void DrawLootCard(AFrontierPilot& Pilot,int32 PilotRole,int32 Card,float Left,float Top,float Scale);
    void LoadGuide(int32 Entry);
    int32 GuideRow = INDEX_NONE;
    UTexture2D* TouchAtlas();
    void TrimMobileDeck(const AFrontierPilot& Pilot);
    void DrawAutoTarget(const AFrontierPilot& Pilot,float Scale);
    void DrawDeck(AFrontierPilot& Pilot);
    void DrawControls(AFrontierPilot& Pilot);
    void DrawFlight(const AFrontierPilot& Pilot);
    UPROPERTY() TMap<FName,TObjectPtr<UTexture2D>> DeckArt;
    void GroundLine(const FVector& A, const FVector& B, FLinearColor Color, float Thickness = 2.f);
    void Arc(FVector Center, double Radius, double Start, double Sweep, FLinearColor Color);
};

UCLASS()
class FRONTIER_API AFrontierPilot : public ACharacter
{
    GENERATED_BODY()
public:
    AFrontierPilot();
    virtual void Tick(float Seconds) override;
    const FrontierMVP::FResult& MissionMVP() const { return Shared->Winner; }
    FString MVPName() const { return Shared->WinnerName; }
    int32 MVPRole() const { return Shared->WinnerRole; }
    bool IsCrewProxy() const { return CrewSlot>0; }
    bool HasMissionView() const { return bMissionView; }
    bool HasMissionAuthority() const;
    bool IsMissionRoleValid() const;
    bool IsWeaponReady() const;
    FFrontierCommand NextMissionCommand() const { return PilotGear->Commands.Next(); }
    bool SubmitMissionCommand(const FFrontierCommand& Order);

protected:
    virtual void BeginPlay() override;

private:
    friend class AFrontierHUD;
    friend struct FFrontierLink;
    TSharedPtr<FFrontierLink> Link;
    float CollectionDelay=0,CollectionNotice=0;
    int32 CollectionCount=0,Channel=1,LinkFormat=3;
    friend class AFrontierMode;
    friend class AFrontierMissionState;
    friend struct FFrontierHit;
    UPROPERTY(Transient) TObjectPtr<AFrontierMissionState> Shared;
    UPROPERTY(VisibleAnywhere) TObjectPtr<UFrontierPilotKit> PilotGear;
    int32 CrewSlot=0;
    int32 BoundAccount=1; // assigned once when an offline escort is spawned
    bool RegisterTeam();
    bool JoinWorld();
    int32 ActiveAccount() const;
    void CreditDamage(float BeforePool,float AfterPool,const FString& Target);
    void CreditTeam(float Points);
    void RecoverEnemies(float Seconds);
    bool SupportInRange(const FCrewSeat& Seat) const;
    void SyncEscort(int32 Slot);
    bool EscortFire(AFrontierPilot& Lead,float Seconds);
    const FFrontierClass& CrewLoadout(int32 CrewClass) const
    {
        return CrewClass==RoleIndex && PilotGear->Magazines.Second ? PilotGear->Holstered : Campaign.Classes[CrewClass];
    }
#if WITH_DEV_AUTOMATION_TESTS
    bool VerifyMissionWorld();
    void VerifyObjectState();
    void VerifyMissionResult();
    void VerifyDisengage();
#endif
    bool bMissionView=true;
    bool CanAcceptInput() const;
    bool AdmitValidatedOrder(const FFrontierCommand& Order);
    FFrontierIntent ConsumeOrder();
    bool PrepareLocalFrame(float Seconds);
    bool ReadLocalInput(APlayerController* PC,FFrontierIntent& Input);
    void ReadResult(APlayerController* PC,float Seconds);
    bool bShowCrewMaps=false;
    int32 NextDestination() const;
    void ResultTap(float X,float Y,bool Back=false);
    void SimulateMission(float Seconds,const FFrontierIntent& Input,FFrontierMotion::FStep& Step,bool Passive=false);
    void PresentMission(APlayerController& PC,float Seconds,const FFrontierMotion::FStep& Step);
    bool SubmitConsole(EFrontierConsoleAction Action,int32 Choice=INDEX_NONE);
    bool QueryConsole(int32& Id,int32& Code);
    bool ApplyConsole(EFrontierConsoleAction Action,int32 Choice);
    void CloseConsole(bool bSuccess);
    bool AdvanceConsole(float Seconds);
    bool TickConsole(APlayerController* PC,float Seconds);
    bool SubmitRetry();
    bool SendCommand(const FFrontierCommand& Order);
#if WITH_DEV_AUTOMATION_TESTS
    bool bNoLocalPlayer=false, bReplayCommands=false;
    int32 ReplayChecks=0, ReplayPanels=0;
    bool VerifyNoController();
    void ProbeCommands();
    void ProbeAuthority();
    void ProbeGunAudio();
    bool ProbeSupportAuthority();
    void DriveArena(FFrontierIntent& Input) const;
#endif
    friend struct FFrontierRig;
    friend struct FFrontierPatrol;
    friend struct FFrontierRange;
    friend struct FFrontierField;
    friend struct FFrontierWorld;
    UPROPERTY(Transient) TObjectPtr<UFrontierSession> NetworkDesk;
    FCrewDesk Lobby;
    int32 CoopSize() const { return Shared->Crew.Count; }
    int32 CoopStage() const { return Shared->Crew.Stage; }
    int32 CoopOwnerRole() const { return Shared->Crew.OwnerRole; }
    int32 CoopOwnerDeaths() const;
    TArray<int32> CoopGuestRoles() const;
    bool CanClaimCoop() const;
    FString CoopRunId() const;
    void OnCoopCheckpoint(int32 Stage,const FVector& Location);
    int32 CoopTargetSlot(const FVector& Attacker) const;
    bool CoopAllyAlive(int32 Slot) const;
    FVector CoopAllyFeet(int32 Slot) const;
    void CoopAllyDamage(int32 Slot,float RawDamage);
    bool FinishCoop();
    void SetupCoop();
    bool StartCrewMap(int32 Map,bool Rematch);
    void CoopAction(FrontierDeck::EAction Action,int32 Choice);
    void EnterCrewName();
    bool InviteByName(const FString& Nick);
    void CrewExit(bool bForfeit);
    bool CrewStep(APlayerController* PC,float Seconds);
    bool CanEndObservation() const;
    bool EndLocalObservation();
    void ObserverView(float Seconds);
    void PresentCompanion(FCrewSeat& Seat,const FVector& Previous,float Seconds,bool Fired);
    void CrewCombat(float Seconds);
    void CrewStatus(float Seconds);
    void CrewWithdraw();
#if WITH_DEV_AUTOMATION_TESTS
    void VerifyCrew();
    int32 CrewFrame=0;
    float CrewVerifyAge=0.f;
#endif
    void Spot(int32 Id);
    float LogTimer=0, OutcomeAge=0;
    // Per-sortie radio state survives a retry, never leaks into the next map.
    int32 RadioEvent=0,RadioHeard=0;
    float RadioTime=0;
    FrontierStory::FCadence RadioCadence;
    void UpdateRadio(float Seconds);
    TSharedPtr<struct FFrontierVoice> RadioVoice;
    void BindSpeechLifecycle(bool Bind);
    void InterruptSpeech();
    void SpeechStateChanged(bool Suspended,uint8 Reason);
    uint8 SpeechSuspensions=0;
    float SpeechHold=0.f;
#if WITH_DEV_AUTOMATION_TESTS
    bool VerifySpeechReturn();
#endif
    void SpeakRadioLine();
    void TickVoice();
    void TickLinkedVoice(float Dt,int32 PilotIndex,float HP,int32 Ammo,bool Power,bool Reloading,bool Active);
    void PreviewPilotVoice(int32 Role);
    FString PilotSubtitle;
    int32 ReplySpeaker=INDEX_NONE;
    int32 SumXP = 0, SumCredits = 0, SumMats = 0, SumPremium = 0;
    int32 SumSmall = 0, SumLarge = 0;
    float AidFeedback=0;
    int32 AidSlot=INDEX_NONE;
    void UseFirstAid(int32 Slot);
    FGuid SoloRunId;
    int64 NextKitOperation=0;
    int32 OutcomeFirst = INDEX_NONE;
    void NoteKill(int32 Species);
    void SettleMission(int32 Kills, bool bSide);
    FFrontierRig SuitRig;
    FFrontierRange Range;
    float AimPitch = 0.f;
    float SmoothedFPS = 0.f;
    FVector FiringDirection() const;
    void ApplyGraphics();
    FrontierMobile::FRenderBudget SceneScale;
    void SetSceneScale(int32 Percent);
    void TrackFrameTime(double Seconds, int32 Target);
    void SetMenuBackdropHidden(bool bHide);
    double DeckActiveUntil = 0.;
    bool bDeckLimited = false;
    void PaceDeck(bool Active);
    TWeakObjectPtr<class UGameViewportClient> HiddenBackdrop;
    void MixMusic(int32 Step=0);
    void ChangeMusic(int32 Direction);
    void EditAccount(bool bName);
    void CloseAccountEditor();
    void RebuildInventory();
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    TSharedPtr<class SWidget> TextOverlay;
    UPROPERTY(Transient) TObjectPtr<class UFrontierPlaylist> MusicPlayer;
    bool bGraphicsApplied = false;
    TFunction<void()> RestoreGraphics;
    UPROPERTY() TObjectPtr<UFrontierMenuSave> Preferences;
    UPROPERTY() TObjectPtr<UFrontierCareer> Career;
    bool bCareerWriteError = false, bPractice = false;
    bool CanRecordCareer() const;
    bool EquipReward(FFrontierDebrief& Awards,int32 Role,int32 Card);
    FrontierTouch::FState Pads;
    FrontierTouch::FStickEditor StickEditor;
    FrontierDeck::FDeck Deck;
    TArray<FFrontierClass> BaseClasses;
    void RefreshLoadouts();
    void OpenPause(bool bOptions = false);
    void CycleCamera();
    void UpdateCeiling(bool Enabled);
    TSharedPtr<struct FFrontierCanopy> Canopy;
    float ShoulderArm = 1.f;
    bool bCloseCamera = false;
    bool bEyes = false;
    FVector AimEnd = FVector::ZeroVector;
    TWeakObjectPtr<UPrimitiveComponent> AimSurface;
    int32 AimBody = INDEX_NONE;
    void RefreshAim();
    // The impact is authoritative only on the dispatch frame. Flash lasts
    // longer and must never drag a stale crosshair behind a turning player.
    const FVector& SightPoint() const
    {
        return Flash>0 && (Gait.Fired || Gait.TimeSinceShot()==0.f) ? ShotEnd : AimEnd;
    }
    int32 AutoTarget = INDEX_NONE;
    FVector AssistRay = FVector::ForwardVector;
    bool AutoAim(float Seconds, bool bManualLook);
    bool AcquireTarget(float Seconds,bool bManualLook,int32 Priority,bool AllowPitch);
    FrontierAim::TTarget<FVector> CurrentAutoTarget() const;
    bool AutoShotClear() const;
    void SetupDeck();
#if WITH_DEV_AUTOMATION_TESTS
    int32 MenuFrame = 0, MenuHold = 0;
    void VerifyAutoBalance();
    bool bMenuProbe = false;
    void InspectDeck();
    TSharedPtr<struct FFrontierTouchAudit> TouchAudit;
    bool AuditTouch();
    void AuditTouchHit(int32 Index);
    void AuditTouchControl();
    int32 StickFrame = 0;
    bool bStickProbe = false;
    void InspectSticks(const FrontierTouch::FLayout& Layout, FrontierTouch::FSample& Sample);
#endif
    void SetDeckOpen(bool bOpen);
    void DeckAction(FrontierDeck::EAction Action, int32 Choice = 0);
    bool HandleDeck(APlayerController& PC);
    void SaveChoices();
    void Choose(int32 Index);
    bool CanActivatePower() const;
    void UpdatePower(float Seconds, bool bPressed, const FVector& Heading, bool bGroundRush);
    bool IsRushing() const { return RushTime >= 0; }
    void AdvanceRush(float Seconds);
    void RushEffects(float Seconds);
    bool RushContact(int32 Index, const FVector& Start, const FVector& End, const FVector& Target,
        float Radius, int32 Rank, bool bWave);
    bool PushEnemy(FVector& Base, const FVector& Delta, float Radius) const;
    struct FRushImpact
    {
        int32 Index;
        FVector Push;
        float Duration, Elapsed;
    };
    TArray<FRushImpact> RushImpacts;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> RushLights;
    FVector RushHeading = FVector::ZeroVector, RushWall = FVector::ZeroVector;
    float RushTime = -1.f, ShockLeft = 0.f;
    void ClearPower();
    float IncomingMultiplier(float Incoming=0.f) const;
    bool CanSupport(const AFrontierPilot& Ally) const;
    void BuildDrone();
    void PresentPower();
    bool bPowerVisualDirty=false, bPowerVisualReset=false;
    bool CanChoose() const;
    int32 SectorIndex() const;
    void InspectFrame();
#if WITH_DEV_AUTOMATION_TESTS
    void InspectCanopy();
#endif
    bool bWaitForMapRelease = false;
    bool bCheckRun = false;
    int32 FrameIndex = 0;
    FVector FieldAnchor = FVector::ZeroVector;
    void Retry();
    void Shoot(float Seconds, bool bFire, bool bAutomatic = false);
    void Advance(float Seconds);
    void UpdatePose(float Seconds, const FFrontierMotion::FStep& Step);
    FVector VisualMuzzle() const;
    void FollowFloor(float Seconds, int32 Width, int32 Height);
    void BeginFlight(bool Pickup);
    void Fly(APlayerController* PC,float Seconds);
    void PresentFlight(float Previous,float Dt,int32 Width,int32 Height);
    float RampRise(double OffsetCm) const;
#if WITH_DEV_AUTOMATION_TESTS
    void InspectFlight(bool Pickup,float Elapsed,float Duration);
    int32 TestCaptures=0, TestBossFrames=0;
    TArray<FFrontierCreature> PerfCrowd;
    float PerfTime=0;
    int32 PerfKits=0;
    float BossVisibleTime=0;
    TArray<float> SweepTimes;
    double SweepTick=0;
    bool bTestRetried=false;
    TSharedPtr<struct FFrontierRoute> TestRoute;
    void DriveRoute(FFrontierIntent& Input);
#endif
    FVector MuzzleLocation() const;
    void UpdateDuel(float Seconds);
    // The local output adapter consumes sound events after the gameplay step.
    TArray<FName,TInlineAllocator<8>> PendingSounds;
    void PlayCue(FName Cue);
    void FlushSounds();
    void QueueReport(int32 ClassId,const FFrontierClass& Weapon,int32 Seat);
    void QueueReport(const FString& Weapon,int32 Seat,float Interval=0.f);
    void PrepareGunAudio();
    void FlushReports();
    TSharedPtr<struct FFrontierGunAudio> GunAudio;
    void Tint(UStaticMeshComponent* Part, FColor Color);
    UStaticMeshComponent* Marker(FName Label, FColor Color, FVector Size);
    FVector BossPosition() const;
    FVector Feet() const;

    UPROPERTY() TObjectPtr<UStaticMesh> Cube;
    UPROPERTY() TObjectPtr<UMaterialInterface> Surface;
    UPROPERTY() TObjectPtr<UChildActorComponent> Suit;
    UPROPERTY() TObjectPtr<UCameraComponent> View;
    UPROPERTY() TMap<FName,TObjectPtr<UStaticMeshComponent>> Joints;
    TMap<FName,FVector> JointRest;
    UPROPERTY() TObjectPtr<UStaticMeshComponent> Objective;
    FFrontierCommander Commander;
    UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Drone;
    UPROPERTY() TMap<FName,TObjectPtr<USoundBase>> Audio;

    FFrontierData Campaign;
    FString LoadError;
    int32 RoleIndex = 4;
    void SwitchWeapon();
    FFrontierGait Gait;
    float BarrelAngle = 0, BreathPhase = 0;
    FVector ShotEnd = FVector::ZeroVector;
    float Hurt = 0, Hold = 0, CueDelay = 0;
    float Flash=0;
    bool bReady=false, bChest=false, bSwap=false;
};
