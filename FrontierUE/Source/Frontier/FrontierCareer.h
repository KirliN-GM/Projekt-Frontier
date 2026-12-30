#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FrontierBaseRules.h"
#include "FrontierForge.h"
#include "FrontierLoadoutRules.h"
#include "FrontierMissions.h"
#include "FrontierPersonalLoot.h"
#include "FrontierCareer.generated.h"

struct FFrontierClass;
namespace FrontierUnity { struct FSnapshot; }

// Several classes can wear the same owned copy. Id names the model, InstanceId the copy.
USTRUCT()
struct FRONTIER_API FFrontierItem
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) FString InstanceId;
    UPROPERTY(SaveGame) FString Id;
    UPROPERTY(SaveGame) int32 Grade = 0;
    // 0 means no mission provenance (starter, legacy inventory or Unity import).
    UPROPERTY(SaveGame) int32 SourceMap = 0;
    // Survival uses the same item power curve, with the wave stage shown instead of a map.
    UPROPERTY(SaveGame) int32 SourceStage = 0;
    UPROPERTY(SaveGame) uint32 BonusSeed = 0;
    UPROPERTY(SaveGame) int32 Stars = 0;
    UPROPERTY(SaveGame) int32 RoleMask = 0;
    UPROPERTY(SaveGame) int32 SideMask = 0;
    UPROPERTY(SaveGame) int32 ArmorType = INDEX_NONE;
    UPROPERTY(SaveGame) int32 Weight = 0;
    UPROPERTY(SaveGame) bool bFavorite = false;
    UPROPERTY(SaveGame) bool bPending = false;
    UPROPERTY(SaveGame) int32 Rank = 0;
    UPROPERTY(SaveGame) int32 Fitting = 0;
    UPROPERTY(SaveGame) int32 Livery = 0;
    // Rebuilt from the shipped catalog when a save is loaded.
    int32 RequiredLevel = 1;
    // Issued copies live on the pilot's rack, independently of warehouse space.
    bool IsIssued() const { return InstanceId.StartsWith(TEXT("issue15-"),ESearchCase::CaseSensitive); }
    bool OnRack() const { return IsIssued() || InstanceId.StartsWith(TEXT("starter-"),ESearchCase::CaseSensitive); }
    bool IsEquipped(int32 Role) const { return Role >= 0 && Role < FrontierStash::RoleCount && (RoleMask & (1 << Role)) != 0; }
    bool IsSecondary(int32 Role) const { return Role>=0 && Role<FrontierStash::RoleCount && (SideMask & (1<<Role))!=0; }
    FString Label(bool bEnglish) const;
    FString Rarity(bool bEnglish) const;
    int32 BonusCount() const;
    FString BonusLabel(int32 Index,bool bEnglish) const;
    FString ScaleLabel(bool bEnglish) const;
    static FString GradeName(int32 GradeIndex,bool bEnglish);
    bool FitsClass(int32 Role) const;
    int32 Slot() const;
    FString Mount(bool bEnglish) const;
    FString Type(bool bEnglish) const;
};

// One immutable reward per map and mode. Never save a copy's mutable equipment
// state, owner or serial here. The catalog supplies a fresh instance on replay.
USTRUCT()
struct FRONTIER_API FFrontierMapReward
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) int32 XP=0;
    UPROPERTY(SaveGame) int32 Credits=0;
    UPROPERTY(SaveGame) int32 Premium=0;
    UPROPERTY(SaveGame) int32 Small=0;
    UPROPERTY(SaveGame) int32 Large=0;
    UPROPERTY(SaveGame) TArray<int32> Materials;
    UPROPERTY(SaveGame) int32 Grade=0;
    UPROPERTY(SaveGame) int32 SourceMap=0;
    UPROPERTY(SaveGame) uint32 BonusSeed=0;
    UPROPERTY(SaveGame) TArray<FString> Models;
    // Keep the chest identity even if its exclusive armour roll missed.
    UPROPERTY(SaveGame) int32 PvPVariant=INDEX_NONE;
};

// Builds reference the exact owned copy. An empty string is an intentionally empty mount.
USTRUCT()
struct FRONTIER_API FFrontierBuild
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) TArray<FString> Serials;
    UPROPERTY(SaveGame) int32 Talents = 0;
};

struct FFrontierBuildInfo
{
    static constexpr int32 Side=22, Mounts=23;
    int32 MainIndex=INDEX_NONE, SideIndex=INDEX_NONE;
    int32 Armor=0, Modules=0, Missing=0, Locked=0, Talents=0;
    TArray<int32,TInlineAllocator<Mounts>> Equipment;
    bool bSaved=false, bActive=false;
    bool Ready() const { return bSaved && !Missing && !Locked; }
};

