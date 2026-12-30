#include "FrontierData.h"
#include "FrontierMissions.h"
#include "FrontierBalance.h"
#include "FrontierArmory.h"
#include "FrontierArsenal.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "FrontierAim.h"
#include "FrontierCampaignPressure.h"
#include "FrontierCoopStages.h"
#include "FrontierDuel.h"
#include "FrontierWeaponClock.h"
#endif

namespace FrontierDataPrivate
{
using FValues = TArray<TSharedPtr<FJsonValue>>;

bool ReadFile(const TCHAR* Filename, TSharedPtr<FJsonObject>& Root, FString& OutError)
{
    const FString Path = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontierData"), Filename);
    FString Text;
    if (!FFileHelper::LoadFileToString(Text, *Path))
    {
        OutError = FString::Printf(TEXT("Nie można odczytać pliku %s"), *Path);
        return false;
    }
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        OutError = FString::Printf(TEXT("Błąd w pliku %s (%s)"), *Path, *Reader->GetErrorMessage());
        return false;
    }
    return true;
}

// The owning array remains alive while each child is being read.
const FJsonObject* ObjectAt(const FValues& Rows, int32 Index)
{
    const TSharedPtr<FJsonObject>* Object = nullptr;
    return Rows[Index].IsValid() && Rows[Index]->TryGetObject(Object) && Object ? Object->Get() : nullptr;
}

bool String(const FJsonObject& Row, FStringView Field, FString& Out)
{
    return Row.HasTypedField(Field, EJson::String) && Row.TryGetStringField(Field, Out) && !Out.IsEmpty();
}

bool Number(const FJsonObject& Row, FStringView Field, float& Out)
{
    return Row.HasTypedField(Field, EJson::Number) && Row.TryGetNumberField(Field, Out) && FMath::IsFinite(Out);
}

bool Integer(const FJsonObject& Row, FStringView Field, int32& Out)
{
    double Value = 0;
    if (!Row.HasTypedField(Field, EJson::Number) || !Row.TryGetNumberField(Field, Value)
        || !FMath::IsFinite(Value) || Value < MIN_int32 || Value > MAX_int32)
    {
        return false;
    }
    Out = static_cast<int32>(Value);
    return Value == Out;
}

bool Vector(const FJsonObject& Row, FStringView Field, FVector& Out, double Factor = 100.0)
{
    const FValues* Values = nullptr;
    if (!Row.TryGetArrayField(Field, Values) || Values->Num() != 3)
    {
        return false;
    }
    double XYZ[3] = {};
    for (int32 I = 0; I < 3; ++I)
    {
        const TSharedPtr<FJsonValue>& Value = (*Values)[I];
        if (!Value.IsValid() || Value->Type != EJson::Number || !Value->TryGetNumber(XYZ[I])
            || !FMath::IsFinite(XYZ[I]) || FMath::Abs(XYZ[I]) > 10000.0)
        {
            return false;
        }
    }
    // Unity metres (right, up, forward) -> Unreal (forward, right, up).
    // Only translations convert to cm. The UE primitives already measure 1 m.
    Out = FVector(XYZ[2], XYZ[0], XYZ[1]) * Factor;
    return true;
}

bool ReadContracts(const FJsonObject& Row, FFrontierMap& Map)
{
    // Chart previews must not advance the contract rotation. Khepri starts on variant 1.
    const FValues* Variants = nullptr;
    int32 Initial = 0;
    if (!Row.TryGetArrayField(TEXT("sideMissions"), Variants) || Variants->Num() != 3
        || !Integer(Row, TEXT("initialSideMission"), Initial) || !Variants->IsValidIndex(Initial))
    {
        return false;
    }
    for (int32 I=0; I<Variants->Num(); ++I)
    {
        const FJsonObject* Variant = ObjectAt(*Variants,I);
        const FValues* Actions = nullptr;
        int32 Id = -1;
        FString Label;
        const int32 Count = (Map.Id == 2 && I == 1) ? 0 :
            (Map.Id == 2 || Map.Id == 3 || Map.Id >= 8) ? 2 : 1;
        if (!Variant || !Integer(*Variant,TEXT("id"),Id) || Id != I ||
            !String(*Variant,TEXT("namePL"),Label) || !String(*Variant,TEXT("nameEN"),Label) ||
            !Variant->TryGetArrayField(TEXT("actions"),Actions) || Actions->Num() != Count) return false;
        for (int32 J=0; J<Count; ++J)
        {
            const FJsonObject* Action = ObjectAt(*Actions,J);
            if (!Action || !String(*Action,TEXT("kind"),Label) || !String(*Action,TEXT("namePL"),Label)
                || !String(*Action,TEXT("nameEN"),Label)) return false;
        }
    }
    const FJsonObject* Offer = ObjectAt(*Variants, Initial);
    int32 OfferId = 0;
    if (Offer)
    {
        Offer->TryGetStringField(TEXT("requestPL"),Map.Request);
        Offer->TryGetStringField(TEXT("requestEN"),Map.RequestEN);
    }
    return Offer && Integer(*Offer, TEXT("id"), OfferId) && OfferId == Initial
        && String(*Offer, TEXT("namePL"), Map.Side) && String(*Offer, TEXT("nameEN"), Map.SideEN)
        && String(Row, TEXT("missionPL"), Map.Mission) && String(Row, TEXT("missionEN"), Map.MissionEN)
        && Integer(Row, TEXT("mainXP"), Map.MainXP) && Map.MainXP >= 0
        && Integer(Row, TEXT("mainCredits"), Map.MainCredits) && Map.MainCredits > 0
        && Integer(Row, TEXT("sideXP"), Map.SideXP) && Map.SideXP >= 0
        && Integer(Row, TEXT("sideCredits"), Map.SideCredits) && Map.SideCredits > 0;
}

