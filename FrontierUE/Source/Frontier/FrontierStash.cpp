#include "FrontierCareer.h"
#include "FrontierAffixes.h"
#include "FrontierRecycle.h"
#include "Misc/Crc.h"
#include "FrontierCargo.h"
#include "FrontierTraining.h"
#include "FrontierArmory.h"
#include "FrontierArsenal.h"
#include "FrontierEncounterRules.h"
#include "FrontierFirstAid.h"
#include "FrontierData.h"
#include "FrontierUnity.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#endif

namespace FrontierStash
{
constexpr const TCHAR* SetNames[] = {TEXT("Vega"),TEXT("Orion"),TEXT("Sirius"),TEXT("Nova"),TEXT("Helios"),TEXT("Eclipse")};

struct FDefinition
{
    FString Id;
    int32 Kind = 0, Slot = 0, Level = 0, Capacity = 0;
    float Damage = 0, Rate = 0, Range = 0, Reload = 0, Accuracy = 0;
    bool bPlayable = false;

    bool Read(const FJsonObject& Row)
    {
        if (!Row.TryGetStringField(TEXT("id"),Id) || Id.IsEmpty() || Id.Len() > 64 ||
            !Row.TryGetNumberField(TEXT("category"),Kind) || Kind < 0 || Kind > Utility ||
            !Row.TryGetNumberField(TEXT("slot"),Slot) || Slot < 0 || Slot >= ArmorBase ||
            !Row.TryGetNumberField(TEXT("level"),Level) || Level < 1 || Level > 100 ||
            !Row.TryGetBoolField(TEXT("playable"),bPlayable)) return false;
        if (Kind >= Module) return Slot > 0 && !bPlayable;
        return Slot == 0 &&
            Row.TryGetNumberField(TEXT("capacity"),Capacity) && Capacity > 0 &&
            Row.TryGetNumberField(TEXT("damage"),Damage) && Damage > 0 &&
            Row.TryGetNumberField(TEXT("rate"),Rate) && Rate > 0 &&
            Row.TryGetNumberField(TEXT("range"),Range) && Range > 0 &&
            Row.TryGetNumberField(TEXT("reload"),Reload) && Reload > 0 &&
            Row.TryGetNumberField(TEXT("accuracy"),Accuracy) && Accuracy >= 0 && Accuracy <= 100;
    }
};

// The Unity import and native UE designs share one lookup for stash, drops,
// loadouts and save validation. A saved item never supplies its own stats.
const TMap<FString,FDefinition>& Catalog()
{
    static const auto Definitions = []()
    {
        TMap<FString,FDefinition> Result;
        TSharedPtr<FJsonObject> Root;
        FString Text;
        const FString Path = FPaths::Combine(FPaths::ProjectContentDir(),TEXT("FrontierData/Campaign.json"));
        if (!FFileHelper::LoadFileToString(Text,*Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Root) || !Root) return Result;
        for (const TCHAR* Field : {TEXT("weapons"), TEXT("modules"), TEXT("utilities")})
        {
            const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
            if (!Root->TryGetArrayField(Field,Rows)) return TMap<FString,FDefinition>{};
            for (const auto& Value : *Rows)
            {
                const TSharedPtr<FJsonObject>* Row = nullptr;
                FDefinition D;
                if (!Value || !Value->TryGetObject(Row) || !Row || !Row->IsValid() || !D.Read(**Row) ||
                    D.Id.StartsWith(TEXT("PVP-")) || Result.Contains(D.Id)) return TMap<FString,FDefinition>{};
                Result.Add(D.Id,D);
            }
        }
        for (const auto& Model : FrontierArsenal::Designs)
        {
            const FString Id=ANSI_TO_TCHAR(Model.Id);
            if (!Model.IsNew)
            {
                const auto* Imported=Result.Find(Id);
                if (!Imported || Imported->Kind!=Model.Kind || Imported->bPlayable!=PlayableKind(Model.Kind))
                    return TMap<FString,FDefinition>{};
                continue;
            }
            if (Result.Contains(Id)) return TMap<FString,FDefinition>{};
            FDefinition D;
            D.Id=Id;
            D.Kind=Model.Kind;
            D.bPlayable=PlayableKind(Model.Kind);
            D.Level=1; // Item grade supplies its level gate, just like the imported weapons.
            D.Capacity=Model.Stats.Capacity;
            D.Damage=Model.Stats.Damage;
            D.Rate=Model.Stats.Rate;
            D.Range=Model.Stats.Range;
            D.Reload=Model.Stats.Reload;
            D.Accuracy=Model.Stats.Accuracy;
            Result.Add(Id,D);
        }
        for (int32 Role=0;Role<UE_ARRAY_COUNT(Starters);++Role)
        {
            const auto* Starter=Result.Find(Starters[Role]);
            if (!Starter || !Starter->bPlayable || Starter->Level!=1 || Starter->Kind!=WeaponKinds[Role])
                return TMap<FString,FDefinition>{};
        }
        return Result;
    }();
    return Definitions;
}

int32 SlotOf(const FFrontierItem& Item)
{
    if (Item.ArmorType >= 0) return ArmorBase + Item.ArmorType;
    const auto* D = Catalog().Find(Item.Id);
    return D ? D->Slot : INDEX_NONE;
}

uint32 NonzeroSeed(uint32 Value) { return Value ? Value : 0x9E3779B9u; }

bool HasBonuses(const FFrontierItem& Item)
{
    return FrontierAffixes::Count(Item.Grade)>0 && (Item.ArmorType>=0 || Item.Slot()==0);
}

void SeedLegacyItem(FFrontierItem& Item)
{
    // Existing owned items have a stable serial, but no recoverable source map.
    if (!Item.BonusSeed && !Item.InstanceId.IsEmpty() && HasBonuses(Item))
        Item.BonusSeed=NonzeroSeed(FCrc::StrCrc32(*Item.InstanceId));
}

FrontierAffixes::FRoll Bonuses(const FFrontierItem& Item)
{
    if (!Item.BonusCount()) return {};
    return FrontierAffixes::Roll(Item.Grade,Item.ArmorType>=0,Item.BonusSeed);
}

int32 Requirement(const FFrontierItem& Item)
{
    if (Item.Grade < 0 || Item.Grade >= 6) return MAX_int32;
    if (Item.ArmorType >= 0) return Levels[Item.Grade];
    const auto* D = Catalog().Find(Item.Id);
    return D ? FMath::Max(D->Level,Levels[Item.Grade]) : MAX_int32;
}

bool Eligible(const FFrontierItem& Item, int32 Role, int32 Level)
{
    if (Role < 0 || Role >= RoleCount || Level < Item.RequiredLevel) return false;
    if (Item.ArmorType >= 0) return Fits(Role,-1,Item.Weight);
    const auto* D = Catalog().Find(Item.Id);
    return D && Fits(Role,D->Kind);
}

bool ValidTalents(int32 Level, int32 Build)
{
    return FrontierTraining::Valid(Level,Build);
}
}

bool UFrontierCareer::Train(int32 Role,int32 Slot)
{
    if (bReadOnly || !Tracks.IsValidIndex(Role)) return false;
    auto& Track=Tracks[Role];
    if (!FrontierTraining::CanLearn(Track.Level,Track.Talents,Slot)) return false;
    const int32 Previous=Track.Talents;
    Track.Talents+=1<<(2*Slot);
    if (Store()) return true;
    Track.Talents=Previous;
    return false;
}

bool UFrontierCareer::Favorite(int32 Index)
{
    if (bReadOnly || !Items.IsValidIndex(Index)) return false;
    const bool Previous=Items[Index].bFavorite;
    Items[Index].bFavorite=!Previous;
    if (Store()) return true;
    Items[Index].bFavorite=Previous;
    return false;
}

FString FFrontierItem::Label(bool bEnglish) const
{
    if (ArmorType < 0 || ArmorType >= 6 || Grade < 0 || Grade >= 6) return Id;
    if (Id.StartsWith(TEXT("PVP-"))) return FrontierPersonalLoot::PvPItem(ArmorType,bEnglish);
    static const TCHAR* NamesPL[] = {TEXT("Hełm"),TEXT("Napierśnik"),TEXT("Buty"),TEXT("Rękawice"),TEXT("Spodnie"),TEXT("Plecak")};
    static const TCHAR* NamesEN[] = {TEXT("Helmet"),TEXT("Chestplate"),TEXT("Boots"),TEXT("Gloves"),TEXT("Leggings"),TEXT("Backpack")};
    return FString::Printf(TEXT("%s %s"),bEnglish ? NamesEN[ArmorType] : NamesPL[ArmorType],FrontierStash::SetNames[Grade]);
}

FString FFrontierItem::Type(bool bEnglish) const
{
    if (ArmorType >= 0)
    {
        static const TCHAR* PL[] = {TEXT("Średni"),TEXT("Lekki"),TEXT("Ciężki")};
        static const TCHAR* EN[] = {TEXT("Medium"),TEXT("Light"),TEXT("Heavy")};
        const int32 W = FMath::Clamp(Weight,0,2);
        return bEnglish ? EN[W] : PL[W];
    }
    const auto* D = FrontierStash::Catalog().Find(Id);
    if (!D) return TEXT("?");
    static const TCHAR* PL[] = {TEXT("PM"),TEXT("Karabin"),TEXT("Snajperski"),TEXT("Strzelba"),TEXT("Pistolet"),
        TEXT("Broń ciężka"),TEXT("Wyrzutnia"),TEXT("Laser"),TEXT("Plazma"),TEXT("Moduł"),TEXT("Sprzęt")};
    static const TCHAR* EN[] = {TEXT("SMG"),TEXT("Rifle"),TEXT("Sniper"),TEXT("Shotgun"),TEXT("Pistol"),
        TEXT("Heavy"),TEXT("Launcher"),TEXT("Laser"),TEXT("Plasma"),TEXT("Module"),TEXT("Utility")};
    return bEnglish ? EN[D->Kind] : PL[D->Kind];
}

