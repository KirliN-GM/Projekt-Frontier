#include "FrontierData.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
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

bool ReadMap(const FJsonObject& Row, int32 ExpectedId, FFrontierMap& Map)
{
    const FValues* Names = nullptr;
    int32 Count = 0;
    if (!Integer(Row, TEXT("id"), Map.Id) || Map.Id != ExpectedId
        || !String(Row, TEXT("namePL"), Map.Name) || !String(Row, TEXT("bossPL"), Map.Boss)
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
            || !String(*Sector, TEXT("namePL"), Map.Sectors.AddDefaulted_GetRef()))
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
        && Number(**Power,TEXT("duration"),Pilot.Duration) && Pilot.Duration > 0
        && Number(**Power,TEXT("cooldown"),Pilot.Cooldown) && Pilot.Cooldown >= Pilot.Duration
        && String(Row, TEXT("namePL"), Pilot.Name) && String(Row, TEXT("weapon"), Pilot.Weapon)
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
    const TSharedPtr<FJsonObject>* Loot = nullptr;
    int32 Version = 0;
    if (!Integer(Root, TEXT("schemaVersion"), Version) || Version != 1
        || !Root.TryGetArrayField(TEXT("maps"), Maps) || Maps->Num() != 16
        || !Root.TryGetArrayField(TEXT("classes"), Classes) || Classes->Num() != 5
        || !Root.TryGetArrayField(TEXT("weapons"), Weapons) || Weapons->IsEmpty()
        || !Root.TryGetObjectField(TEXT("loot"), Loot) || !Loot || !Loot->IsValid()
        || !Integer(**Loot, TEXT("victoryChestPercent"), Data.ChestPercent)
        || Data.ChestPercent < 0 || Data.ChestPercent > 100)
    {
        OutError = TEXT("Campaign.json ma niezgodną wersję, liczbę map, liczbę klas, katalog broni lub szansę na skrzynię.");
        return false;
    }
    for (int32 I = 0; I < Maps->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Maps, I);
        if (!Row || !ReadMap(*Row, I + 1, Data.Maps.AddDefaulted_GetRef()))
        {
            OutError = FString::Printf(TEXT("Campaign.json ma błędne dane mapy %d lub jej sektorów."), I + 1);
            return false;
        }
    }
    TMap<FString, const FJsonObject*> WeaponsById;
    for (int32 I = 0; I < Weapons->Num(); ++I)
    {
        const FJsonObject* Weapon = ObjectAt(*Weapons, I);
        FString Id;
        if (!Weapon || !String(*Weapon, TEXT("id"), Id) || WeaponsById.Contains(Id))
        {
            OutError = FString::Printf(TEXT("Campaign.json ma błędny lub powtórzony identyfikator broni pod indeksem %d."), I);
            return false;
        }
        WeaponsById.Add(Id, Weapon);
    }
    for (int32 I = 0; I < Classes->Num(); ++I)
    {
        const FJsonObject* Row = ObjectAt(*Classes, I);
        FFrontierClass& Pilot = Data.Classes.AddDefaulted_GetRef();
        if (!Row || !ReadClass(*Row, I, Pilot))
        {
            OutError = FString::Printf(TEXT("Campaign.json ma błędne dane klasy %d."), I);
            return false;
        }
        const FJsonObject* Weapon = WeaponsById.FindRef(Pilot.Weapon);
        if (!Weapon || !Number(*Weapon, TEXT("range"), Pilot.Range) || Pilot.Range <= 0.f
            || !Number(*Weapon, TEXT("reload"), Pilot.Reload) || Pilot.Reload <= 0.f
            || !Integer(*Weapon, TEXT("capacity"), Pilot.Capacity) || Pilot.Capacity <= 0)
        {
            OutError = FString::Printf(TEXT("Campaign.json ma brakujące lub błędne dane broni %s klasy %d."), *Pilot.Weapon, I);
            return false;
        }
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
            !String(*Row,TEXT("weapon"),Weapon) || Weapon!=Kit.Weapon ||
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
    TestEqual(TEXT("Campaign maps"), Data.Maps.Num(), 16);
    TestEqual(TEXT("Chest percent"), Data.ChestPercent, 80);
    TestEqual(TEXT("Polish names"), Data.Maps[15].Name, FString(TEXT("Czerwony Arsenał")));
    TestEqual(TEXT("Commandant health"), Data.Maps[15].HP, 65800.f);
    TestTrue(TEXT("Cyclone muzzle (cm)"),Data.Classes[4].Muzzle.Equals(FVector(118,49,130.011),.01));
    TestEqual(TEXT("Heavy boost duration"),Data.Classes[4].Duration,6.f);
    TestEqual(TEXT("Medic recharge"),Data.Classes[2].Cooldown,26.f);
    TestEqual(TEXT("Pilot weapon"), Data.Classes[4].Weapon, FString(TEXT("Cyclone")));
    constexpr float Ranges[] = {46.f, 26.f, 19.f, 30.f, 30.f};
    constexpr float Reloads[] = {3.2f, 2.f, 1.55f, 4.f, 4.15f};
    constexpr int32 Capacities[] = {5, 30, 33, 100, 101};
    for (int32 I = 0; I < Data.Classes.Num(); ++I)
    {
        TestEqual(TEXT("Weapon range (m)"), Data.Classes[I].Range, Ranges[I]);
        TestEqual(TEXT("Weapon reload (s)"), Data.Classes[I].Reload, Reloads[I]);
        TestEqual(TEXT("Magazine capacity"), Data.Classes[I].Capacity, Capacities[I]);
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