bool ReadMap(const FJsonObject& Row, int32 ExpectedId, FFrontierMap& Map)
{
    const FValues* Names = nullptr;
    int32 Count = 0;
    if (!Integer(Row, TEXT("id"), Map.Id) || Map.Id != ExpectedId
        || !String(Row, TEXT("namePL"), Map.Name) || !String(Row, TEXT("bossPL"), Map.Boss)
        || !String(Row, TEXT("nameEN"), Map.NameEN) || !String(Row, TEXT("bossEN"), Map.BossEN)
        || !String(Row, TEXT("descriptionPL"), Map.Description) || !String(Row, TEXT("descriptionEN"), Map.DescriptionEN)
        || !Row.HasTypedField(TEXT("indoor"), EJson::Boolean) || !Row.TryGetBoolField(TEXT("indoor"), Map.bIndoor)
        || !ReadContracts(Row, Map)
        || !Integer(Row,TEXT("bossId"),Map.BossId)
        || !Integer(Row,TEXT("killXP"),Map.KillXP) || Map.KillXP <= 0
        || !Integer(Row,TEXT("bossXP"),Map.BossXP) || Map.BossXP != int64(Map.KillXP)*15/100
        || !Number(Row, TEXT("hp"), Map.HP) || Map.HP <= 0.f
        || !Number(Row, TEXT("armor"), Map.Armor) || Map.Armor < 0.f
        || !Integer(Row, TEXT("sectors"), Count) || Count < 1
        || !Row.TryGetArrayField(TEXT("sectorNames"), Names) || Names->Num() != Count)
    {
        return false;
    }
    for (int32 I = 0; I < Count; ++I)
    {
        int32 Id = 0;
        const FJsonObject* Sector = ObjectAt(*Names, I);
        if (!Sector || !Integer(*Sector, TEXT("id"), Id) || Id != I + 1
            || !String(*Sector, TEXT("namePL"), Map.Sectors.AddDefaulted_GetRef())
            || !String(*Sector, TEXT("nameEN"), Map.SectorsEN.AddDefaulted_GetRef()))
        {
            return false;
        }
    }
    return true;
}

bool ReadClass(const FJsonObject& Row, int32 ExpectedId, FFrontierClass& Pilot)
{
    const TSharedPtr<FJsonObject>* Power = nullptr;
    return Integer(Row, TEXT("id"), Pilot.Id) && Pilot.Id == ExpectedId
        && Row.TryGetObjectField(TEXT("power"),Power) && Power && Power->IsValid()
        && String(**Power,TEXT("namePL"),Pilot.Ability)
        && String(**Power,TEXT("nameEN"),Pilot.AbilityEN)
        && Number(**Power,TEXT("duration"),Pilot.Duration) && Pilot.Duration > 0
        && Number(**Power,TEXT("cooldown"),Pilot.Cooldown) && Pilot.Cooldown >= Pilot.Duration
        && String(Row, TEXT("namePL"), Pilot.Name) && String(Row, TEXT("nameEN"), Pilot.NameEN)
        && String(Row, TEXT("weapon"), Pilot.Weapon)
        && Number(Row, TEXT("hp"), Pilot.HP) && Pilot.HP > 0.f
        && Number(Row, TEXT("speed"), Pilot.Speed) && Pilot.Speed > 0.f
        && Number(Row, TEXT("armor"), Pilot.Armor) && Pilot.Armor >= 0.f && Pilot.Armor <= 100.f
        && Number(Row, TEXT("hit"), Pilot.Hit) && Pilot.Hit > 0.f
        && Number(Row, TEXT("rate"), Pilot.Rate) && Pilot.Rate > 0.f;
}