FString FFrontierItem::GradeName(int32 GradeIndex,bool bEnglish)
{
    static const TCHAR* PL[]={TEXT("Zwykła"),TEXT("Niepospolita"),TEXT("Rzadka"),TEXT("Epicka"),TEXT("Legendarna"),TEXT("Mityczna")};
    static const TCHAR* EN[]={TEXT("Common"),TEXT("Uncommon"),TEXT("Rare"),TEXT("Epic"),TEXT("Legendary"),TEXT("Mythic")};
    const int32 Index=FMath::Clamp(GradeIndex,0,5);
    return bEnglish?EN[Index]:PL[Index];
}
FString FFrontierItem::Rarity(bool bEnglish) const {return GradeName(Grade,bEnglish);}
bool FFrontierItem::FitsClass(int32 Role) const {return FrontierStash::Eligible(*this,Role,100);}
int32 FFrontierItem::Slot() const {return FrontierStash::SlotOf(*this);}
int32 FFrontierItem::BonusCount() const
{
    return BonusSeed && FrontierStash::HasBonuses(*this) ? FrontierAffixes::Count(Grade) : 0;
}

FString FFrontierItem::BonusLabel(int32 Index,bool bEnglish) const
{
    const auto Draw=FrontierStash::Bonuses(*this);
    if (Index<0 || Index>=Draw.Num) return {};
    struct FLabel { const TCHAR* PL; const TCHAR* EN; const TCHAR* Unit; bool Decrease=false; };
    static const FLabel Labels[]={
        {TEXT("Obrażenia"),TEXT("Damage"),TEXT("%")},
        {TEXT("Szybkostrzelność"),TEXT("Fire rate"),TEXT("%")},
        {TEXT("Zasięg"),TEXT("Range"),TEXT("%")},
        {TEXT("Zasięg"),TEXT("Range"),TEXT(" m")},
        {TEXT("Magazynek"),TEXT("Magazine"),TEXT("%")},
        {TEXT("Magazynek"),TEXT("Rounds"),TEXT("")},
        {TEXT("Przeładowanie"),TEXT("Reload time"),TEXT("%"),true},
        {TEXT("Przeładowanie"),TEXT("Reload time"),TEXT(" ms"),true},
        {TEXT("HP"),TEXT("HP"),TEXT("%")},
        {TEXT("HP"),TEXT("HP"),TEXT("")},
        {TEXT("Otrzymany DMG"),TEXT("Damage taken"),TEXT("%"),true},
        {TEXT("Ruch"),TEXT("Move speed"),TEXT("%")},
        {TEXT("Ruch"),TEXT("Move speed"),TEXT(" cm/s")},
        {TEXT("Czas skilla"),TEXT("Skill duration"),TEXT("%")},
        {TEXT("Czas skilla"),TEXT("Skill duration"),TEXT(" ms")},
        {TEXT("Odnowienie"),TEXT("Cooldown"),TEXT("%"),true},
        {TEXT("Odnowienie"),TEXT("Cooldown"),TEXT(" ms"),true},
        {TEXT("Drop modułów"),TEXT("Module chance"),TEXT(" pp")},
        {TEXT("Drop surowców"),TEXT("Salvage"),TEXT(" pp")},
        {TEXT("Sprzęt klasy"),TEXT("Class focus"),TEXT(" pp")},
        {TEXT("Kredyty skrzyni"),TEXT("Chest credits"),TEXT("%")},
        {TEXT("Kredyty skrzyni"),TEXT("Chest credits"),TEXT("")}
    };
    static_assert(UE_ARRAY_COUNT(Labels)==FrontierAffixes::StatCount);
    const auto& B=Draw.Entries[Index];
    const auto& Label=Labels[B.Stat];
    const TCHAR* Unit=!bEnglish && FCString::Strcmp(Label.Unit,TEXT(" pp"))==0 ? TEXT(" p.p.") : Label.Unit;
    return FString::Printf(TEXT("%s %s%d%s"),bEnglish ? Label.EN : Label.PL,
        Label.Decrease ? TEXT("-") : TEXT("+"),B.Value,Unit);
}

FString FFrontierItem::ScaleLabel(bool bEnglish) const
{
    if (IsIssued()) return bEnglish ? TEXT("Class issue") : TEXT("Przydział klasy");
    if (!SourceMap) return {};
    const TCHAR* MapName=SourceStage ? (bEnglish ? TEXT("Survival · stage") : TEXT("Survival · etap")) :
        (bEnglish ? TEXT("Map") : TEXT("Mapa"));
    const int32 LabelNumber=SourceStage ? SourceStage : SourceMap;
    const int32 Pct=FrontierAffixes::MapPct(SourceMap);
    if (!Pct) return FString::Printf(TEXT("%s %d"),MapName,LabelNumber);
    const TCHAR* Target=ArmorType>=0 ? (bEnglish ? TEXT("armor") : TEXT("pancerza")) :
        Slot()==0 ? TEXT("DMG") : (bEnglish ? TEXT("module") : TEXT("modułu"));
    return FString::Printf(TEXT("%s %d · +%d%% %s"),MapName,LabelNumber,Pct,Target);
}

FString FFrontierItem::Mount(bool bEnglish) const
{
    const int32 S=Slot();
    if (S<=0 || S>=16) return Type(bEnglish);
    static const TCHAR* PL[]={TEXT(""),TEXT("Celownik"),TEXT("Lufa"),TEXT("Magazynek"),TEXT("Chwyt"),TEXT("Tłumik"),
        TEXT("Podpórka"),TEXT("Wskaźnik"),TEXT("Kolba"),TEXT("Latarka"),TEXT("Szyna"),TEXT("Ostrze"),TEXT("Ładunek"),
        TEXT("Ogniwo"),TEXT("Narzędzie"),TEXT("Sprzęt")};
    static const TCHAR* EN[]={TEXT(""),TEXT("Sight"),TEXT("Barrel"),TEXT("Magazine"),TEXT("Grip"),TEXT("Silencer"),
        TEXT("Support"),TEXT("Laser sight"),TEXT("Stock"),TEXT("Light"),TEXT("Rail"),TEXT("Blade"),TEXT("Payload"),
        TEXT("Cell"),TEXT("Tool"),TEXT("Utility")};
    return bEnglish?EN[S]:PL[S];
}

const TArray<FFrontierItem>& UFrontierCareer::Library(int32 Grade)
{
    using namespace FrontierStash;
    static TArray<FFrontierItem> All[6];
    const int32 G=FMath::Clamp(Grade,0,5);
    auto& Set=All[G];
    if (Set.IsEmpty())
    {
        for (const auto& Pair:Catalog())
        {
            auto& I=Set.AddDefaulted_GetRef();
            I.Id=Pair.Key;
            I.Grade=G;
            I.RequiredLevel=Requirement(I);
        }
        for (int32 W=0;W<3;++W) for (int32 Type=0;Type<6;++Type)
        {
            auto& I=Set.AddDefaulted_GetRef();
            I.ArmorType=Type; I.Weight=W; I.Grade=G;
            I.Id=FString::Printf(TEXT("armor-%d-%d"),Type,W);
            I.RequiredLevel=Requirement(I);
            // Read-only previews live in Library. The PvE draw pool uses
            // Catalog(), which never contains these exclusive blueprints.
            if (G==FrontierPersonalLoot::PvPGrade)
            {
                auto& Special=Set.AddDefaulted_GetRef();
                Special.ArmorType=Type;
                Special.Weight=W;
                Special.Grade=G;
                Special.Id=FrontierPersonalLoot::PvPId(Type,W);
                Special.Livery=FrontierPersonalLoot::PvPPaint;
                Special.RequiredLevel=Requirement(Special);
            }
        }
        Set.Sort([](const FFrontierItem& A,const FFrontierItem& B)
        {
            if (A.Slot()!=B.Slot()) return A.Slot()>B.Slot();
            return A.Id>B.Id;
        });
    }
    return Set;
}

int32 UFrontierCareer::EquippedAt(int32 Role,int32 Slot) const
{
    if (!Tracks.IsValidIndex(Role)) return INDEX_NONE;
    if (IndexedRevision!=Revision)
    {
        for (auto& List:Worn) List.Reset();
        for (auto& Sidearm:Sidearms) Sidearm=INDEX_NONE;
        for (int32 Index=0;Index<Items.Num();++Index)
            for (int32 R=0;R<ClassCount;++R)
            {
                if (Items[Index].IsEquipped(R)) Worn[R].Add(Index);
                if (Items[Index].IsSecondary(R)) Sidearms[R]=Index;
            }
        IndexedRevision=Revision;
    }
    for (int32 Index:Worn[Role]) if (Items[Index].Slot()==Slot) return Index;
    return INDEX_NONE;
}

bool UFrontierCareer::Inspect(int32 Role,const FFrontierItem& Pick,FFrontierClass& Base) const
{
    if (!Tracks.IsValidIndex(Role) || Base.Id!=Role || !Pick.FitsClass(Role)) return false;
    CalculateLoadout(Role,Base,INDEX_NONE,&Pick);
    return true;
}

void UFrontierCareer::GrantBreacherStarter()
{
    // Keep every existing item's index and preserve equipped/parked copy IDs.
    // At the hard serialization limit the campaign's default gun remains usable.
    if (Items.Num()>=32768) return;
    auto& Gun=Items.AddDefaulted_GetRef();
    Gun.Id=FrontierStash::Starters[5];
    Gun.InstanceId=TEXT("starter-5");
    Gun.RoleMask=1<<5;
    IndexedRevision=IndexedBuilds=-1;
}