// IDs follow Unity's FrontierRole, independent of the order of the class buttons.
USTRUCT()
struct FRONTIER_API FFrontierCareerStats
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) int32 ClassId = INDEX_NONE;
    UPROPERTY(SaveGame) int32 Deaths = 0;
    UPROPERTY(SaveGame) int32 Objectives = 0;
    UPROPERTY(SaveGame) int32 Bosses = 0;
    UPROPERTY(SaveGame) int32 Evacuations = 0;
    UPROPERTY(SaveGame) int32 Chests = 0;
    UPROPERTY(SaveGame) int32 PvPChests = 0;
    UPROPERTY(SaveGame) int32 SurvivalChests = 0;
    // Historical chests only. Since 0.1.16 bot matches never award a chest.
    UPROPERTY(SaveGame) int32 TrainingChests = 0;
    UPROPERTY(SaveGame) int32 Level = 1;
    UPROPERTY(SaveGame) int32 Experience = 0;
    UPROPERTY(SaveGame) int32 Talents = 0;

    static constexpr int32 MaxLevel = 100;
    int32 Threshold() const;
    void AddExperience(int32 Amount);
};

// Only the authoritative mission settlement can submit the four fields of a run.
struct FFrontierSoloRun
{
    int32 Kills=0, Respawns=0;
    double Damage=0., Seconds=0.;
};

USTRUCT()
struct FRONTIER_API FFrontierSoloStats
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) int32 Completions=0;
    UPROPERTY(SaveGame) int32 Kills=0;
    UPROPERTY(SaveGame) int32 Respawns=0;
    UPROPERTY(SaveGame) int64 Damage=0;
    UPROPERTY(SaveGame) float Seconds=0.f;
    UPROPERTY(SaveGame) float BestSeconds=0.f;
    // A v6 chest proves at least one extraction. Replay counts were never stored.
    UPROPERTY(SaveGame) bool bEarlierCompletionsUnknown=false;
};

struct FFrontierSurvivalReward
{
    int32 XP=0, Credits=0, Grade=0, SourceMap=0, Materials=0;
};

USTRUCT()
struct FRONTIER_API FFrontierSurvivalReceipt
{
    GENERATED_BODY()

    UPROPERTY(SaveGame) int32 Role=INDEX_NONE;
    UPROPERTY(SaveGame) int32 Stage=0;
};