bool Campaign(const FJsonObject& Root, FFrontierData& Data, FString& OutError)
{
    const FValues* Maps = nullptr;
    const FValues* Classes = nullptr;
    const FValues* Weapons = nullptr;
    const FValues* Enemies = nullptr;
    const FValues* Materials = nullptr;
    const TSharedPtr<FJsonObject>* Loot = nullptr;
    int32 Version = 0;
    if (!Integer(Root, TEXT("schemaVersion"), Version) || Version != 1
        || !Root.TryGetArrayField(TEXT("maps"), Maps) || Maps->Num() != FrontierMissions::Last
        || !Root.TryGetArrayField(TEXT("classes"), Classes) || Classes->Num() != UE_ARRAY_COUNT(FrontierStash::Starters)
        || !Root.TryGetArrayField(TEXT("weapons"), Weapons) || Weapons->Num() != 53
        || !Root.TryGetArrayField(TEXT("enemies"), Enemies) || Enemies->Num() != 26
        || !Root.TryGetArrayField(TEXT("materials"), Materials) || Materials->Num() != 2
        || !Root.TryGetObjectField(TEXT("loot"), Loot) || !Loot || !Loot->IsValid()
        || !Integer(**Loot, TEXT("victoryChestPercent"), Data.ChestPercent)
        || Data.ChestPercent < 0 || Data.ChestPercent > 100)
    {
        OutError = TEXT("Campaign.json ma niezgodną wersję, liczbę map, liczbę klas, katalog broni lub szansę na skrzynię.");
        return false;
    }
    // Keep the Unity export intact. Every successful UE evacuation awards a chest.
    Data.ChestPercent = FrontierStash::ChestPercent;
    TSet<FString> MaterialIds;
    for (int32 I=0; I<Materials->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Materials,I);
        FString Id, Texture;
        if (!Row || !String(*Row,TEXT("id"),Id) || MaterialIds.Contains(Id)
            || (Id != TEXT("Overview") && Id != TEXT("Options"))
            || !String(*Row,TEXT("texture"),Texture) || Texture.Len() != 32)
        {
            OutError = TEXT("Campaign.json ma brakujący albo nieznany materiał ekwipunku.");
            return false;
        }
        MaterialIds.Add(Id);
    }
    for (int32 I=0; I<Enemies->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Enemies,I);
        int32 Id = -1;
        if (!Row || !Integer(*Row,TEXT("id"),Id) || Id != I)
        {
            OutError = FString::Printf(TEXT("Niezgodny identyfikator gatunku nr %d."),I);
            return false;
        }
    }
    for (int32 I = 0; I < Maps->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Maps, I);
        if (!Row || !ReadMap(*Row, I + 1, Data.Maps.AddDefaulted_GetRef()))
        {
            OutError = FString::Printf(TEXT("Campaign.json ma błędne dane mapy %d, jej zadań lub sektorów."), I + 1);
            return false;
        }
        auto& Map = Data.Maps.Last();
        const auto* Boss = Enemies->IsValidIndex(Map.BossId) ? ObjectAt(*Enemies,Map.BossId) : nullptr;
        const FValues* Objectives = nullptr;
        const FValues* Stats = nullptr;
        int32 Rank = -1;
        if (!Boss || !Integer(*Boss,TEXT("rank"),Rank) || Rank != 3 ||
            !Boss->TryGetArrayField(TEXT("stats"),Stats) || Stats->Num() != Maps->Num() ||
            !Row->TryGetArrayField(TEXT("objectives"),Objectives) || Objectives->Num() != FMath::Clamp(Map.Id-2,1,14))
        {
            OutError = FString::Printf(TEXT("Niezgodny boss albo liczba celów mapy %d."),Map.Id);
            return false;
        }
        const auto* Stat = ObjectAt(*Stats,I);
        int32 Link = -1;
        float HP = 0, Armor = 0;
        if (!Stat || !Integer(*Stat,TEXT("map"),Link) || Link != Map.Id
            || !Number(*Stat,TEXT("hp"),HP) || HP != Map.HP
            || !Number(*Stat,TEXT("armor"),Armor) || Armor != Map.Armor)
        {
            OutError = FString::Printf(TEXT("Niezgodne statystyki bossa mapy %d."),Map.Id);
            return false;
        }
        // Validate Unity's unmodified exports above, then apply our solo curve.
        FrontierBalance::SoloBoss(Map.Id,Map.HP,Map.Armor);
        if(FrontierMissions::Voyage(Map.Id))
        {
            for(const TCHAR* Field:{TEXT("attacks"),TEXT("specials")})
            {
                const FValues* Skills=nullptr;
                if(!Row->TryGetArrayField(Field,Skills) || Skills->Num()!=(Map.MoveNames.IsEmpty()?4:2))return false;
                for(int32 J=0;J<Skills->Num();++J)
                {
                    const auto* Skill=ObjectAt(*Skills,J);
                    if(!Skill || !String(*Skill,TEXT("namePL"),Map.MoveNames.AddDefaulted_GetRef()) ||
                        !String(*Skill,TEXT("nameEN"),Map.MoveNamesEN.AddDefaulted_GetRef()))return false;
                }
            }
        }
        for (int32 J=0; J<Objectives->Num(); ++J)
        {
            const auto* Objective = ObjectAt(*Objectives,J);
            FString Label;
            if (!Objective || !Integer(*Objective,TEXT("id"),Link) || Link != J
                || !String(*Objective,TEXT("kind"),Label) || !String(*Objective,TEXT("namePL"),Map.ObjectivesPL.AddDefaulted_GetRef())
                || !String(*Objective,TEXT("nameEN"),Map.ObjectivesEN.AddDefaulted_GetRef()))
            {
                OutError = FString::Printf(TEXT("Błędny cel %d mapy %d."),J,Map.Id);
                return false;
            }
        }
    }
    TMap<FString, const FJsonObject*> WeaponsById;
    for (int32 I = 0; I < Weapons->Num(); ++I)
    {
        const FJsonObject* Weapon = ObjectAt(*Weapons, I);
        FString Id;
        FString Material;
        if (!Weapon || !String(*Weapon, TEXT("id"), Id) || WeaponsById.Contains(Id)
            || !String(*Weapon,TEXT("material"),Material) || !MaterialIds.Contains(Material))
        {
            OutError = FString::Printf(TEXT("Campaign.json ma błędny materiał lub identyfikator broni pod indeksem %d."), I);
            return false;
        }
        WeaponsById.Add(Id, Weapon);
    }
    for (int32 I = 0; I < Classes->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Classes, I);
        FFrontierClass& Pilot = Data.Classes.AddDefaulted_GetRef();
        if (!Row || !ReadClass(*Row, I, Pilot) || Pilot.Weapon!=FrontierStash::SourceWeapon(I))
        {
            OutError = FString::Printf(TEXT("Campaign.json ma błędne dane klasy %d."), I);
            return false;
        }
        Pilot.Weapon=FrontierStash::Starters[I];
        // New designs have no Unity GUID. Use the same stats as the workshop.
        if (const auto* Native=FrontierArsenal::Find(TCHAR_TO_UTF8(*Pilot.Weapon)); Native && Native->IsNew)
        {
            const auto& Stats=Native->Stats;
            if (Native->Kind!=FrontierStash::WeaponKinds[I] || Stats.Range<=0 ||
                Stats.Reload<=0 || Stats.Capacity<1 || !FMath::IsNearlyEqual(Pilot.Rate,Stats.Rate))
            {
                OutError=FString::Printf(TEXT("Inconsistent starter weapon %s"),*Pilot.Weapon);
                return false;
            }
            Pilot.Capacity=Stats.Capacity;
            Pilot.Range=Stats.Range;
            Pilot.Reload=Stats.Reload;
            Pilot.Hit=FrontierBalance::StarterHit(I,Pilot.Hit);
            continue;
        }
        const FJsonObject* Weapon = WeaponsById.FindRef(Pilot.Weapon);
        int32 Kind=-1, Level=-1;
        bool Playable=false;
        if (!Weapon || !Integer(*Weapon, TEXT("category"),Kind) || Kind!=FrontierStash::WeaponKinds[I]
            || !Integer(*Weapon,TEXT("level"),Level) || Level!=1
            || !Weapon->TryGetBoolField(TEXT("playable"),Playable) || !Playable
            || !Number(*Weapon, TEXT("range"), Pilot.Range) || Pilot.Range <= 0.f
            || !Number(*Weapon, TEXT("reload"), Pilot.Reload) || Pilot.Reload <= 0.f
            || !Integer(*Weapon, TEXT("capacity"), Pilot.Capacity) || Pilot.Capacity <= 0)
        {
            OutError = FString::Printf(TEXT("Campaign.json ma brakujące lub błędne dane broni %s klasy %d."), *Pilot.Weapon, I);
            return false;
        }
        Pilot.Hit=FrontierBalance::StarterHit(I,Pilot.Hit);
        if (I==3) Pilot.HP=FrontierBalance::TechnicianHP;
    }
    return true;
}