bool UFrontierCareer::PrepareStash()
{
    using namespace FrontierStash;
    if (Catalog().IsEmpty() || Version < 1 || Version > CurrentVersion) return false;
    static_assert(ClassCount==FrontierUnity::ExportClassCount+1);
    // UE can omit a default-valued Version. Recognize old careers by their
    // shape instead. A sixth slot is appended only on a five-track read.
    bool bAddStarter=Tracks.Num()==FrontierUnity::ExportClassCount && Revision>0;
    if (bAddStarter)
    {
        for (const auto& Item:Items)
            if ((Item.RoleMask|Item.SideMask) & ~((1<<FrontierUnity::ExportClassCount)-1)) return false;
        if (!Studies.IsEmpty() && Studies.Num()!=FrontierUnity::ExportClassCount) return false;
        if (!Builds.IsEmpty() && Builds.Num()!=FrontierUnity::ExportClassCount*BuildsPerRole) return false;
        Tracks.AddDefaulted_GetRef().ClassId=FrontierUnity::ExportClassCount;
        if (!Studies.IsEmpty()) Studies.Add(0);
        if (!Builds.IsEmpty()) Builds.SetNum(ClassCount*BuildsPerRole);
    }
    if (Tracks.Num()!=ClassCount) return false;
    if (SiteLevels.IsEmpty() && Studies.IsEmpty() && !UnitySnapshot.IsEmpty())
    {
        if (!RestoreBase(UnitySnapshot)) return false;
        FrontierUnity::FSnapshot Legacy;
        if (Encounters.IsEmpty() && FrontierUnity::Read(UnitySnapshot,Legacy) && Legacy.Encounters.Num()==26)
        {
            Encounters=MoveTemp(Legacy.Encounters);
            Encounters.AddZeroed(16);
        }
    }
    const bool bWarehouseOrder=WorkSite==1;
    if (!PrepareBase()) return false;
    // SaveGameToMemory can omit fields identical to the class defaults. In a
    // pre-v4 file without a Version tag, UE supplies today's version instead.
    // Only the old empty shape can represent a v1 career without inventory.
    const bool EmptyLegacy=Version==CurrentVersion && Revision>0 && Materials.IsEmpty() &&
        Items.IsEmpty() && Shelves.IsEmpty() && Builds.IsEmpty() && UnitySnapshot.IsEmpty();
    if (Version == 1 || Revision == 0 || EmptyLegacy)
    {
        if (!Items.IsEmpty() || !Materials.IsEmpty()) return false;
        Materials.Init(0,6);
        bAddStarter=false;
        for (int32 Role=0; Role<ClassCount; ++Role)
        {
            auto& Item = Items.AddDefaulted_GetRef();
            Item.Id = Starters[Role];
            Item.InstanceId = FString::Printf(TEXT("starter-%d"),Role);
            Item.RoleMask = 1 << Role;
        }
        Version = CurrentVersion;
    }
    if (Shelves.IsEmpty() && Materials.Num()==6)
    {
        Shelves.Init(0,6);
        FrontierCargo::Settle(Items,Items.Num(),Shelves,Materials,bArmorNext,RackCapacity(),[](int32){});
    }
    for (auto& Item : Items)
    {
        Item.RequiredLevel=Requirement(Item);
        if (!Item.SourceMap) SeedLegacyItem(Item);
    }
    // Before v6 only the map+mode key recorded where a chest came from.
    // Recover that fact, not an inferred map for old independent inventory.
    for (auto& Pair:FirstRewards)
    {
        auto& Reward=Pair.Value;
        // Lift legacy solo/co-op templates in place, never owned items. Do
        // this before the early out for already seeded v6+ chest templates.
        if (Pair.Key>=0 && Pair.Key<DuelSlotBase && Pair.Key%4<int32(ERewardMode::PvP3))
            Reward.Grade=MissionGrade(RewardMap(Pair.Key),Reward.Grade);
        // Older arena chests had exactly one exclusive piece and no variant
        // field. Restore the original variant without changing its contents.
        if (Pair.Key<TrainingSlotBase && (Pair.Key>=DuelSlotBase || Pair.Key%4>=int32(ERewardMode::PvP3)) &&
            Reward.PvPVariant==INDEX_NONE && Reward.Models.Num()==1 && Reward.Models[0].StartsWith(TEXT("PVP-")))
            for (const auto& Item:Library(FrontierPersonalLoot::PvPGrade))
                if (Item.Id==Reward.Models[0]) { Reward.PvPVariant=Item.ArmorType; break; }
        if (Reward.SourceMap || Reward.BonusSeed) continue;
        Reward.SourceMap=RewardMap(Pair.Key);
        if (Pair.Key<DuelSlotBase && Pair.Key%4<int32(ERewardMode::PvP3))
            Reward.BonusSeed=NonzeroSeed(FCrc::StrCrc32(*ProfileId.ToString(EGuidFormats::Digits),uint32(Pair.Key)));
    }
    if (Version==2 || (Version==CurrentVersion && Builds.IsEmpty() && !UnitySnapshot.IsEmpty()))
    {
        FrontierUnity::FSnapshot Legacy;
        if (!UnitySnapshot.IsEmpty() && FrontierUnity::Read(UnitySnapshot,Legacy)) RestoreBuilds(Legacy);
    }
    // Also check unversioned assignments. Migration is idempotent and strictly
    // limited to legacy legal mounts, including inactive A/B/C presets.
    if (Revision>0 && !MigrateWeapons()) return false;
    if (bAddStarter) GrantBreacherStarter();
    PrepareCampaign();
    Version=CurrentVersion;
    // Completing a warehouse offline frees slots just like a live Store.
    // Check the source before moving any waiting deliveries onto the shelves.
    if (bWarehouseOrder && WorkSite==INDEX_NONE)
    {
        if (!ValidStash()) return false;
        FrontierCargo::Settle(Items,Items.Num(),Shelves,Materials,bArmorNext,RackCapacity(),[](int32){});
    }
    return true;
}

// v2/v3 and Unity allowed heavy guns for technicians and lasers for Titans.
// Retire only those assignments. Keep serials, upgrades, pending copies and
// assignments to other classes intact, including in inactive saved presets.
bool UFrontierCareer::MigrateWeapons()
{
    using namespace FrontierStash;
    if (Tracks.Num()!=ClassCount || Items.Num()>32768 || !ValidBuilds()) return false;
    for (const int32 Role:{3,4})
    {
        const int32 Bit=1<<Role;
        int32 Main=-1,Side=-1,Starter=-1;
        // Inspect only the active mounts and up to six saved serials. The
        // common path does not allocate a set of every spare in a large bag.
        TSet<FString> Retired,Assigned;
        if (!Builds.IsEmpty()) for (int32 Slot=0;Slot<BuildsPerRole;++Slot)
        {
            const auto& Serials=Builds[Role*BuildsPerRole+Slot].Serials;
            if (Serials.IsEmpty()) continue;
            if (!Serials[0].IsEmpty()) Assigned.Add(Serials[0]);
            if (!Serials[FFrontierBuildInfo::Side].IsEmpty()) Assigned.Add(Serials[FFrontierBuildInfo::Side]);
        }
        for (int32 N=0;N<Items.Num();++N)
        {
            const auto& Item=Items[N];
            if (Item.ArmorType>=0) continue;
            if (Starter<0 && !Item.bPending && Item.Grade==0 && Item.Id==Starters[Role]) Starter=N;
            const bool Primary=Item.IsEquipped(Role),Reserve=Item.IsSecondary(Role);
            if (!Primary && !Reserve && (Assigned.IsEmpty() || !Assigned.Contains(Item.InstanceId))) continue;
            const auto* D=Catalog().Find(Item.Id);
            if (!D) return false;
            if (D->Kind>=Module) continue;
            if (Primary || Reserve)
            {
                if (Item.bPending || (Primary && Reserve) || Item.RequiredLevel>Tracks[Role].Level ||
                    (Primary && Main>=0) || (Reserve && Side>=0)) return false;
                if (Primary) Main=N;
                else Side=N;
            }
            if (!Fits(Role,D->Kind) && LegacyFits(Role,D->Kind)) Retired.Add(Item.InstanceId);
        }
        if (Retired.IsEmpty()) continue;
        auto DefaultWeapon=[&]()
        {
            if (Starter<0 && Items.Num()<32768)
            {
                Starter=Items.Num();
                auto& NewGun=Items.AddDefaulted_GetRef();
                NewGun.Id=Starters[Role];
                NewGun.InstanceId=FString::Printf(TEXT("starter-v4-%d"),Role);
            }
            return Starter;
        };
        if (Side>=0 && Retired.Contains(Items[Side].InstanceId))
        {
            Items[Side].SideMask&=~Bit;
            Side=-1;
        }
        if (Main>=0 && Retired.Contains(Items[Main].InstanceId))
        {
            Items[Main].RoleMask&=~Bit;
            const int32 Next=Side>=0?Side:DefaultWeapon();
            if (Next>=0)
            {
                Items[Next].SideMask&=~Bit;
                Items[Next].RoleMask|=Bit;
            }
        }
        if (!Builds.IsEmpty()) for (int32 Slot=0;Slot<BuildsPerRole;++Slot)
        {
            auto& Serials=Builds[Role*BuildsPerRole+Slot].Serials;
            if (Serials.IsEmpty()) continue;
            auto& Other=Serials[FFrontierBuildInfo::Side];
            if (Retired.Contains(Other)) Other.Reset();
            if (!Retired.Contains(Serials[0])) continue;
            if (!Other.IsEmpty()) { Serials[0]=Other; Other.Reset(); }
            else
            {
                const int32 Next=DefaultWeapon();
                // A completely full legacy bag falls back to the class default.
                Serials[0]=Next>=0?Items[Next].InstanceId:FString();
            }
        }
    }
    IndexedRevision=IndexedBuilds=-1;
    return true;
}

