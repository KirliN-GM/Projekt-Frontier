#include "FrontierCareer.h"
#include "FrontierCargo.h"
#include "FrontierTraining.h"
#include "FrontierLoadoutRules.h"
#include "FrontierEncounterRules.h"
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
constexpr const TCHAR* Starters[] = {TEXT("Horizon"),TEXT("Vektor"),TEXT("Mica"),TEXT("Atlas"),TEXT("Cyclone")};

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

// Resolve copies against the same cooked catalog used by campaign export, never against save-supplied stats.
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
                    Result.Contains(D.Id)) return TMap<FString,FDefinition>{};
                Result.Add(D.Id,D);
            }
        }
        for (const TCHAR* Id : Starters) if (!Result.Contains(Id)) return TMap<FString,FDefinition>{};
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

int32 Requirement(const FFrontierItem& Item)
{
    if (Item.Grade < 0 || Item.Grade >= 6) return MAX_int32;
    if (Item.ArmorType >= 0) return Levels[Item.Grade];
    const auto* D = Catalog().Find(Item.Id);
    return D ? FMath::Max(D->Level,Levels[Item.Grade]) : MAX_int32;
}

bool Eligible(const FFrontierItem& Item, int32 Role, int32 Level)
{
    if (Role < 0 || Role >= 5 || Level < Item.RequiredLevel) return false;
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
    static const TCHAR* NamesPL[] = {TEXT("Hełm"),TEXT("Napierśnik"),TEXT("Buty"),TEXT("Rękawice"),TEXT("Spodnie"),TEXT("Plecak")};
    static const TCHAR* NamesEN[] = {TEXT("Helmet"),TEXT("Chestplate"),TEXT("Boots"),TEXT("Gloves"),TEXT("Leggings"),TEXT("Backpack")};
    static const TCHAR* Sets[] = {TEXT("Vega"),TEXT("Orion"),TEXT("Sirius"),TEXT("Nova"),TEXT("Helios"),TEXT("Eclipse")};
    return FString::Printf(TEXT("%s %s"),bEnglish ? NamesEN[ArmorType] : NamesPL[ArmorType],Sets[Grade]);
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

bool UFrontierCareer::PrepareStash()
{
    using namespace FrontierStash;
    if (Catalog().IsEmpty() || Version < 1 || Version > CurrentVersion) return false;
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
    // Version 1 had no inventory. Upgrading in memory keeps the old on-disk generation intact.
    if (Version == 1 || Revision == 0)
    {
        if (!Items.IsEmpty() || !Materials.IsEmpty()) return false;
        Materials.Init(0,6);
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
        FrontierCargo::Settle(Items,Items.Num(),Shelves,Materials,bArmorNext,FrontierBase::Capacity(GetColony().Levels[1]),[](int32){});
    }
    for (auto& Item : Items) Item.RequiredLevel = Requirement(Item);
    if (Version==2)
    {
        FrontierUnity::FSnapshot Legacy;
        if (!UnitySnapshot.IsEmpty() && FrontierUnity::Read(UnitySnapshot,Legacy)) RestoreBuilds(Legacy);
        Version=CurrentVersion;
    }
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
            Item.Rank < 0 || Item.Rank > 20 || Item.Fitting < 0 || Item.Fitting > 3 ||
            Item.RequiredLevel > 100 || Item.RequiredLevel != Requirement(Item)) return false;
        Ids.Add(Item.InstanceId);
        const int32 Slot = SlotOf(Item);
        const int32 WornMask = Item.RoleMask | Item.SideMask;
        if ((Item.bPending && WornMask) || Slot < 0 || (WornMask & ~31) || (Item.RoleMask & Item.SideMask) ||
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
    if (!CanImportUnity() || !FrontierUnity::Read(Body,Parsed) || Parsed.Classes.Num() != ClassCount) return false;
    // Build an independent transaction. No part of the current career changes on rejection.
    auto* Draft = NewObject<UFrontierCareer>();
    Draft->SlotBase = SlotBase;
    Draft->Tracks = Tracks;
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
    if (!Draft->RestoreBase(Body)) return false;
    for (int32 I=0; I<ClassCount; ++I)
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
    }
    Draft->RestoreBuilds(Parsed);
    if (!Draft->Store())
    {
        bReadOnly = Draft->bReadOnly;
        return false;
    }
    Revision = Draft->Revision;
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
    Studies=MoveTemp(Draft->Studies);
    RaidWins=Draft->RaidWins;
    UnitySnapshot = MoveTemp(Draft->UnitySnapshot);
    if (Out) *Out = MoveTemp(Parsed);
    return true;
}