bool ReadBox(const FJsonObject& Row, FFrontierBox& Box)
{
    FString Kind, Color, Shape;
    FVector Center, Scale;
    float Yaw = 0.f, Pitch = 0.f;
    if (!String(Row, TEXT("kind"), Kind) || Kind.Len() > 64
        || !String(Row, TEXT("color"), Color) || Color.Len() != 6
        || !Row.HasTypedField(TEXT("solid"), EJson::Boolean) || !Row.TryGetBoolField(TEXT("solid"), Box.bSolid)
        || !Vector(Row, TEXT("p"), Center) || !Vector(Row, TEXT("s"), Scale, 1.0) || Scale.GetMin() <= 0.0
        || !Number(Row, TEXT("yaw"), Yaw) || !Number(Row, TEXT("pitch"), Pitch)
        || FMath::Abs(Yaw) > 360.f || FMath::Abs(Pitch) > 90.f)
    {
        return false;
    }
    for (const TCHAR Char : Color)
    {
        if (!FChar::IsHexDigit(Char))
        {
            return false;
        }
    }
    if (Row.HasField(TEXT("shape")))
    {
        if (!String(Row, TEXT("shape"), Shape) || Shape != TEXT("cylinder"))
        {
            return false;
        }
        Box.bCylinder = true;
    }
    Box.Kind = FName(*Kind);
    Box.Color = FColor::FromHex(Color);
    Box.Transform = FTransform(FRotator(Pitch, Yaw, 0.0), Center, Scale);
    return true;
}