bool UFrontierCareer::ValidStash() const
{
    using namespace FrontierStash;
    if (Premium < 0 || Fragments < 0 || Fragments >= 5 || Materials.Num() != 6 ||
        UnitySnapshot.Len() > FrontierUnity::MaxBytes || Items.Num() > 32768) return false;
    if (Shelves.Num()!=6) return false;
    for (int32 I=0;I<6;++I) if (Shelves[I]<0 || Materials[I]<Shelves[I]) return false;
    for (const auto& T : Tracks) if (!ValidTalents(T.Level,T.Talents)) return false;
    TSet<FString> Ids;
    int32 Masks[ArmorBase+6] = {};
    int32 Secondaries = 0;
    for (const auto& Item : Items)
    {
        if (Item.InstanceId.IsEmpty() || Item.InstanceId.Len() > 64 || Ids.Contains(Item.InstanceId) ||
            Item.ArmorType < -1 || Item.ArmorType > 5 || Item.Weight < 0 || Item.Weight > 2 ||
            Item.Grade < 0 || Item.Grade > 5 || Item.Stars < 0 || Item.Stars > 5 ||
            (Item.SourceMap && (!FrontierMissions::Playable(Item.SourceMap) || bool(Item.BonusSeed)!=HasBonuses(Item))) ||
            Item.SourceStage<0 || (Item.SourceStage && (Item.SourceMap!=SurvivalReward(Item.SourceStage).SourceMap ||
                Item.Id.StartsWith(TEXT("PVP-")))) ||
            Item.Rank < 0 || Item.Rank > 20 || Item.Fitting < 0 || Item.Fitting > 3 ||
            Item.RequiredLevel > 100 || Item.RequiredLevel != Requirement(Item)) return false;
        if (Item.Id.StartsWith(TEXT("PVP-")) &&
            (Item.Grade!=FrontierPersonalLoot::PvPGrade ||
             Item.Id!=FrontierPersonalLoot::PvPId(Item.ArmorType,Item.Weight))) return false;
        Ids.Add(Item.InstanceId);
        const int32 Slot = SlotOf(Item);
        const int32 WornMask = Item.RoleMask | Item.SideMask;
        if ((Item.bPending && WornMask) || Slot < 0 || (WornMask & ~((1<<ClassCount)-1)) || (Item.RoleMask & Item.SideMask) ||
            (Masks[Slot] & Item.RoleMask) || (Item.SideMask && Slot != 0) ||
            (Secondaries & Item.SideMask)) return false;
        Masks[Slot] |= Item.RoleMask;
        Secondaries |= Item.SideMask;
        for (int32 Role=0; Role<ClassCount; ++Role)
            if ((WornMask & (1<<Role)) && !Eligible(Item,Role,Tracks[Role].Level)) return false;
    }
    return true;
}

bool UFrontierCareer::CanEquip(int32 Role, int32 Index) const
{
    return !bReadOnly && Tracks.IsValidIndex(Role) && Items.IsValidIndex(Index) &&
        !Items[Index].bPending && !(Items[Index].IsEquipped(Role) && Items[Index].Slot()==0) &&
        FrontierStash::Eligible(Items[Index],Role,Tracks[Role].Level);
}

int32 UFrontierCareer::SecondaryAt(int32 Role) const
{
    if (!Tracks.IsValidIndex(Role)) return INDEX_NONE;
    EquippedAt(Role,INDEX_NONE);
    return Sidearms[Role];
}

bool UFrontierCareer::ToggleSecondary(int32 Role,int32 Index)
{
    if (!CanEquip(Role,Index) || Items[Index].Slot()!=0 || EquippedAt(Role,0)==INDEX_NONE) return false;
    const int32 Previous=SecondaryAt(Role), Bit=1<<Role;
    if (Previous!=INDEX_NONE) Items[Previous].SideMask&=~Bit;
    if (Previous!=Index) Items[Index].SideMask|=Bit;
    if (Store()) return true;
    Items[Index].SideMask&=~Bit;
    if (Previous!=INDEX_NONE) Items[Previous].SideMask|=Bit;
    return false;
}

bool UFrontierCareer::ToggleItem(int32 Role, int32 Index)
{
    if (!CanEquip(Role,Index)) return false;
    auto& Chosen = Items[Index];
    const int32 Bit = 1 << Role, Slot = FrontierStash::SlotOf(Chosen);
    const int32 Previous = Items.IndexOfByPredicate([=](const FFrontierItem& I)
        {return I.IsEquipped(Role) && FrontierStash::SlotOf(I) == Slot;});
    const bool WasSecondary = (Chosen.SideMask & Bit) != 0;
    if (Previous != INDEX_NONE) Items[Previous].RoleMask &= ~Bit;
    if (Previous != Index) Chosen.RoleMask |= Bit;
    if (WasSecondary)
    {
        Chosen.SideMask &= ~Bit;
        if (Previous != INDEX_NONE) Items[Previous].SideMask |= Bit;
    }
    if (Store()) return true;
    Chosen.RoleMask &= ~Bit;
    if (WasSecondary) Chosen.SideMask |= Bit;
    if (Previous != INDEX_NONE)
    {
        Items[Previous].RoleMask |= Bit;
        Items[Previous].SideMask &= ~Bit;
    }
    return false;
}

bool UFrontierCareer::ImportUnity(const FString& Body, FrontierUnity::FSnapshot* Out)
{
    using namespace FrontierStash;
    FrontierUnity::FSnapshot Parsed;
    if (!CanImportUnity() || !FrontierUnity::Read(Body,Parsed) || Parsed.Classes.Num()!=FrontierUnity::ExportClassCount) return false;
    // Build an independent transaction. No part of the current career changes on rejection.
    auto* Draft = NewObject<UFrontierCareer>();
    Draft->SlotBase = SlotBase;
    Draft->ProfileId = ProfileId;
    Draft->Tracks = Tracks;
    // Unity had an open choice of the original missions and no per-level run metrics.
    Draft->OriginalAccess=FMath::Max(OriginalAccess,FrontierMissions::Retired-1);
    Draft->Credits = Parsed.Credits;
    Draft->Premium = Parsed.Premium;
    Draft->Fragments = Parsed.Fragments;
    Draft->Materials = Parsed.Materials;
    Draft->UnitySnapshot = Body;
    if (Parsed.Encounters.Num()==26)
    {
        Draft->Encounters=Parsed.Encounters;
        Draft->Encounters.AddZeroed(16);
    }
    if (!Draft->RestoreBase(Body) || !Draft->PrepareBase()) return false;
    for (int32 I=0; I<Parsed.Classes.Num(); ++I)
    {
        auto& T = Draft->Tracks[I];
        T.Level = Parsed.Classes[I].Level;
        T.Experience = Parsed.Classes[I].Experience;
        T.Talents = Parsed.Classes[I].Talents;
    }
    for (const auto& Src : Parsed.Items)
    {
        // Unity has no persistent copy GUID. Use export position, not model, so two
        // identical copies in the source remain distinct through repeated saves.
        const int32 Index = Draft->Items.Num();
        auto& Dst = Draft->Items.AddDefaulted_GetRef();
        Dst.InstanceId = FString::Printf(TEXT("unity-%d"),Index);
        Dst.ArmorType = Src.ArmorType;
        Dst.Weight = Src.Weight;
        Dst.Id = Src.ArmorType >= 0 ? FString::Printf(TEXT("armor-%d-%d"),Src.ArmorType,Src.Weight) : Src.Id;
        if (Src.ArmorType < 0)
        {
            const auto* D = Catalog().Find(Src.Id);
            if (!D || (D->Kind == Module ? (Src.MainMask | Src.SideMask) != 0 : Src.ModuleMask != 0)) return false;
        }
        Dst.Grade = Src.Grade;
        Dst.Stars = Src.Stars;
        Dst.RoleMask = Src.MainMask | Src.ModuleMask;
        Dst.SideMask = Src.SideMask;
        Dst.bFavorite = Src.bFavorite;
        Dst.bPending = Src.bPending;
        Dst.Rank = Src.Rank;
        Dst.Fitting = Src.Fitting;
        Dst.Livery = Src.Livery;
        Dst.RequiredLevel = Requirement(Dst);
        SeedLegacyItem(Dst);
    }
    Draft->RestoreBuilds(Parsed);
    if (!Draft->MigrateWeapons()) return false;
    Draft->GrantBreacherStarter();
    if (!Draft->Store())
    {
        bReadOnly = Draft->bReadOnly;
        return false;
    }
    Revision = Draft->Revision;
    OriginalAccess=Draft->OriginalAccess;
    LoadedChecksum = Draft->LoadedChecksum;
    bLegacyOwner = Draft->bLegacyOwner;
    bRecovered = Draft->bRecovered;
    Credits = Draft->Credits;
    Premium = Draft->Premium;
    Fragments = Draft->Fragments;
    Materials = MoveTemp(Draft->Materials);
    Shelves=MoveTemp(Draft->Shelves);
    bArmorNext=Draft->bArmorNext;
    Items = MoveTemp(Draft->Items);
    Tracks = MoveTemp(Draft->Tracks);
    Builds = MoveTemp(Draft->Builds);
    Encounters=MoveTemp(Draft->Encounters);
    SiteLevels=MoveTemp(Draft->SiteLevels);
    SiteEpoch=Draft->SiteEpoch;
    WorkSite=Draft->WorkSite;
    WorkDueUtc=Draft->WorkDueUtc;
    Studies=MoveTemp(Draft->Studies);
    RaidWins=Draft->RaidWins;
    UnitySnapshot = MoveTemp(Draft->UnitySnapshot);
    if (Out) *Out = MoveTemp(Parsed);
    return true;
}