UCLASS()
class FRONTIER_API UFrontierCareer : public USaveGame
{
    GENERATED_BODY()
public:
    static UFrontierCareer* Read();
    static UFrontierCareer* NewSimulatedProfile();
    // The local profile has a stable opaque owner, independent of display
    // name, class, roster index or session host. Never derived from a URL.
    FGuid OwnerId() const { return ProfileId; }
    bool HasSavedOwner() const { return Revision>0 && !bLegacyOwner && ProfileId.IsValid(); }
    bool EnsureSavedOwner() { return !bReadOnly && (HasSavedOwner() || Store()); }
    bool IsTransientCareer() const;
    FrontierPersonalLoot::EClaim SpendKit(const FGuid& Owner,const FGuid& Run,int64 Action,int32 Slot,
        float& HP,float MaxHP);
    FrontierPersonalLoot::EClaim Settle(const FGuid& Owner,const FrontierPersonalLoot::FExtraction& Result,
        const TArray<int32>& Defeated,bool bSolo=false,const FFrontierSoloRun* RunStats=nullptr);
    bool SoloUnlocked(int32 Map) const;
    int32 LastUnlockedMap() const;
    const FFrontierSoloStats* SoloStats(int32 Map) const;
    static FFrontierSurvivalReward SurvivalReward(int32 Stage);
    FrontierPersonalLoot::EClaim SettleSurvival(const FGuid& Run,int32 Role,int32 Stage);
#if WITH_DEV_AUTOMATION_TESTS
    bool CompletePriorForTests(int32 Target=FrontierMissions::Last);
#endif
    FrontierPersonalLoot::EClaim SettlePvPMap(const FGuid& Owner,const FGuid& Run,int32 Role,int32 Variant,
        bool bEligible,int32 Map,int32 TeamSize);
    FrontierPersonalLoot::EClaim SettleTraining(const FGuid& Owner,const FGuid& Run,int32 Role,
        bool bEligible,int32 Map,int32 TeamSize);
    const FFrontierMapReward* ArenaReward(int32 Map,int32 TeamSize,bool bTraining=false) const;
    const FFrontierMapReward* MapReward(int32 Map,bool bSolo) const;
    const FFrontierCareerStats& ForRole(int32 RoleIndex) const;
    int32 GetCredits() const { return Credits; }
    int32 GetPremium() const { return Premium; }
    const TArray<int32>& GetMaterials() const { return Materials; }
    int32 StorageUsed() const;
    bool EnsureFieldKit();
    int32 FieldUpgrades(int32 Role,TArray<int32>* Picks=nullptr) const;
    bool EquipFieldKit(int32 Role);
    int32 OnShelf(int32 Grade) const { return Shelves.IsValidIndex(Grade)?Shelves[Grade]:0; }
    bool ExchangeCargo(int32 Incoming,int32 Outgoing,int64 Expected);
    int32 AutoRecycleRules() const;
    bool ConfigureAutoRecycle(int32 Rules,int64 ExpectedRevision);
    int32 LastRecycled() const { return RecycledAtGrant; }
    int32 GetFragments() const { return Fragments; }
    const TArray<FFrontierItem>& GetItems() const { return Items; }
    static const TArray<FFrontierItem>& Library(int32 Grade);
    int32 EquippedAt(int32 Role,int32 Slot) const;
    bool Inspect(int32 Role,const FFrontierItem& Pick,FFrontierClass& Base) const;
    bool CanEquip(int32 Role, int32 Index) const;
    bool ToggleItem(int32 Role, int32 Index);
    int32 SecondaryAt(int32 Role) const;
    bool ToggleSecondary(int32 Role,int32 Index);
    bool Train(int32 Role,int32 Slot);
    static constexpr int32 BuildsPerRole=3;
    enum EBuildOperation : int32 { SaveBuild=1, EquipBuild, ClearBuild, ResetTalents };
    FFrontierBuildInfo InspectBuild(int32 Role,int32 Slot,FFrontierClass* Preview=nullptr) const;
    FString DescribeArmorSet(int32 Role,const FFrontierBuildInfo& Kit,bool English) const;
    bool ChangeBuild(int32 Role,int32 Slot,int32 Operation,int64 Expected);
    bool InBuild(int32 Index) const;
    bool Favorite(int32 Index);
    bool PreviewLoadout(int32 Role, int32 Item, FFrontierClass& Base) const;
    TArray<int32> SortedItems(int32 Role, int32 Filter, int32 Sort, bool bFit, bool bEnglish, int32 Rarity=-1, int32 CatalogGrade=-1, int32 SlotFilter=-1) const;
    // Call once on a fresh copy of the class definition.
    void ApplyLoadout(int32 Role, FFrontierClass& Pilot) const;
    bool CanImportUnity() const { return Revision == 0 && !bReadOnly; }
    bool ImportUnity(const FString& Body, FrontierUnity::FSnapshot* Out = nullptr);
    bool IsReadOnly() const { return bReadOnly; }
    bool UsedBackup() const { return bRecovered; }

    FrontierBase::FState GetColony() const;
    bool DevelopBase(int32 Site,int32 Expected);
    bool AdvanceConstruction();
    bool ResearchBase(int32 Role,int32 Slot,int32 Expected);
    bool FinishRaid(const FrontierBase::FRaid& Raid);
    bool ValidBase() const;
    bool RestoreBase(const FString& Body);
    int64 CurrentRevision() const { return Revision; }
    FrontierForge::FQuote Quote(int32 Role,int32 Index,int32 Op,int32 Target) const;
    bool Work(int32 Role,int32 Index,int32 Op,int32 Target,const FString& Serial,int64 Expected);
    void Observe(int32 Id,bool bKill=false);
    int32 Sighting(int32 Id) const { return Encounters.IsValidIndex(Id)?Encounters[Id]:0; }
    bool FlushLog() { return !bLogDirty || Store(); }