bool LoadMuzzles(FFrontierData& Data, FString& OutError)
{
    TSharedPtr<FJsonObject> Root;
    if (!ReadFile(TEXT("Pilots.json"),Root,OutError)) return false;
    const FValues* Rows = nullptr;
    if (!Root->TryGetArrayField(TEXT("pilots"),Rows) || Rows->Num()!=Data.Classes.Num())
    {
        OutError = TEXT("Niezgodna liczba modeli postaci w Pilots.json.");
        return false;
    }
    for (int32 I=0; I<Rows->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Rows,I);
        int32 Id = -1;
        FString Weapon;
        auto& Kit = Data.Classes[I];
        if (!Row || !Integer(*Row,TEXT("id"),Id) || Id!=Kit.Id ||
            !String(*Row,TEXT("weapon"),Weapon) || Weapon!=FrontierStash::SourceWeapon(I) ||
            !Vector(*Row,TEXT("muzzle"),Kit.Muzzle) || Kit.Muzzle.X <= 0 ||
            Kit.Muzzle.Z <= 0 || Kit.Muzzle.Size() > 350)
        {
            OutError = FString::Printf(TEXT("Niezgodna broń lub wylot lufy dla klasy %d."),I);
            return false;
        }
    }
    return true;
}

bool Arsenal(const FJsonObject& Root, FFrontierData& Data, FString& OutError)
{
    const FValues* Jobs = nullptr;
    const FValues* Boxes = nullptr;
    const FValues* Sectors = nullptr;
    int32 MapId = 0;
    if (!Integer(Root, TEXT("map"), MapId) || MapId != 16
        || !Vector(Root, TEXT("spawn"), Data.Spawn) || !Vector(Root, TEXT("terminal"), Data.Terminal)
        || !Vector(Root, TEXT("key"), Data.Key) || !Vector(Root, TEXT("gate"), Data.Gate)
        || !Vector(Root, TEXT("boss"), Data.Boss) || !Vector(Root, TEXT("exit"), Data.Exit)
        || !(Data.Spawn.X < Data.Gate.X && Data.Gate.X < Data.Boss.X && Data.Boss.X < Data.Exit.X)
        || !Root.TryGetArrayField(TEXT("sectors"), Sectors) || Sectors->Num() != Data.Maps[15].Sectors.Num()
        || !Root.TryGetArrayField(TEXT("jobs"), Jobs) || Jobs->Num() != 14
        || !Root.TryGetArrayField(TEXT("boxes"), Boxes) || Boxes->IsEmpty())
    {
        OutError = TEXT("Arsenal.json ma niezgodne punkty mapy 16, sektory, zadania lub geometrię.");
        return false;
    }
    for (int32 I = 0; I < Sectors->Num(); ++I)
    {
        const FJsonObject* Sector = ObjectAt(*Sectors, I);
        FString Name;
        int32 Id = 0;
        if (!Sector || !Integer(*Sector, TEXT("id"), Id) || Id != I + 1
            || !String(*Sector, TEXT("label"), Name) || Name != Data.Maps[15].Sectors[I])
        {
            OutError = FString::Printf(TEXT("Sektor %d w Arsenal.json nie odpowiada kampanii."), I + 1);
            return false;
        }
    }
    for (int32 I = 0; I < Jobs->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Jobs, I);
        FFrontierJob& Job = Data.Jobs.AddDefaulted_GetRef();
        if (!Row || !Vector(*Row, TEXT("p"), Job.Point) || !String(*Row, TEXT("label"), Job.Label)
            || !Number(*Row, TEXT("hold"), Job.Hold) || Job.Hold < 0.f)
        {
            OutError = FString::Printf(TEXT("Arsenal.json ma błędne dane zadania %d."), I + 1);
            return false;
        }
    }
    if (!Data.Jobs[2].Point.Equals(Data.Terminal) || !Data.Jobs[12].Point.Equals(Data.Key))
    {
        OutError = TEXT("Położenie terminala lub klucza nie zgadza się z zadaniami w Arsenal.json.");
        return false;
    }
    Data.Boxes.Reserve(Boxes->Num());
    for (int32 I = 0; I < Boxes->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Boxes, I);
        if (!Row || !ReadBox(*Row, Data.Boxes.AddDefaulted_GetRef()))
        {
            OutError = FString::Printf(TEXT("Arsenal.json ma błędną bryłę o indeksie %d."), I);
            return false;
        }
    }
    return true;
}
}