bool UFrontierCareer::RollLoot(int32 Role,int32 Level,int32 MapId,const TArray<int32>* Defeated,
    int32 Supplies,FFrontierMapReward& Reward) const
{
    using namespace FrontierStash;
    if (!Tracks.IsValidIndex(Role) || !FrontierMissions::Playable(MapId) || Supplies<0 || Supplies>46) return false;
    Reward.SourceMap=MapId;
    Reward.BonusSeed=NonzeroSeed(FGuid::NewGuid().A);
    EquippedAt(Role,INDEX_NONE);
    FrontierAffixes::FTotals WornLoot;
    for (int32 Index:Worn[Role])
        if (Items[Index].ArmorType>=0) WornLoot.Add(Bonuses(Items[Index]));
    const int32 Focus=FocusPercent+WornLoot.Points[FrontierAffixes::FocusChance];
    const int32 Gear=WornLoot.Points[FrontierAffixes::EquipmentChance];
    Reward.Materials.Init(0,6);
    int32 Threat=8;
    const auto Salvage=[&]()
    {
        const int32 Roll=FMath::RandRange(0,9999);
        const int32 Material=Roll<5400?0:Roll<7900?1:Roll<8900?2:Roll<9600?3:Roll<9890?4:5;
        ++Reward.Materials[Material];
    };
    // Each player already receives a separate chest. One unit per successful roll.
    for (int32 N=0;N<Supplies;++N) Salvage();
    Salvage(); // Guaranteed boss salvage.
    if (Defeated)
    {
        if (Defeated->Num()>1024) return false;
        for (int32 Id:*Defeated)
        {
            if (!FrontierEncounters::IsUnit(Id)) return false;
            const auto& Unit=FrontierEncounters::Unit(Id);
            if (Unit.Rank==3) return false;
            Threat+=Unit.Threat;
            if (MapId==1 || FMath::RandRange(0,99)<Unit.Material+WornLoot.Points[FrontierAffixes::SalvageChance]) Salvage();
        }
    }
    const int32 Extra=WornLoot.ChestCredits(FMath::RandRange(100,1000));
    if (Reward.Credits>MAX_int32-Extra) return false;
    Reward.Credits+=Extra;
    Reward.Premium=FMath::RandRange(0,99)<5?FMath::RandRange(1,5):0;

    Reward.Grade=Tier(FMath::RandRange(0,9999),MapId,Level,Threat);
    const int32 Chance = Bonus(15,Threat);
    const auto Equipment=FrontierPersonalLoot::RollGear();
    if (Equipment.Armor)
    {
        const int32 Type = FMath::RandRange(0,5);
        const int32 Weight = FMath::RandRange(0,99)<Focus ? ArmorWeights[Role] : FMath::RandRange(0,2);
        Reward.Models.Add(FString::Printf(TEXT("armor-%d-%d"),Type,Weight));
    }
    const auto Draw = [&](bool bModule)
    {
        const bool Targeted=!bModule && FMath::RandRange(0,99)<Focus;
        TArray<const FDefinition*> Pool;
        for (const auto& Entry : Catalog())
        {
            const auto& D = Entry.Value;
            if (bModule ? D.Kind==Module : D.bPlayable && (!Targeted || Fits(Role,D.Kind)))
                Pool.Add(&D);
        }
        if (Pool.IsEmpty()) return false;
        Reward.Models.Add(Pool[FMath::RandHelper(Pool.Num())]->Id);
        return true;
    };
    if (Equipment.Weapon && !Draw(false)) return false;
    if (FMath::RandRange(0,99)<8 + (Chance*7+7)/15 + Gear && !Draw(true)) return false;
    const auto Aid=FrontierFirstAid::Open([](int A,int B){return FMath::RandRange(A,B);});
    Reward.Small=Aid.Small;
    Reward.Large=Aid.Large;
    return true;
}

namespace
{
    const FFrontierItem* RewardModel(int32 Grade,const FString& Id)
    {
        if (Grade<0 || Grade>5 || Id.IsEmpty() || Id.Len()>64) return nullptr;
        // Library has stable read-only entries after the initial sort.
        static TMap<FString,const FFrontierItem*> ByGrade[6];
        auto& Index=ByGrade[Grade];
        if (Index.IsEmpty())
            for (const auto& Entry:UFrontierCareer::Library(Grade)) Index.Add(Entry.Id,&Entry);
        const auto* Found=Index.FindRef(Id);
        return Found && Id.Equals(Found->Id,ESearchCase::CaseSensitive)?Found:nullptr;
    }
}

bool UFrontierCareer::ValidRewards() const
{
    if (FirstRewards.Num()>2*FrontierMissions::Count+6*FrontierPersonalLoot::ArenaCount) return false;
    for (const auto& Entry:FirstRewards)
    {
        const bool Training=Entry.Key>=TrainingSlotBase;
        const int32 Key=Training?Entry.Key-TrainingSlotBase:Entry.Key;
        const int32 Map=RewardMap(Entry.Key);
        const bool Arena=Key>=DuelSlotBase || Key%4>=int32(ERewardMode::PvP3);
        const auto& R=Entry.Value;
        const bool LegacyTraining=Training && R.PvPVariant==INDEX_NONE;
        const bool Exclusive=Arena && !LegacyTraining;
        if (Exclusive ? !FrontierPersonalLoot::IsPvPIndex(R.PvPVariant) : R.PvPVariant!=INDEX_NONE) return false;
        if (Arena)
        {
            if (Map<1 || Map>FrontierPersonalLoot::ArenaCount || R.SourceMap!=(LegacyTraining?1:ArenaPowerMap(Map)) ||
                R.BonusSeed || R.Models.Num()>2 || R.Grade!=FrontierPersonalLoot::PvPGrade || R.XP || R.Credits ||
                R.Premium || R.Small || R.Large || !R.Materials.IsEmpty()) return false;
        }
        else
        {
            if (Training || !FrontierMissions::Playable(Map) || R.SourceMap!=Map || !R.BonusSeed ||
                R.Grade<0 || R.Grade>5 || R.Grade!=FrontierStash::MissionGrade(Map,R.Grade) ||
                R.XP<0 || R.Credits<100 || R.Premium<0 || R.Premium>5 ||
                (R.Small && (R.Small<3 || R.Small>5)) || R.Large<0 || R.Large>2 ||
                R.Materials.Num()!=6 || R.Models.Num()>3) return false;
            int64 Total=0;
            for (int32 Amount:R.Materials)
            {
                if (Amount<0) return false;
                Total+=Amount;
            }
            if (Total<1 || Total>1024+46+1) return false;
        }
        bool Armor=false,Weapon=false,Module=false;
        for (const FString& Id:R.Models)
        {
            const auto* Model=RewardModel(R.Grade,Id);
            if (!Model) return false;
            if (Model->ArmorType>=0)
            {
                if (Armor || Id.StartsWith(TEXT("PVP-"))!=Exclusive ||
                    (Exclusive && Model->ArmorType!=R.PvPVariant)) return false;
                Armor=true;
                continue;
            }
            const auto* D=FrontierStash::Catalog().Find(Id);
            if (!D) return false;
            if (D->Kind==FrontierStash::Module)
            {
                if (Arena || Module) return false;
                Module=true;
            }
            else
            {
                if (Weapon || !D->bPlayable) return false;
                Weapon=true;
            }
        }
    }
    return true;
}

bool UFrontierCareer::GrantModels(const FFrontierMapReward& Reward)
{
    if (Reward.Models.Num()>3) return false;
    TArray<FFrontierItem,TInlineAllocator<3>> NewGear;
    int32 Recycled=0;
    for (const FString& Id:Reward.Models)
    {
        const auto* Model=RewardModel(Reward.Grade,Id);
        if (!Model) return false;
        FFrontierItem Item=*Model;
        Item.bPending=true;
        Item.Stars=Reward.Grade>=3 ? 1 : 0;
        Item.SourceMap=Reward.SourceMap;
        if (FrontierStash::HasBonuses(Item))
            Item.BonusSeed=FrontierStash::NonzeroSeed(FCrc::StrCrc32(*Id,Reward.BonusSeed));
        Item.InstanceId=FGuid::NewGuid().ToString(EGuidFormats::Digits);
        // Only new rolls pass the filter. Never scan an owned copy for
        // removal, modify a saved chest, or retry a discard after loading.
        if (CanAutoRecycle(Item) && Materials.IsValidIndex(Item.Grade) &&
            Materials[Item.Grade]<=MAX_int32-(Recycled+1)*FrontierRecycle::Units)
            ++Recycled;
        else NewGear.Add(MoveTemp(Item));
    }
    if (Items.Num()>32768-NewGear.Num()) return false;
    for (auto& Item:NewGear) Items.Add(MoveTemp(Item));
    if (Recycled) Materials[Reward.Grade]+=Recycled*FrontierRecycle::Units;
    RecycledAtGrant=Recycled;
    return true;
}