    bool RecordDeath(int32 RoleIndex);
    int32 Kits(int32 Slot) const
    {
        return Slot==0?SmallLeft:Slot==1?SmallRight:Slot==2?LargeKits:0;
    }
    bool RecordObjective(int32 RoleIndex);
    bool RecordBoss(int32 RoleIndex,int32 Mission=0);
private:
    // Legacy, mapless probes only. Playable runs go through the public
    // Settle / SettlePvPMap transactions with a map and a unique receipt.
    FrontierPersonalLoot::EClaim SettlePvP(const FGuid& Owner,const FGuid& Run,int32 Role,int32 Variant,bool bEligible);
    bool RecordEvacuation(int32 RoleIndex, int32 XP = 0, int32 CreditsEarned = 0, int32 MapId = FrontierMissions::Last,
        const TArray<int32>* Defeated = nullptr,int32 Supplies=0);
    friend struct FFrontierWorld;
    friend struct FFrontierDebrief;
    friend class AFrontierPilot;
    bool UseKit(int32 Slot,float& HP,float MaxHP);
    // Low-level grant paths are accessible only to the per-owner transaction.
    FrontierPersonalLoot::EClaim ClaimCoop(const FrontierPersonalLoot::FExtraction& Result,const TArray<int32>& Defeated);
    FrontierPersonalLoot::EClaim ClaimPvP(const FString& Match,int32 Role,int32 Variant,bool bEligible,
        int32 RewardKey=INDEX_NONE);

    static bool DrawEquippedModels(FFrontierMapReward& Chest,int32 Role);
    friend class FFrontierDeferredTest;
    friend class FFrontierDebriefTest;
    friend class FFrontierRecurringTest;
    friend class FFrontierEquipmentOddsTest;
    friend class FFrontierDurabilityTest;
    friend class FFrontierRestartTest;
    friend class FFrontierLootTest;
    friend class FFrontierLedgerTest;
    friend class FFrontierB7Test;
    friend class FFrontierCampaignPressureTest;
#if WITH_DEV_AUTOMATION_TESTS
    friend struct FFrontierLink;
    bool EquipTrial(int32 Role,int32 Tier);
#endif
    friend class FFrontierVitalsTest;
    uint32 LoadedChecksum=0;
    bool bLegacyOwner=false;
    UPROPERTY(SaveGame) FGuid ProfileId;
    UPROPERTY(SaveGame) TMap<FGuid,int64> KitActions;
    // Keep old save keys byte-for-byte. Duels occupy a separate range so they
    // can neither reuse a four-mode chest nor displace a subsequent map's solo chest.
    enum class ERewardMode : uint8 { Solo=0, Coop=1, PvP3=2, PvP5=3, PvP1=4 };
    static constexpr int32 DuelSlotBase=0x10000;
    static constexpr int32 RewardSlot(int32 Map,ERewardMode Mode)
    {
        return Mode==ERewardMode::PvP1 ? DuelSlotBase+Map : Map*4+int32(Mode);
    }
    // Legacy training templates are kept for save validation only. The shared
    // receipt set still blocks duplicate claims across all modes.
    static constexpr int32 TrainingSlotBase=0x20000;
    static constexpr int32 ArenaSlot(int32 Map,int32 TeamSize,bool Training)
    {
        return (Training ? TrainingSlotBase : 0) +
            RewardSlot(Map,TeamSize==1?ERewardMode::PvP1:TeamSize==3?ERewardMode::PvP3:ERewardMode::PvP5);
    }
    static constexpr int32 RewardMap(int32 Key)
    {
        if (Key>=TrainingSlotBase) Key-=TrainingSlotBase;
        return Key>=DuelSlotBase ? Key-DuelSlotBase : Key/4;
    }
    static constexpr int32 ArenaPowerMap(int32 Map)
    {
        // Arena IDs have no campaign gaps. Preserve the legacy power curve
        // and cap it at the last authored tier.
        return FrontierMissions::FromSave(Map>FrontierMissions::Last?FrontierMissions::Last:Map);
    }
    UPROPERTY(SaveGame) TMap<int32,FFrontierMapReward> FirstRewards;
    // Nonzero even for a brand new career. UE can omit default-valued fields,
    // so the absence of this marker on a pre-existing save means pre-v7.
    UPROPERTY(SaveGame) int32 OriginalAccess=0;
    UPROPERTY(SaveGame) TMap<int32,FFrontierSoloStats> CampaignStats;
    UPROPERTY(SaveGame) TMap<FGuid,FFrontierSurvivalReceipt> SurvivalReceipts;
    void PrepareCampaign();
    bool ValidCampaign() const;
    friend class FFrontierCampaignProgressTest;
    friend class FFrontierFieldKitTest;
    int32 RackCapacity() const;
    friend class FFrontierSurvivalLootTest;
    bool ValidRewards() const;
    bool ValidLedger() const;
    friend class FFrontierForgeTest;
    friend class FFrontierRecycleTest;
    friend class FFrontierBuildTest;
    bool CommitBase(const FrontierBase::FState& State);
    bool PrepareBase();
    friend class FFrontierReconstructionTest;
    // Non-default once initialized, even for empty colonies. UE omits default
    // values in some legacy saves, so Version alone cannot identify the reset.
    UPROPERTY(SaveGame) int32 SiteEpoch=0;
    UPROPERTY(SaveGame) int32 WorkSite=INDEX_NONE;
    UPROPERTY(SaveGame) int64 WorkDueUtc=0;
    double RetryConstructionAt=0.;
    UPROPERTY(SaveGame) TArray<int32> SiteLevels;
    UPROPERTY(SaveGame) TArray<int32> Studies;
    UPROPERTY(SaveGame) int32 RaidWins = 0;
    UPROPERTY(SaveGame) TArray<int32> Encounters;
    bool bLogDirty = false;
    friend class FFrontierCareerTest;
    friend class FFrontierPersonalLootTest;
    UPROPERTY(SaveGame) TSet<FString> PaidMatches;
    UPROPERTY(SaveGame) int32 SmallLeft = 0;
    UPROPERTY(SaveGame) int32 SmallRight = 0;
    UPROPERTY(SaveGame) int32 LargeKits = 0;
    friend class FFrontierStashTest;
    friend class FFrontierImportCheck;
    static constexpr int32 CurrentVersion = 8;
    static constexpr int32 ClassCount = FrontierStash::RoleCount;
    UPROPERTY(SaveGame) int32 Version = CurrentVersion;
    UPROPERTY(SaveGame) int64 Revision = 0;
    UPROPERTY(SaveGame) TArray<FFrontierCareerStats> Tracks;
    UPROPERTY(SaveGame) int32 Credits = 0;
    UPROPERTY(SaveGame) int32 Premium = 0;
    UPROPERTY(SaveGame) int32 Fragments = 0;
    UPROPERTY(SaveGame) TArray<int32> Materials;
    UPROPERTY(SaveGame) TArray<int32> Shelves;
    UPROPERTY(SaveGame) bool bArmorNext=false;
    UPROPERTY(SaveGame) int32 RecyclePolicy=0;
    // Display only. The same career transaction saves gear, materials and
    // receipt. No discard queue may run again on load.
    int32 RecycledAtGrant=0;
    bool CanAutoRecycle(const FFrontierItem& Pick) const;
    UPROPERTY(SaveGame) TArray<FFrontierItem> Items;
    UPROPERTY(SaveGame) TArray<FFrontierBuild> Builds;
    // Keep the source snapshot intact for future import migrations.
    UPROPERTY(SaveGame) FString UnitySnapshot;
    FString SlotBase;
    bool bReadOnly = false;
    bool bRecovered = false;