bool UFrontierCareer::AwardLoot(int32 Level, int32 MapId, bool bChest, const TArray<int32>* Defeated,int32 Supplies)
{
    using namespace FrontierStash;
    // The boss drops one salvage unit even without a chest, and one fragment per victory.
    if (Materials.Num() != 6) return false;
    int32 Threat=8;
    const auto Salvage=[&]()
    {
        const int32 Roll=FMath::RandRange(0,9999);
        const int32 Material=Roll<5400?0:Roll<7900?1:Roll<8900?2:Roll<9600?3:Roll<9890?4:5;
        if (Materials[Material]==MAX_int32) return false;
        ++Materials[Material];
        return true;
    };
    if (Supplies<0 || Supplies>46) return false;
    for (int32 N=0;N<Supplies;++N) if (!Salvage()) return false;
    if (!Salvage()) return false;
    if (Defeated)
    {
        if (Defeated->Num()>1024) return false;
        for (int32 Id:*Defeated)
        {
            if (Id<0 || Id>=26) return false;
            const auto& Unit=FrontierEncounters::Species[Id];
            if (Unit.Rank==3) return false;
            Threat+=Unit.Threat;
            if ((MapId==1 || FMath::RandRange(0,99)<Unit.Material) && !Salvage()) return false;
        }
    }
    if (++Fragments == 5)
    {
        if (Materials[5] == MAX_int32) return false;
        ++Materials[5];
        Fragments = 0;
    }
    if (!bChest) return true;
    const int32 Extra = FMath::RandRange(100,1000);
    const int32 Tokens = FMath::RandRange(0,99) < 5 ? FMath::RandRange(1,5) : 0;
    if (Credits > MAX_int32 - Extra || Premium > MAX_int32 - Tokens) return false;
    Credits += Extra;
    Premium += Tokens;

    const int32 Grade = Tier(FMath::RandRange(0,9999),MapId,Level,Threat);
    const int32 Chance = Bonus(15,Threat);
    const auto Add = [&](const FString& Id, int32 ArmorType = -1, int32 Weight = 0)
    {
        auto& Item = Items.AddDefaulted_GetRef();
        Item.bPending=true;
        Item.InstanceId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
        Item.Id = Id;
        Item.ArmorType = ArmorType;
        Item.Weight = Weight;
        Item.Grade = Grade;
        Item.Stars = Grade >= 3 ? 1 : 0;
        Item.RequiredLevel = Requirement(Item);
    };
    if (FMath::RandRange(0,99) < 40 + Chance)
    {
        const int32 Type = FMath::RandRange(0,5), Weight = FMath::RandRange(0,2);
        Add(FString::Printf(TEXT("armor-%d-%d"),Type,Weight),Type,Weight);
    }
    const auto Draw = [&](bool bModule, int32 Percent)
    {
        if (FMath::RandRange(0,99) >= Percent) return;
        TArray<const FDefinition*> Pool;
        for (const auto& Entry : Catalog())
        {
            const auto& D = Entry.Value;
            if (D.Level <= Level && (bModule ? D.Kind == Module : D.bPlayable)) Pool.Add(&D);
        }
        if (!Pool.IsEmpty()) Add(Pool[FMath::RandRange(0,Pool.Num()-1)]->Id);
    };
    Draw(false,30 + Chance);
    if (MapId >= 2) Draw(true,8 + (Chance*7+7)/15);
    return true;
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
    FrontierBase::Apply(Pilot,Role,Kit?Kit->Talents:Tracks[Role].Talents,GetColony());
    // Normalize against the class's baked starting DPS; magazine/reload changes
    // are already simulated by UE, and must not also be baked into the cadence.
    const auto Cadence = [](const FDefinition& D) { return FMath::Clamp(FMath::Sqrt(D.Rate/6.f),.55f,1.35f); };
    const auto Power = [](const FDefinition& D) { return FMath::Clamp(1.f+(D.Damage*D.Rate-132.f)/760.f,.9f,1.14f); };
    int32 Sets[6] = {};
    float Incoming = 1.f, Health = 1.f, Interval = 1.f;
    float Modules[ArmorBase] = {};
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
        if (Item.ArmorType >= 0)
        {
            ++Sets[Item.Grade];
            const float Mass = Item.Weight == 1 ? -1.f : Item.Weight == 2 ? 1.f : 0.f;
            Incoming -= .01f*(1.f + .5f*(Mass+Item.Grade+Stars) + .1f*Item.Rank + (Item.Fitting == 1 ? .8f : 0.f));
            Health += Item.Fitting == 2 ? .02f : 0.f;
            Interval += .01f*(Mass - (Item.Fitting == 3 ? 1.f : 0.f));
            continue;
        }
        const auto* D = Catalog().Find(Item.Id);
        if (!D) continue;
        if (D->Kind == Module)
        {
            Modules[D->Slot] = .05f + .01f*(Item.Grade+Stars);
            continue;
        }
        Pilot.Weapon = Item.Id;
        Pilot.Capacity = D->Capacity;
        Pilot.Reload = D->Reload;
        Pilot.Range = D->Range;
        const float Speed = Cadence(*D)/Cadence(*Base);
        Pilot.Rate *= Speed * (Item.Fitting == 2 ? 1.09f : Item.Fitting == 3 ? 1.04f : 1.f);
        Pilot.Hit *= (Power(*D)/Power(*Base))/Speed * (D->Kind == 7 ? 1.1f : 1.f);
        Pilot.Hit *= (1.f+.08f*Item.Grade+.1f*Stars)*(1.f+.015f*Item.Rank)*
            (Item.Fitting == 1 ? 1.075f : Item.Fitting == 3 ? 1.04f : 1.f);
    }
    for (int32 Count : Sets)
    {
        if (Count >= 2) Health += .05f;
        if (Count >= 4) Incoming *= .95f;
        if (Count >= 6) Pilot.Hit *= 1.1f;
    }
    Pilot.HP *= Health;
    if (Incoming != 1.f) Pilot.Armor = 100.f-(100.f-Pilot.Armor)*Incoming;
    Pilot.Reload *= Interval;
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
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierStashTest, "Frontier.Data.Stash",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierStashTest::RunTest(const FString&)
{
    using namespace FrontierStash;
    int32 Counts[6] = {};
    for (int32 Roll=0; Roll<10000; ++Roll) ++Counts[Tier(Roll,16,100,8)];
    TestTrue(TEXT("Map 16 boss probabilities and Mythic gate"), Counts[0] == 1900 &&
        Counts[1] == 5318 && Counts[2] == 1700 && Counts[3] == 780 && Counts[4] == 302 && Counts[5] == 0);
    TestTrue(TEXT("Level and map gates"), Tier(9999,16,6,8) == 1 && Tier(0,1,100,8) == 1);
    TestEqual(TEXT("Catalog size"), Catalog().Num(),240);
    for (int32 G=0;G<6;++G)
    {
        TestEqual(TEXT("Complete gear and armor catalog"),UFrontierCareer::Library(G).Num(),258);
        for (const auto& Entry:UFrontierCareer::Library(G))
            TestTrue(TEXT("Catalog is never owned"),Entry.InstanceId.IsEmpty() && Entry.Grade==G);
    }
    const FString Base = FString(TEXT("FrontierStashQA_")) + FGuid::NewGuid().ToString(EGuidFormats::Digits);
    const FString A = Base + TEXT("_A"), B = Base + TEXT("_B");
    if (UGameplayStatics::DoesSaveGameExist(A,0) || UGameplayStatics::DoesSaveGameExist(B,0))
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
    auto* Pilot = UFrontierCareer::ReadSlot(Base);
    TestFalse(TEXT("Reject unknown models"), Pilot->ImportUnity(Fixture.Replace(TEXT("Cyclone"),TEXT("Unknown"))));
    TestTrue(TEXT("Failed import leaves account fresh"), Pilot->CanImportUnity() && Pilot->Items.Num()==5 &&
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
    TestTrue(TEXT("Identity survives reload"), Reloaded->Items.Num()==5 && Pilot->Items.Num()==5 &&
        Reloaded->Items[0].InstanceId == Pilot->Items[0].InstanceId &&
        Reloaded->Items[0].InstanceId != Reloaded->Items[1].InstanceId && Reloaded->UnitySnapshot == Fixture);
    TestTrue(TEXT("Imported rank, talent and funds"), Reloaded->Tracks[0].Talents==1 &&
        Reloaded->Tracks[0].Experience==5 && Reloaded->GetCredits()==30 && Reloaded->GetPremium()==2);
    TestFalse(TEXT("Class lock"), Reloaded->ToggleItem(0,0));
    TestFalse(TEXT("Level lock"), Reloaded->ToggleItem(4,2));
    TestTrue(TEXT("Shared ownership"), Reloaded->ToggleItem(3,0) && Reloaded->Items[0].RoleMask == 24);
    TestTrue(TEXT("Replacing primary only affects selected role"), Reloaded->ToggleItem(4,1) &&
        Reloaded->Items[0].RoleMask == 8 && Reloaded->Items[1].RoleMask == 16);
    TestTrue(TEXT("Stale writes roll back equipment"), !Pilot->ToggleItem(4,1) &&
        Pilot->Items.Num() == 5 && Pilot->Items[0].RoleMask == 16 && !Pilot->Items[1].RoleMask);
    auto* Fresh = UFrontierCareer::ReadSlot(Base);
    FFrontierClass Titan;
    Titan.Id=4; Titan.Weapon=TEXT("Cyclone"); Titan.Hit=100; Titan.Armor=30; Titan.HP=100;
    FFrontierClass Before=Titan, Preview=Titan;
    const auto Armor=Fresh->SortedItems(4,2,1,true,false);
    TestTrue(TEXT("Filter preserves source index"),Armor.Num()==1 && Armor[0]==4);
    TestEqual(TEXT("Weapon copies stay distinct"),Fresh->SortedItems(4,1,2,false,true).Num(),3);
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
    TestTrue(TEXT("Sidearm one copy, two roles"),Fresh->ToggleSecondary(4,0) && Fresh->SecondaryAt(4)==0 && Fresh->Items[0].IsEquipped(3));
    TestTrue(TEXT("Filter counts secondary"),Fresh->SortedItems(4,4,0,false,false).Contains(0));
    TestTrue(TEXT("Promote sidearm"),Fresh->ToggleItem(4,0) && Fresh->SecondaryAt(4)==1 && Fresh->EquippedAt(4,0)==0);
    TestTrue(TEXT("Reverse swap"),Fresh->ToggleItem(4,1) && Fresh->ToggleSecondary(4,0) && Fresh->SecondaryAt(4)==INDEX_NONE);
    TestTrue(TEXT("Chestless boss still delivers salvage and forges fifth fragment"),
        Fresh->RecordEvacuation(4,false) && Fresh->GetFragments()==0 && Fresh->Materials.Num()==6 &&
        Fresh->Materials[5] >= 1 && Fresh->Items.Num()==5 && Fresh->GetCredits()==30);
    auto* Check = UFrontierCareer::ReadSlot(Base);
    TestTrue(TEXT("Protect copy IDs"), Check->Items.Num()==5);
    if (Check->Items.Num()==5)
    {
        Check->Items[1].InstanceId = Check->Items[0].InstanceId;
        TestFalse(TEXT("Duplicate ID rejected"), Check->Store());
    }
    TestTrue(TEXT("Remove test A"), UGameplayStatics::DeleteGameInSlot(A,0));
    TestTrue(TEXT("Remove test B"), UGameplayStatics::DeleteGameInSlot(B,0));
    return true;
}
#endif