bool UFrontierCareer::ApplyLoot(const FFrontierMapReward& Reward)
{
    if (Reward.Credits<0 || Credits>MAX_int32-Reward.Credits ||
        Reward.Premium<0 || Premium>MAX_int32-Reward.Premium ||
        Materials.Num()!=6 || Reward.Materials.Num()!=6) return false;
    Credits+=Reward.Credits;
    Premium+=Reward.Premium;
    for (int32 I=0;I<6;++I)
    {
        const int32 Amount=Reward.Materials[I];
        if (Amount<0 || Materials[I]>MAX_int32-Amount) return false;
        Materials[I]+=Amount;
    }
    // Every chest includes one fragment. The automatic exchange happens on
    // the profile, never inside a reward that can be replayed.
    if (++Fragments==5)
    {
        if (Materials[5]==MAX_int32) return false;
        ++Materials[5];
        Fragments=0;
    }
    return FrontierFirstAid::Add(SmallLeft,SmallRight,LargeKits,{Reward.Small,Reward.Large}) &&
        GrantModels(Reward);
}

TArray<int32> UFrontierCareer::SortedItems(int32 Role, int32 Filter, int32 Sort, bool bFit, bool bEnglish, int32 Rarity, int32 CatalogGrade, int32 SlotFilter) const
{
    using namespace FrontierStash;
    TArray<int32> Result;
    if (!Tracks.IsValidIndex(Role)) return Result;
    const auto& Source=CatalogGrade<0?Items:Library(CatalogGrade);
    TArray<FString> Names;
    if (Sort==2) Names.SetNum(Source.Num());
    for (int32 I=Source.Num()-1;I>=0;--I)
    {
        const FFrontierItem& Pick=Source[I];
        const int32 Mount=SlotOf(Pick);
        if (Pick.bPending || (bFit && !Pick.FitsClass(Role)) || (Filter==1 && Mount!=0)
            || (Filter==2 && Pick.ArmorType<0) || (Filter==3 && (Mount<=0 || Mount>10))
            || (Filter==4 && !Pick.IsEquipped(Role) && !Pick.IsSecondary(Role)) || (Filter==5 && !Pick.bFavorite)
            || (Filter==6 && (Mount<11 || Mount>=ArmorBase))
            || (SlotFilter>=0 && SlotFilter!=Mount) || (Rarity>=0 && Pick.Grade!=Rarity)) continue;
        Result.Add(I);
        if (Sort==2) Names[I]=Pick.Label(bEnglish);
    }
    if (Sort>0) Result.StableSort([&](int32 A,int32 B)
    {
        const FFrontierItem& L=Source[A];
        const FFrontierItem& R=Source[B];
        if (Sort==2) return Names[A].Compare(Names[B],ESearchCase::IgnoreCase)<0;
        if (Sort==3) return L.RequiredLevel<R.RequiredLevel;
        if (L.Grade!=R.Grade) return L.Grade>R.Grade;
        if (L.Stars!=R.Stars) return L.Stars>R.Stars;
        return L.Rank>R.Rank;
    });
    return Result;
}

FString UFrontierCareer::DescribeArmorSet(int32 Role,const FFrontierBuildInfo& Kit,bool English) const
{
    using namespace FrontierStash;
    if (!Tracks.IsValidIndex(Role) || (Kit.bSaved && !Kit.Ready())) return {};
    int32 Counts[6]={};
    auto CountPiece=[&](int32 Index)
    {
        if (Items.IsValidIndex(Index) && Items[Index].ArmorType>=0) ++Counts[Items[Index].Grade];
    };
    if (Kit.bSaved) for (int32 Index:Kit.Equipment) CountPiece(Index);
    else for (int32 N=0;N<6;++N) CountPiece(EquippedAt(Role,ArmorBase+N));

    FString Summary;
    int32 Most=0;
    float Health=0.f;
    for (int32 Grade=0;Grade<6;++Grade)
    {
        const int32 Count=Counts[Grade];
        Most=FMath::Max(Most,Count);
        if (Count<2) continue;
        if (!Summary.IsEmpty()) Summary+=TEXT("   +   ");
        Summary+=FString::Printf(TEXT("%s %d/6"),SetNames[Grade],Count);
        Health+=SetBonus(Role,Count).Health;
    }
    if (Summary.IsEmpty()) Summary=English?TEXT("Matching armor"):TEXT("Elementy jednego zestawu");
    const auto Pair=SetBonus(Role,2), Four=SetBonus(Role,4), Full=SetBonus(Role,6);
    Summary+=Most<2?TEXT("   |   2/6   "):TEXT("   |   ");
    Summary+=FString::Printf(TEXT("+%d%% HP"),FMath::RoundToInt(100.f*(Most<2?Pair.Health:Health)));
    Summary+=Most<4?TEXT("   |   4/6   "):TEXT("   •   ");
    Summary+=FString::Printf(TEXT("−%d%% %s"),FMath::RoundToInt(100.f*(1.f-Four.Incoming)),
        English?TEXT("damage taken"):TEXT("otrzymywanych obrażeń"));
    Summary+=Most<6?TEXT("   |   6/6   "):TEXT("   •   ");
    Summary+=FString::Printf(TEXT("+%d%% %s"),FMath::RoundToInt(100.f*(Full.Damage-1.f)),
        English?TEXT("damage"):TEXT("obrażeń"));
    if (Full.Cooldown<1.f)
        Summary+=FString::Printf(TEXT(", −%d%% %s"),FMath::RoundToInt(100.f*(1.f-Full.Cooldown)),
            English?TEXT("cooldown"):TEXT("czasu odnowienia"));
    return Summary;
}

void UFrontierCareer::ApplyLoadout(int32 Role, FFrontierClass& Pilot) const
{
    CalculateLoadout(Role,Pilot,INDEX_NONE);
}

bool UFrontierCareer::PreviewLoadout(int32 Role,int32 Item,FFrontierClass& Base) const
{
    if (Base.Id!=Role || !Tracks.IsValidIndex(Role) || !Items.IsValidIndex(Item)
        || !FrontierStash::Eligible(Items[Item],Role,Tracks[Role].Level)) return false;
    CalculateLoadout(Role,Base,Item);
    return true;
}