    bool Valid() const;
    enum class EEvent : uint8 { Death, Objective, Boss, Evacuation, Survival };
    bool Record(int32 ClassId, EEvent Event, int32 XP = 0, int32 CreditsEarned = 0,
        int32 MapId = FrontierMissions::Last,const TArray<int32>* Defeated = nullptr,int32 Supplies=0,
        int32 RewardKey=INDEX_NONE,const FFrontierMapReward* StageReward=nullptr,int32 Stage=0);
    // Only reindex worn slots after a transaction. The training range can compare
    // thousands of copies, but at most one item per slot affects the result.
    mutable int64 IssueRevision = -1;
    mutable int32 IssueRole = INDEX_NONE, IssueCount = 0;
    mutable int64 IndexedRevision = -1;
    mutable TArray<int32> Worn[ClassCount];
    mutable int32 Sidearms[ClassCount]={};
    mutable int64 IndexedBuilds=-1;
    mutable TMap<FString,int32> SerialIndex;
    mutable TSet<FString> Reserved;
    void IndexBuilds() const;
    void RestoreBuilds(const FrontierUnity::FSnapshot& Source);
    bool ValidBuilds() const;
    void CalculateLoadout(int32 Role,FFrontierClass& Pilot,int32 Preview,const FFrontierItem* InspectItem=nullptr,
        const FFrontierBuildInfo* Kit=nullptr) const;
    bool PrepareStash();
    void GrantBreacherStarter();
    bool MigrateWeapons();
    bool ValidStash() const;
    bool RollLoot(int32 Role,int32 Level,int32 MapId,const TArray<int32>* Defeated,int32 Supplies,FFrontierMapReward& Reward) const;
    bool ApplyLoot(const FFrontierMapReward& Reward);
    bool GrantModels(const FFrontierMapReward& Reward);
    static UFrontierCareer* ReadSlot(const FString& Base,TArray<uint8>* RepairImage=nullptr);
    bool Store();
};