bool FFrontierData::Load(FString& OutError)
{
    OutError.Reset();
    FFrontierData Loaded;
    TSharedPtr<FJsonObject> Root;
    if (!FrontierDataPrivate::ReadFile(TEXT("Campaign.json"), Root, OutError)
        || !FrontierDataPrivate::Campaign(*Root, Loaded, OutError)
        || !FrontierDataPrivate::LoadMuzzles(Loaded, OutError))
    {
        return false;
    }
    Root.Reset();
    if (!FrontierDataPrivate::ReadFile(TEXT("Arsenal.json"), Root, OutError)
        || !FrontierDataPrivate::Arsenal(*Root, Loaded, OutError))
    {
        return false;
    }
    *this = MoveTemp(Loaded);
    return true;
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierColossusTest, "Frontier.Data.Colossus",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierColossusTest::RunTest(const FString&)
{
    using namespace FrontierBalance;
    FFrontierData Data;
    FString Message;
    if (!Data.Load(Message) || !Data.Maps.IsValidIndex(19) || !Data.Classes.IsValidIndex(0))
    {
        AddError(TEXT("Missing campaign data for milestone battles"));
        return false;
    }
    TestTrue(TEXT("By campaign number, not carousel slot or boss asset"),
        !FrontierMilestone::IsMap(0) && !FrontierMilestone::IsMap(-10) &&
        FrontierMilestone::IsMap(10) && FrontierMilestone::IsMap(20) &&
        !FrontierMilestone::IsMap(FrontierMissions::Id(20)) && FrontierMilestone::IsMap(30));
    TestTrue(TEXT("Six points at 10 and nine at 18 are attainable"),
        FrontierTraining::Valid(10,195) && FrontierTraining::Valid(18,207));
    auto Approved=Data.Classes[0];
    auto Changed=Approved;
    Changed.TalentMask=195;
    TestFalse(TEXT("Same rifle cannot substitute another talent tree"),FrontierWeaponClock::Matches(Changed,Approved));
    for (const int32 Map : {9,10,11,19,20,21})
    {
        const bool Giant=Map==10 || Map==20;
        const float Multiplier=Giant?2.f:1.f;
        const auto& Site=Data.Maps[Map-1];
        const float Expected=(12700.f+1000.f*(Map-1))*Multiplier;
        TestEqual(TEXT("Solo HP + armor exactly once"),Site.HP+Site.Armor,Expected);
        float Life=777.f,Plating=51.f;
        SoloBoss(Map,Life,Plating);
        TestTrue(TEXT("Small authored pools still scale"),Life==777.f*Multiplier && Plating==51.f*Multiplier);
        TestEqual(TEXT("Model height"),BossHeight(Map),355.f*Multiplier);
        const FrontierAim::TTarget<FVector> Target{{1000,0,0},BossRadius(Map),BossTargetHeight(Map)};
        const auto Contact=[&](double Side,double Z)
        {
            return Target.Contact(FVector(0,Side,Z),FVector::ForwardVector,1800.)>=0.;
        };
        TestTrue(TEXT("Ray at enlarged shoulder"),Contact(210.,110.)==Giant && Contact(0.,550.)==Giant);
        TestFalse(TEXT("Miss beside silhouette"),Contact(262.,110.));
        TestFalse(TEXT("Miss above silhouette"),Contact(0.,762.));
        TestEqual(TEXT("Untrained floor"),BossPenetration(Map,0),Map==10?.70f:Map==20?.55f:1.f);
        TestEqual(TEXT("Corrupt training grants no advantage"),BossPenetration(Map,4095),BossPenetration(Map,0));
        TestEqual(TEXT("Six points"),BossPenetration(Map,195),Map==20?.85f:1.f);
        TestEqual(TEXT("Nine points cap"),BossPenetration(Map,207),1.f);
        for (const auto& Technique : FrontierEncounters::Finals[Map-1].Actions)
        {
            const float Hit=BossDamage(Map,Technique.Power);
            TestEqual(TEXT("Attack after authored late-map correction"),
                Hit,(Map>=13?Technique.Power*.95f:Technique.Power)*Multiplier);
            const float Bare=FrontierCampaignPressure::Solo(Map,0.f).Impact(Hit);
            const float Armored=FrontierCampaignPressure::Solo(Map,6.f*FrontierCampaignPressure::Plate(2)).Impact(Hit);
            TestTrue(TEXT("Armor reduces danger, single hit stays survivable"),Armored<Bare && Bare<=72.f);
        }
        for(int32 Members=1;Members<=3;++Members)
        {
            const float Factor=FrontierCoopStages::Scale(Members);
            FFrontierDuel Battle;
            Battle.Reset(Site.HP*Factor,Site.Armor*Factor);
            const float Total=Expected*(Members==2?1.40f:Members==3?1.70f:1.f);
            TestTrue(TEXT("Co-op scale applied once"),FMath::IsNearlyEqual(Battle.HP+Battle.Armor,Total,.02f));
            Battle.bActive=true;
            Battle.Hit(100.f*BossPenetration(Map,0));
            Battle.Hit(100.f*BossPenetration(Map,207));
            const auto Resume=Battle;
            const float Paid=Map==10?170.f:Map==20?155.f:200.f;
            TestTrue(TEXT("Two builds in one fight, checkpoint keeps the remainder"),
                FMath::IsNearlyEqual(Resume.HP+Resume.Armor,Total-Paid,.02f));
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierDataLoadTest, "Frontier.Data.CampaignAndArsenal",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierDataLoadTest::RunTest(const FString&)
{
    FFrontierData Data;
    FString Message;
    if (!Data.Load(Message))
    {
        AddError(Message);
        return false;
    }
    TestEqual(TEXT("Campaign maps"), Data.Maps.Num(), FrontierMissions::Last);
    TestEqual(TEXT("Arsenal commander species"), Data.Maps[15].BossId, 20);
    TestEqual(TEXT("Arsenal boss XP"), Data.Maps[15].BossXP, 607);
    TestEqual(TEXT("Regent XP"), Data.Maps[0].BossXP, 45);
    TestEqual(TEXT("Chest percent"), Data.ChestPercent, 100);
    TestEqual(TEXT("Polish names"), Data.Maps[15].Name, FString(TEXT("Czerwony Arsenał")));
    TestEqual(TEXT("English destination"), Data.Maps[15].NameEN, FString(TEXT("Red Arsenal")));
    TestEqual(TEXT("English sector"), Data.Maps[15].SectorsEN[0], FString(TEXT("Armory")));
    TestEqual(TEXT("English job"), Data.Maps[15].ObjectivesEN[0], FString(TEXT("Scan the crate label")));
    for (int32 J=0; J<Data.Jobs.Num(); ++J)
        TestEqual(TEXT("Arsenal objective order"), Data.Maps[15].ObjectivesPL[J], Data.Jobs[J].Label);
    TestEqual(TEXT("English boss"), Data.Maps[15].BossEN, FString(TEXT("Commandant")));
    TestEqual(TEXT("Polish location"), Data.Maps[0].Description, FString(TEXT("Statek zwiadowczy")));
    TestEqual(TEXT("English location"), Data.Maps[0].DescriptionEN, FString(TEXT("Scout ship")));
    TestTrue(TEXT("Ship indoors, Khepri outdoors"), Data.Maps[0].bIndoor && !Data.Maps[1].bIndoor);
    TestEqual(TEXT("Polish objective"), Data.Maps[0].Mission, FString(TEXT("Zgraj dane lotu")));
    TestEqual(TEXT("English objective"), Data.Maps[0].MissionEN, FString(TEXT("Download flight data")));
    TestEqual(TEXT("First ship contract"), Data.Maps[0].Side, FString(TEXT("Zbierz dokumenty ochrony")));
    TestEqual(TEXT("Khepri starts with the convoy"), Data.Maps[1].Side, FString(TEXT("Eskortuj konwój przez kanion")));
    TestEqual(TEXT("English convoy contract"), Data.Maps[1].SideEN, FString(TEXT("Escort the canyon convoy")));
    for (int32 I = 0; I < Data.Maps.Num(); ++I)
    {
        const FFrontierMap& Map = Data.Maps[I];
        TestEqual(TEXT("Main contract XP"), Map.MainXP, 50 + 10 * I);
        TestEqual(TEXT("Main contract credits"), Map.MainCredits, 100 + 25 * I);
        TestEqual(TEXT("Side contract XP"), Map.SideXP, 30 + 5 * I);
        TestEqual(TEXT("Side contract credits"), Map.SideCredits, 60 + 15 * I);
    }
    TestEqual(TEXT("English pilot"), Data.Classes[4].NameEN, FString(TEXT("Titan")));
    TestEqual(TEXT("English ability"), Data.Classes[4].AbilityEN, FString(TEXT("Night Shift")));
    TestEqual(TEXT("Commandant solo durability"), Data.Maps[15].HP+Data.Maps[15].Armor, 27700.f);
    TestEqual(TEXT("Regent solo durability"), Data.Maps[0].HP+Data.Maps[0].Armor, 12700.f);
    float PreviousPool=0;
    for (const auto& Entry : Data.Maps)
    {
        const float Factor=Entry.Id==10 || Entry.Id==20 ? 2.f:1.f;
        const float OrdinaryPool=(Entry.HP+Entry.Armor)/Factor;
        TestTrue(TEXT("Increasing underlying boss durability"), Entry.HP>0 && Entry.Armor>0 && OrdinaryPool>PreviousPool);
        TestEqual(TEXT("One boost on each tenth map"),OrdinaryPool,12700.f+1000.f*(Entry.Id-1));
        PreviousPool=OrdinaryPool;
    }
    TestTrue(TEXT("Cyclone muzzle (cm)"),Data.Classes[4].Muzzle.Equals(FVector(118,49,130.011),.01));
    TestEqual(TEXT("Heavy boost duration"),Data.Classes[4].Duration,6.f);
    TestEqual(TEXT("Medic recharge"),Data.Classes[2].Cooldown,26.f);
    TestEqual(TEXT("Technician solo HP"),Data.Classes[3].HP,140.f);
    TestTrue(TEXT("Medic suit heals 48% over eight seconds"),
        FMath::IsNearlyEqual(Data.Classes[2].Duration*FrontierBalance::MedicSelfPerSecond,.48f));
    TestTrue(TEXT("Medic field heals allies for 24% over eight seconds"),
        FMath::IsNearlyEqual(Data.Classes[2].Duration*FrontierBalance::MedicHealPerSecond,.24f));
    TestEqual(TEXT("Pilot weapon"), Data.Classes[4].Weapon, FString(TEXT("Cyclone")));
    TestEqual(TEXT("Technician laser"), Data.Classes[3].Weapon, FString(TEXT("Spectra")));
    TestEqual(TEXT("Six playable pilots"),Data.Classes.Num(),6);
    TestEqual(TEXT("Breacher starts with a shotgun"),Data.Classes[5].Weapon,FString(TEXT("Breach")));
    constexpr float Ranges[] = {46.f, 26.f, 19.f, 22.f, 30.f, 9.f};
    constexpr float Reloads[] = {3.2f, 2.f, 1.55f, 2.f, 4.15f, 1.83f};
    constexpr int32 Capacities[] = {5, 30, 33, 52, 101, 5};
    for (int32 I = 0; I < Data.Classes.Num(); ++I)
    {
        TestEqual(TEXT("Weapon range (m)"), Data.Classes[I].Range, Ranges[I]);
        TestEqual(TEXT("Weapon reload (s)"), Data.Classes[I].Reload, Reloads[I]);
        TestEqual(TEXT("Magazine capacity"), Data.Classes[I].Capacity, Capacities[I]);
        const auto& Stats=Data.Classes[I];
        const float Damage=FrontierBalance::Sustained(Stats.Hit,Stats.Rate,Stats.Capacity,Stats.Reload);
        TestTrue(TEXT("Starter DPS including reload"), Damage>=160.f && Damage<=175.f);
    }
    TestTrue(TEXT("Key in gallery (cm)"), Data.Key.Equals(FVector(52500, -950, 450), 0.01));
    TestEqual(TEXT("Relay hold (s)"), Data.Jobs.Last().Hold, 13.f);
    const FFrontierBox& Floor = Data.Boxes[0];
    TestTrue(TEXT("Floor position (cm)"), Floor.Transform.GetLocation().Equals(FVector(1600, 0, -50), 0.01));
    TestTrue(TEXT("Floor scale"), Floor.Transform.GetScale3D().Equals(FVector(68, 78, 1), 0.0001));
    TestTrue(TEXT("Solid floor"), Floor.bSolid && !Floor.bCylinder);
    const int32 Count = Data.Boxes.Num();
    if (!Data.Load(Message))
    {
        AddError(Message);
        return false;
    }
    TestEqual(TEXT("Reload replaces geometry"), Data.Boxes.Num(), Count);
    return true;
}
#endif