void UFrontierCareer::CalculateLoadout(int32 Role, FFrontierClass& Pilot, int32 Preview,const FFrontierItem* InspectItem,
    const FFrontierBuildInfo* Kit) const
{
    using namespace FrontierStash;
    if (!Tracks.IsValidIndex(Role) || Role != Pilot.Id) return;
    const FDefinition* Base = Catalog().Find(Starters[Role]);
    if (!Base) return;
    const int32 Talents=Kit?Kit->Talents:Tracks[Role].Talents;
    Pilot.TalentMask=Talents;
    const auto Colony=GetColony();
    FrontierBase::Apply(Pilot,Role,Talents,Colony);
    // Normalize against the class's baked starting DPS; magazine/reload changes
    // are already simulated by UE, and must not also be baked into the cadence.
    const auto Cadence = [](const FDefinition& D) { return FMath::Clamp(FMath::Sqrt(D.Rate/6.f),.55f,1.35f); };
    const auto Power = [](const FDefinition& D) { return FMath::Clamp(1.f+(D.Damage*D.Rate-132.f)/760.f,.9f,1.14f); };
    int32 Sets[6] = {};
    float Incoming = 1.f, Health = 1.f, Interval = 1.f;
    float Modules[ArmorBase] = {};
    FrontierAffixes::FTotals Affixes;
    EquippedAt(Role,INDEX_NONE);
    const int32 SlotPreview=InspectItem?InspectItem->Slot():Items.IsValidIndex(Preview)?SlotOf(Items[Preview]):INDEX_NONE;
    TArray<int32,TInlineAllocator<24>> Selected;
    if (Kit) Selected.Append(Kit->Equipment);
    else for (int32 Index:Worn[Role])
        if (SlotPreview==INDEX_NONE || SlotOf(Items[Index])!=SlotPreview) Selected.Add(Index);
    if (InspectItem) Selected.Add(INDEX_NONE);
    else if (SlotPreview!=INDEX_NONE && !Items[Preview].IsEquipped(Role))
    {
        const int32 Next=Selected.IndexOfByPredicate([Preview](int32 Id){return Id>Preview;});
        Selected.Insert(Preview,Next==INDEX_NONE?Selected.Num():Next);
    }
    for (int32 Index:Selected)
    {
        const auto& Item=Index==INDEX_NONE?*InspectItem:Items[Index];
        const int32 Stars = FMath::Max(0,Item.Stars-1);
        const float MapScale=FrontierAffixes::Scale(Item.SourceMap);
        Affixes.Add(Bonuses(Item));
        if (Item.ArmorType >= 0)
        {
            ++Sets[Item.Grade];
            const float Mass = Item.Weight == 1 ? -1.f : Item.Weight == 2 ? 1.f : 0.f;
            Incoming -= MapScale*.01f*(1.f + .5f*(Mass+Item.Grade+Stars) + .1f*Item.Rank + (Item.Fitting == 1 ? .8f : 0.f));
            Health += Item.Fitting == 2 ? .02f : 0.f;
            Interval += .01f*(Mass - (Item.Fitting == 3 ? 1.f : 0.f));
            continue;
        }
        const auto* D = Catalog().Find(Item.Id);
        if (!D) continue;
        if (D->Kind == Module)
        {
            Modules[D->Slot] = MapScale*(.05f + .01f*(Item.Grade+Stars));
            continue;
        }
        Pilot.Weapon = Item.Id;
        Pilot.Capacity = D->Capacity;
        Pilot.Reload = D->Reload;
        Pilot.Range = D->Range;
        const float Speed = Cadence(*D)/Cadence(*Base);
        Pilot.Rate *= Speed * (Item.Fitting == 2 ? 1.09f : Item.Fitting == 3 ? 1.04f : 1.f);
        Pilot.Hit *= MapScale*(Power(*D)/Power(*Base))/Speed;
        Pilot.Hit *= (1.f+.08f*Item.Grade+.1f*Stars)*(1.f+.015f*Item.Rank)*
            (Item.Fitting == 1 ? 1.075f : Item.Fitting == 3 ? 1.04f : 1.f);
    }
    for (int32 Count : Sets)
    {
        const auto Effect=SetBonus(Role,Count);
        Health += Effect.Health;
        Incoming *= Effect.Incoming;
        Pilot.Hit *= Effect.Damage;
        Pilot.Cooldown *= Effect.Cooldown;
    }
    Pilot.HP *= Health;
    if (Incoming != 1.f) Pilot.Armor = 100.f-(100.f-Pilot.Armor)*Incoming;
    Pilot.Reload *= Interval;
    Pilot.Reload*=FrontierBase::ReloadScale(Role,Talents,Colony);
    const auto* Gun = Catalog().Find(Pilot.Weapon);
    const float StartRange = Pilot.Range;
    float Accuracy = Gun ? Gun->Accuracy : 100.f;
    for (int32 Slot = 1; Slot < ArmorBase; ++Slot)
    {
        const float Scale = Modules[Slot];
        if (!Scale) continue;
        switch (Slot)
        {
        case 2: Pilot.Range *= 1.f+Scale; break;
        case 3: Pilot.Capacity += FMath::CeilToInt(Pilot.Capacity*Scale*2.f); break;
        case 4: case 8: Pilot.Reload *= 1.f-Scale; break;
        case 5: case 9: Pilot.Hit *= 1.f+Scale; break;
        case 10: Pilot.Rate *= 1.f+Scale; break;
        default: Accuracy += (100.f-Accuracy)*Scale*2.f; Pilot.Range *= 1.f+Scale*.5f; break;
        }
    }
    if (Gun && StartRange > 0) Pilot.Hit *= 1.f+.35f*(Pilot.Range/StartRange-1.f)+.005f*(Accuracy-Gun->Accuracy);
    Affixes.Apply(Pilot);
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierStashTest, "Frontier.Data.Stash",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierStashTest::RunTest(const FString&)
{
    using namespace FrontierStash;
    int32 Counts[6] = {};
    for (int32 Roll=0; Roll<10000; ++Roll) ++Counts[Tier(Roll,1,1,8)];
    TestTrue(TEXT("All six boss tiers on the first map"), Counts[0] == 1900 &&
        Counts[1] == 5252 && Counts[2] == 1700 && Counts[3] == 780 && Counts[4] == 302 && Counts[5] == 66);
    TestTrue(TEXT("No level or map caps"), Tier(9999,1,1,8)==5 && Tier(0,1,100,8)==0);
    TestEqual(TEXT("Catalog size"), Catalog().Num(),276);
    int32 PlayableCount=0;
    for (const auto& Model : FrontierArsenal::Designs)
    {
        const auto* D=Catalog().Find(ANSI_TO_TCHAR(Model.Id));
        TestTrue(TEXT("Registered model and category"),D && D->Kind==Model.Kind &&
            D->Slot==0 && D->bPlayable==PlayableKind(Model.Kind));
        if (D && D->bPlayable) ++PlayableCount;
    }
    TestEqual(TEXT("Only active weapon categories enter chests"),PlayableCount,60);
    for (int32 G=0;G<6;++G)
    {
        const int32 PvPVariants=G==FrontierPersonalLoot::PvPGrade?3*FrontierPersonalLoot::PvPCount:0;
        TestEqual(TEXT("Complete gear and armor catalog"),UFrontierCareer::Library(G).Num(),294+PvPVariants);
        for (const auto& Entry:UFrontierCareer::Library(G))
        {
            TestTrue(TEXT("Catalog is never owned"),Entry.InstanceId.IsEmpty() && Entry.Grade==G);
            if (Entry.Slot()!=0) continue;
            const auto* Model=FrontierArsenal::Find(TCHAR_TO_UTF8(*Entry.Id));
            TestTrue(TEXT("Weapon has a 3D design and grade gate"),Model && Entry.RequiredLevel==Levels[G]);
            if (!Model) continue;
            for (int32 R=0;R<RoleCount;++R)
                TestEqual(TEXT("Weapon class restriction"),Entry.FitsClass(R),Model->Kind==WeaponKinds[R]);
        }
    }
    const FString Base = FString(TEXT("FrontierStashQA_")) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A = Base + TEXT("_A"), B = Base + TEXT("_B");
    const FString JournalSlot=Base+TEXT("_Journal");
    if (UGameplayStatics::DoesSaveGameExist(A,0) || UGameplayStatics::DoesSaveGameExist(B,0) ||
        UGameplayStatics::DoesSaveGameExist(JournalSlot,0))
    {
        AddError(TEXT("Temporary stash exists"));
        return false;
    }
    const FString Fixture = TEXT(R"json({
        "format":"Frontier.Unity","version":1,"preferences":{"view":2,"swap":true},
        "talents":[1,0,0,0,0],
        "career":{"classes":[{"level":2,"experience":5},{"level":1,"experience":0},
            {"level":1,"experience":0},{"level":1,"experience":0},{"level":1,"experience":0}],
            "stock":{"credits":30,"premium":2,"materials":[7,0,0,0,0,0],"armor":[0,1,0,0,0,0],
                "antimatterFragments":4,"outfits":[{"type":3,"weight":2,"roles":16,"grade":1,"stars":0}]}},
        "gear":{"active":0,"role":4,"activePresets":[0,0,0,0,1],"items":[
            {"id":"Cyclone","grade":1,"stars":0,"mainMask":16,"sideMask":0,"moduleMask":0},
            {"id":"Cyclone","grade":1,"stars":0,"mainMask":512,"sideMask":0,"moduleMask":0},
            {"id":"Cyclone","grade":2,"stars":0,"mainMask":0,"sideMask":0,"moduleMask":0},
            {"id":"Magazine-002","grade":0,"stars":0,"mainMask":0,"sideMask":0,"moduleMask":16}]}
    })json");
    const FString Memory=TEXT("FrontierCareer_FrontierMenuTest");
    // A real legacy generation may have omitted Version because its value
    // matched the old class default. Reproduce the load with today's default.
    auto* NoTag=UFrontierCareer::ReadSlot(Memory);
    if (NoTag->Items.Num()!=6) return false;
    NoTag->Tracks.SetNum(5);
    NoTag->Items.SetNum(5);
    NoTag->Revision=8;
    NoTag->Items[3].Id=TEXT("Atlas");
    NoTag->Items[3].Rank=5;
    NoTag->Builds.SetNum(15);
    auto& Parked=NoTag->Builds[11].Serials;
    Parked.SetNum(FFrontierBuildInfo::Mounts);
    Parked[0]=NoTag->Items[4].InstanceId;
    TArray<uint8> Encoded;
    if (!TestTrue(TEXT("Encode unversioned assignments in memory"),UGameplayStatics::SaveGameToMemory(NoTag,Encoded)))
        return false;
    auto* Upgraded=Cast<UFrontierCareer>(UGameplayStatics::LoadGameFromMemory(Encoded));
    TestTrue(TEXT("Legacy mounts survive a missing version tag and migrate once"),
        Upgraded && Upgraded->Version==UFrontierCareer::CurrentVersion &&
        Upgraded->PrepareStash() && Upgraded->Valid() && Upgraded->Revision==8 &&
        Upgraded->Items.Num()==7 && Upgraded->Items[3].Id==TEXT("Atlas") && Upgraded->Items[3].Rank==5 &&
        !Upgraded->Items[3].RoleMask && Upgraded->EquippedAt(3,0)==5 && Upgraded->InspectBuild(3,2).bActive &&
        Upgraded->PrepareStash() && Upgraded->Items.Num()==7 && Upgraded->InspectBuild(3,2).bActive &&
        Upgraded->EquippedAt(5,0)==6 && Upgraded->Builds.Num()==18);
    auto* Converted=UFrontierCareer::ReadSlot(Memory);
    const FString Shared=Fixture.Replace(TEXT("\"mainMask\":16"),TEXT("\"mainMask\":24"));
    TestTrue(TEXT("Formerly shared Unity heavy stays with Titan and adds a single Technician laser"),
        Converted->ImportUnity(Shared) && Converted->Items.Num()==7 &&
        Converted->Items[0].RoleMask==16 && Converted->Items[5].Id==TEXT("Spectra") &&
        Converted->EquippedAt(3,0)==5 && Converted->InspectBuild(3,0).bActive &&
        Converted->PrepareStash() && Converted->Items.Num()==7 && Converted->EquippedAt(5,0)==6);
    auto* Sets=UFrontierCareer::ReadSlot(Memory);
    for (int32 N=0;N<6;++N)
    {
        auto& Piece=Sets->Items.AddDefaulted_GetRef();
        Piece.ArmorType=N;
        Piece.Weight=2;
        Piece.RoleMask=56;
        Piece.Id=FString::Printf(TEXT("armor-%d-2"),N);
        Piece.InstanceId=FString::Printf(TEXT("gear-%d"),N);
    }
    for (int32 Role:{3,4,5})
    {
        FFrontierClass Live;
        Live.Id=Role; Live.Weapon=Starters[Role]; Live.Hit=100; Live.HP=100; Live.Cooldown=30;
        auto Proposed=Live;
        TestTrue(TEXT("Save armor set"),Sets->ChangeBuild(Role,0,UFrontierCareer::SaveBuild,Sets->Revision));
        const auto Kit=Sets->InspectBuild(Role,0,&Proposed);
        Sets->ApplyLoadout(Role,Live);
        TestTrue(TEXT("A full heavy set affects support and damage builds differently"),
            Kit.bActive && Kit.Armor==6 && FMath::IsNearlyEqual(Live.HP,105.f,.001f) &&
            FMath::IsNearlyEqual(Live.Armor,13.55f,.001f) &&
            FMath::IsNearlyEqual(Live.Hit,Role==3?106.f:112.f,.001f) &&
            FMath::IsNearlyEqual(Live.Cooldown,Role==3?26.4f:30.f,.001f) &&
            Live.Hit==Proposed.Hit && Live.Cooldown==Proposed.Cooldown &&
            Sets->DescribeArmorSet(Role,Kit,true).Contains(TEXT("Vega 6/6")) &&
            Sets->DescribeArmorSet(Role,Kit,true).Contains(TEXT("cooldown"))==(Role==3));
    }
    auto* Breacher=UFrontierCareer::ReadSlot(Memory);
    if (!TestTrue(TEXT("Breach is available at level one"),Breacher->Items.Num()==6 &&
        Breacher->EquippedAt(5,0)==5 && Breacher->Items[5].Id==TEXT("Breach") &&
        Breacher->Items[5].RequiredLevel==1)) return false;
    for (int32 I=0;I<5;++I)
        TestTrue(TEXT("Both mounts require shotguns"),!Breacher->ToggleItem(5,I) &&
            !Breacher->ToggleSecondary(5,I) && !Breacher->ToggleSecondary(I,5));
    for (int32 Weight=0;Weight<3;++Weight)
    {
        FFrontierItem ArmorTest;
        ArmorTest.ArmorType=1;
        ArmorTest.Weight=Weight;
        TestEqual(TEXT("Heavy armor only"),ArmorTest.FitsClass(5),Weight==2);
    }
    auto& ReserveGun=Breacher->Items.AddDefaulted_GetRef();
    ReserveGun.Id=TEXT("Tremor");
    ReserveGun.InstanceId=TEXT("test-shotgun");
    Breacher->Tracks[5].Level=30;
    TestTrue(TEXT("Train buckshot to unlock faster reload"),Breacher->Train(5,3) &&
        !Breacher->Train(5,4) && Breacher->Train(5,3) && Breacher->Train(5,4) && Breacher->ToggleSecondary(5,6));
    FFrontierClass Breaker;
    Breaker.Id=5; Breaker.Weapon=TEXT("Breach"); Breaker.Hit=100; Breaker.Rate=2.4f;
    auto Spare=Breaker;
    Breacher->ApplyLoadout(5,Breaker);
    TestTrue(TEXT("Shotgun reload perk works on both guns and previews"),
        FMath::IsNearlyEqual(Breaker.Reload,1.83f*.95f,.0001f) &&
        FMath::IsNearlyEqual(Breaker.Hit,108.f,.001f) &&
        Breacher->PreviewLoadout(5,6,Spare) && FMath::IsNearlyEqual(Spare.Reload,2.34f*.95f,.0001f));
    auto* Pilot = UFrontierCareer::ReadSlot(Base);
    TestFalse(TEXT("Reject unknown models"), Pilot->ImportUnity(Fixture.Replace(TEXT("Cyclone"),TEXT("Unknown"))));
    TestTrue(TEXT("Failed import leaves account fresh"), Pilot->CanImportUnity() && Pilot->Items.Num()==6 &&
        !UGameplayStatics::DoesSaveGameExist(A,0));
    FrontierUnity::FSnapshot Next;
    TestTrue(TEXT("Import once and return settings"), Pilot->ImportUnity(Fixture,&Next) && Next.View == 2 && Next.bSwap);
    auto* Reloaded = UFrontierCareer::ReadSlot(Base);
    TestFalse(TEXT("Reject second import"), Reloaded->ImportUnity(Fixture));
    TestTrue(TEXT("Parked Unity A and active B both reference the right physical copy"),
        Reloaded->InspectBuild(4,0).MainIndex==1 && Reloaded->InspectBuild(4,1).MainIndex==0 &&
        Reloaded->InspectBuild(4,1).bActive && !Reloaded->InspectBuild(4,2).bSaved);
    auto* Old=UFrontierCareer::ReadSlot(Base);
    Old->Version=2;
    Old->Builds.Reset();
    TestTrue(TEXT("Recover Unity presets from a v2 career without writing it"),
        Old->PrepareStash() && Old->InspectBuild(4,0).MainIndex==1 && Old->InspectBuild(4,1).bActive &&
        Old->Revision==1 && Old->Valid());
    TestTrue(TEXT("Identity survives reload"), Reloaded->Items.Num()==6 && Pilot->Items.Num()==6 &&
        Reloaded->Items[0].InstanceId == Pilot->Items[0].InstanceId &&
        Reloaded->Items[0].InstanceId != Reloaded->Items[1].InstanceId && Reloaded->UnitySnapshot == Fixture);
    TestTrue(TEXT("Imported rank, talent and funds"), Reloaded->Tracks[0].Talents==1 &&
        Reloaded->Tracks[0].Experience==5 && Reloaded->GetCredits()==30 && Reloaded->GetPremium()==2);
    TestFalse(TEXT("Class lock"), Reloaded->ToggleItem(0,0));
    TestFalse(TEXT("Level lock"), Reloaded->ToggleItem(4,2));
    TestFalse(TEXT("Technician rejects heavy primary"), Reloaded->ToggleItem(3,0));
    TestTrue(TEXT("Replacing primary only affects selected role"), Reloaded->ToggleItem(4,1) &&
        Reloaded->Items[0].RoleMask == 0 && Reloaded->Items[1].RoleMask == 16);
    TestTrue(TEXT("Stale writes roll back equipment"), !Pilot->ToggleItem(4,1) &&
        Pilot->Items.Num() == 6 && Pilot->Items[0].RoleMask == 16 && !Pilot->Items[1].RoleMask);
    auto* Fresh = UFrontierCareer::ReadSlot(Base);
    FFrontierClass Titan;
    Titan.Id=4; Titan.Weapon=TEXT("Cyclone"); Titan.Hit=100; Titan.Armor=30; Titan.HP=100;
    FFrontierClass Before=Titan, Preview=Titan;
    const auto Armor=Fresh->SortedItems(4,2,1,true,false);
    TestTrue(TEXT("Filter preserves source index"),Armor.Num()==1 && Armor[0]==4);
    TestEqual(TEXT("Weapon copies stay distinct"),Fresh->SortedItems(4,1,2,false,true).Num(),4);
    TestFalse(TEXT("Locked comparison rejected"),Fresh->PreviewLoadout(4,2,Preview));
    TestTrue(TEXT("Read-only preview"),Fresh->PreviewLoadout(4,4,Preview) && Fresh->Items[4].IsEquipped(4));
    Fresh->ApplyLoadout(4,Titan);
    const auto* Gun = Catalog().Find(TEXT("Cyclone"));
    TestTrue(TEXT("Weapon, module and armor modify runtime stats"), Gun && Titan.Capacity > Gun->Capacity &&
        FMath::IsNearlyEqual(Titan.Hit,108.f,.001f) && Titan.Armor > 30.f);
    TestTrue(TEXT("Unequip armor"), Fresh->ToggleItem(4,4) && !Fresh->Items[4].IsEquipped(4));
    Fresh->ApplyLoadout(4,Before);
    TestTrue(TEXT("Preview matches actual swap"),FMath::IsNearlyEqual(Before.Armor,Preview.Armor)
        && FMath::IsNearlyEqual(Before.Hit,Preview.Hit) && Before.Armor<Titan.Armor);
    TestFalse(TEXT("Do not remove the primary"),Fresh->ToggleItem(4,1));
    TestFalse(TEXT("Primary cannot occupy two slots"),Fresh->ToggleSecondary(4,1));
    TestFalse(TEXT("Modules cannot be secondary"),Fresh->ToggleSecondary(4,3));
    TestFalse(TEXT("Locked secondary"),Fresh->ToggleSecondary(4,2));
    TestTrue(TEXT("Sidearm respects specialization"),Fresh->ToggleSecondary(4,0) && Fresh->SecondaryAt(4)==0 &&
        !Fresh->Items[0].IsEquipped(3) && !Fresh->ToggleSecondary(3,0));
    TestTrue(TEXT("Filter counts secondary"),Fresh->SortedItems(4,4,0,false,false).Contains(0));
    TestTrue(TEXT("Promote sidearm"),Fresh->ToggleItem(4,0) && Fresh->SecondaryAt(4)==1 && Fresh->EquippedAt(4,0)==0);
    TestTrue(TEXT("Reverse swap"),Fresh->ToggleItem(4,1) && Fresh->ToggleSecondary(4,0) && Fresh->SecondaryAt(4)==INDEX_NONE);
    TestTrue(TEXT("Successful extraction always delivers a chest and forges fifth fragment"),
        Fresh->RecordEvacuation(4) && Fresh->GetFragments()==0 && Fresh->Materials.Num()==6 &&
        Fresh->Materials[5] >= 1 && Fresh->Items.Num()>=6 && Fresh->Items.Num()<=9 &&
        Fresh->GetCredits()>=130 && Fresh->ForRole(4).Chests==1);
    auto* Check = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Protect copy IDs"), Check->Items.Num()==Fresh->Items.Num());
    if (Check->Items.Num()>=5)
    {
        Check->Items[1].InstanceId = Check->Items[0].InstanceId;
        TestFalse(TEXT("Duplicate ID rejected"), Check->Store());
    }
    TestTrue(TEXT("Remove test A"), UGameplayStatics::DeleteGameInSlot(A,0));
    TestTrue(TEXT("Remove test B"), UGameplayStatics::DeleteGameInSlot(B,0));
    TestTrue(TEXT("Remove stash journal"), UGameplayStatics::DeleteGameInSlot(JournalSlot,0));
    return true;
}
#endif
