#include "FrontierUnity.h"
#include "FrontierMissions.h"
#include "FrontierCareer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#endif

namespace FrontierUnity
{
namespace
{
    using FRows = TArray<TSharedPtr<FJsonValue>>;

    const FJsonObject* Child(const FJsonObject& Parent, FStringView Name)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        return Parent.TryGetObjectField(Name, Object) && Object ? Object->Get() : nullptr;
    }

    const FJsonObject* AsObject(const TSharedPtr<FJsonValue>& Row)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        return Row && Row->TryGetObject(Object) && Object ? Object->Get() : nullptr;
    }

    bool Number(const TSharedPtr<FJsonValue>& Field, int32& Out, int32 Low, int32 High)
    {
        double Value = 0;
        if (!Field || Field->Type != EJson::Number || !Field->TryGetNumber(Value) ||
            !FMath::IsFinite(Value) || Value < Low || Value > High) return false;
        Out = static_cast<int32>(Value);
        return Out == Value;
    }

    bool Int(const FJsonObject& Obj, FStringView Name, int32& Out, int32 High, int32 Low = 0)
    {
        return Number(Obj.TryGetField(Name), Out, Low, High);
    }

    bool Optional(const FJsonObject& Obj, FStringView Name, int32& Out, int32 High, int32 Low = 0)
    {
        return !Obj.HasField(Name) || Int(Obj, Name, Out, High, Low);
    }

    bool Flag(const FJsonObject& Obj, FStringView Name, bool& Out)
    {
        return !Obj.HasField(Name) || (Obj.HasTypedField(Name, EJson::Boolean) && Obj.TryGetBoolField(Name, Out));
    }

    bool Bestiary(const FJsonObject& Root, FSnapshot& Target)
    {
        if (!Root.HasField(TEXT("bestiary"))) return true;
        const FRows* Counters = nullptr;
        if (!Root.TryGetArrayField(TEXT("bestiary"), Counters) || !Counters || Counters->Num() != SpeciesCount) return false;
        Target.Encounters.Reserve(SpeciesCount);
        for (const auto& Entry : *Counters)
        {
            int32 Count = 0;
            // Old v1 exports could contain a signed PlayerPrefs value before BestiaryLog.Read clamped it.
            if (!Number(Entry, Count, MIN_int32, MAX_int32)) return false;
            Target.Encounters.Add(FMath::Max(0, Count));
        }
        return true;
    }

    bool Preferences(const FJsonObject& Prefs, FSnapshot& Target)
    {
        int32 Encoded = -1, Music = 0, Voices = 0, Meter = 0;
        if (!Optional(Prefs, TEXT("Quality"), Encoded, 3, -1) ||
            !Optional(Prefs, TEXT("Volume"), Target.Volume, 100) ||
            !Optional(Prefs, TEXT("MusicMuted"), Music, 1) ||
            !Optional(Prefs, TEXT("VoicesMuted"), Voices, 1) ||
            !Optional(Prefs, TEXT("meter"), Meter, 1) ||
            !Optional(Prefs, TEXT("inboxRead"), Target.InboxRead, 3) ||
            !Optional(Prefs, TEXT("inboxDeleted"), Target.InboxDeleted, 3) ||
            !Optional(Prefs, TEXT("noticesRead"), Target.NoticesRead, 7)) return false;
        // Unity inserted Medium later, preserving the old numeric IDs for High and Ultra.
        constexpr int32 Decoded[] = {0, 2, 3, 1};
        if (Encoded >= 0) Target.Quality = Decoded[Encoded];
        Target.bMusicMuted = Music != 0;
        Target.bVoicesMuted = Voices != 0;
        Target.bMeter = Meter != 0;
        if (Prefs.HasField(TEXT("nick")))
        {
            if (!Prefs.HasTypedField(TEXT("nick"), EJson::String) ||
                !Prefs.TryGetStringField(TEXT("nick"), Target.Nick)) return false;
            Target.Nick.TrimStartAndEndInline();
            if (Target.Nick.Len() < 3 || Target.Nick.Len() > 20) return false;
            for (const TCHAR Ch : Target.Nick)
                if (Ch < 32 || (Ch >= 127 && Ch <= 159) || Ch == 0x2028 || Ch == 0x2029) return false;
        }
        return true;
    }

    // Same rank budget and prerequisites as Campaign/Hangar/PilotTalents.cs.
    bool ValidTalents(int32 Level, int32 Bits)
    {
        int32 Budget = 0;
        for (const int32 Grant : {2,3,4,6,8,10,12,15,18,22,26,30})
            if (Level >= Grant) ++Budget;
        constexpr int32 Required[] = {2,6,12};
        for (int32 Slot = 0; Slot < 6; ++Slot)
        {
            const int32 Rank = (Bits >> (2 * Slot)) & 3;
            Budget -= Rank;
            if (Rank && (Level < Required[Slot % 3] ||
                (Slot % 3 && ((Bits >> (2 * (Slot - 1))) & 3) < 2))) return false;
        }
        return Budget >= 0;
    }

    bool Tracks(const FJsonObject& Root, const FJsonObject& Career, FSnapshot& Target)
    {
        const FRows *Classes = nullptr, *Talents = nullptr;
        if (!Career.TryGetArrayField(TEXT("classes"), Classes) || Classes->Num() != ExportClassCount ||
            !Root.TryGetArrayField(TEXT("talents"), Talents) || Talents->Num() != ExportClassCount) return false;
        for (int32 I = 0; I < ExportClassCount; ++I)
        {
            const FJsonObject* Row = AsObject((*Classes)[I]);
            FTrack& T = Target.Classes.AddDefaulted_GetRef();
            if (!Row || !Int(*Row, TEXT("level"), T.Level, FFrontierCareerStats::MaxLevel, 1) ||
                !Number((*Talents)[I], T.Talents, 0, 4095) || !ValidTalents(T.Level, T.Talents)) return false;
            FFrontierCareerStats Stats;
            Stats.Level = T.Level;
            if (!Int(*Row, TEXT("experience"), T.Experience, FMath::Max(0, Stats.Threshold() - 1))) return false;
        }
        return true;
    }

    bool DecodeItem(const FJsonObject& Row, bool bArmor, bool bPending, FItem& Item)
    {
        constexpr int32 AllKits = (1 << 20) - 1; // five roles plus three parked presets each
        constexpr int32 Equipped = (1 << ExportClassCount) - 1;
        if (!Int(Row, TEXT("grade"), Item.Grade, 5) ||
            !Int(Row, TEXT("stars"), Item.Stars, 5) ||
            !Flag(Row, TEXT("favorite"), Item.bFavorite)) return false;
        if (bArmor)
        {
            if (!Int(Row, TEXT("type"), Item.ArmorType, 5) ||
                !Int(Row, TEXT("weight"), Item.Weight, 2) ||
                !Int(Row, TEXT("roles"), Item.MainMask, AllKits)) return false;
        }
        else
        {
            if (!Row.HasTypedField(TEXT("id"), EJson::String) || !Row.TryGetStringField(TEXT("id"), Item.Id) ||
                Item.Id.IsEmpty() || Item.Id.Len() > 128 ||
                !Int(Row, TEXT("mainMask"), Item.MainMask, AllKits) ||
                !Int(Row, TEXT("sideMask"), Item.SideMask, AllKits) ||
                !Int(Row, TEXT("moduleMask"), Item.ModuleMask, AllKits) ||
                (Item.MainMask & Item.SideMask) || ((Item.MainMask | Item.SideMask) && Item.ModuleMask)) return false;
        }
        if (Row.HasField(TEXT("work")))
        {
            const FJsonObject* Work = Child(Row, TEXT("work"));
            if (!Work || !Int(*Work, TEXT("rank"), Item.Rank, 20) ||
                !Int(*Work, TEXT("fitting"), Item.Fitting, 3) ||
                !Int(*Work, TEXT("livery"), Item.Livery, 5)) return false;
        }
        Item.bPending = bPending;
        if (bPending && (Item.MainMask | Item.SideMask | Item.ModuleMask)) return false;
        // Unity parks A/B/C on bits 5..19 of the exact same copy.
        Item.ParkedMain = (Item.MainMask | Item.ModuleMask) & ~Equipped;
        Item.ParkedSide = Item.SideMask & ~Equipped;
        Item.MainMask &= Equipped;
        Item.SideMask &= Equipped;
        Item.ModuleMask &= Equipped;
        return true;
    }

    bool Append(const FJsonObject& Source, bool bArmor, bool bPending, FSnapshot& Target)
    {
        const FRows* Items = nullptr;
        if (!Source.TryGetArrayField(bArmor ? TEXT("outfits") : TEXT("items"), Items) ||
            Items->Num() > MaxItems - Target.Items.Num()) return false;
        for (const auto& Value : *Items)
        {
            const FJsonObject* Row = AsObject(Value);
            if (!Row || !DecodeItem(*Row, bArmor, bPending, Target.Items.AddDefaulted_GetRef())) return false;
        }
        return true;
    }

    bool Stash(const FJsonObject& Stock, const FJsonObject& Gear, FSnapshot& Target)
    {
        const FRows *Materials = nullptr, *Armor = nullptr;
        if (!Int(Stock, TEXT("credits"), Target.Credits, MAX_int32) ||
            !Int(Stock, TEXT("premium"), Target.Premium, MAX_int32) ||
            !Optional(Stock, TEXT("antimatterFragments"), Target.Fragments, 4) ||
            !Stock.TryGetArrayField(TEXT("materials"), Materials) || Materials->Num() != 6 ||
            !Stock.TryGetArrayField(TEXT("armor"), Armor) || Armor->Num() != 6) return false;

        int32 Active = 0;
        const FRows* Cursor = nullptr;
        if (Gear.TryGetArrayField(TEXT("activePresets"), Cursor) && Cursor && Cursor->Num()==ExportClassCount)
        {
            for (int32 I=0;I<ExportClassCount;++I)
            {
                int32 Preset=0;
                if (Number((*Cursor)[I],Preset,0,2)) Target.Classes[I].ActiveBuild=Preset;
            }
        }
        if (!Int(Gear, TEXT("role"), Target.Role, 4) || !Append(Gear, false, false, Target) ||
            !Int(Gear, TEXT("active"), Active, Target.Items.Num() - 1) ||
            !(Target.Items[Active].MainMask & (1 << Target.Role))) return false;
        int32 Main = 0, Side = 0;
        for (const FItem& Item : Target.Items)
        {
            if ((Main & Item.MainMask) || (Side & Item.SideMask)) return false;
            Main |= Item.MainMask;
            Side |= Item.SideMask;
        }
        // Armor totals are a derived index. Counting them as items would double the player's stock.
        const int32 ArmorStart = Target.Items.Num();
        if (!Append(Stock, true, false, Target)) return false;
        int32 ByGrade[6] = {}, Worn[6] = {};
        for (int32 I = ArmorStart; I < Target.Items.Num(); ++I)
        {
            const FItem& Part = Target.Items[I];
            ++ByGrade[Part.Grade];
            if (Worn[Part.ArmorType] & Part.MainMask) return false;
            Worn[Part.ArmorType] |= Part.MainMask;
        }
        for (int32 I = 0; I < 6; ++I)
        {
            int32 Total = 0;
            if (!Number((*Materials)[I], Target.Materials.AddDefaulted_GetRef(), 0, MAX_int32) ||
                !Number((*Armor)[I], Total, 0, MaxItems) || Total != ByGrade[I]) return false;
        }
        if (!Stock.HasField(TEXT("cargo"))) return true;
        const FJsonObject* Cargo = Child(Stock, TEXT("cargo"));
        return Cargo && Append(*Cargo, false, true, Target) && Append(*Cargo, true, true, Target);
    }
}

bool Read(const FString& Json, FSnapshot& Out)
{
    if (Json.IsEmpty() || Json.Len() > MaxBytes || FTCHARToUTF8(*Json, Json.Len()).Length() > MaxBytes) return false;
    TSharedPtr<FJsonObject> Root;
    const auto Reader = TJsonReaderFactory<>::Create(Json);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root) return false;
    int32 Version = 0;
    FString Format;
    if (!Root->TryGetStringField(TEXT("format"), Format) || Format != TEXT("Frontier.Unity") ||
        !Int(*Root, TEXT("version"), Version, 1, 1)) return false;
    const FJsonObject* Career = Child(*Root, TEXT("career"));
    const FJsonObject* Gear = Child(*Root, TEXT("gear"));
    const FJsonObject* Prefs = Child(*Root, TEXT("preferences"));
    const FJsonObject* Stock = Career ? Child(*Career, TEXT("stock")) : nullptr;
    FSnapshot Next;
    if (!Career || !Gear || !Prefs || !Stock || !Tracks(*Root, *Career, Next) ||
        !Stash(*Stock, *Gear, Next) || !Preferences(*Prefs, Next) || !Bestiary(*Root, Next) ||
        !Optional(*Prefs, TEXT("edenModule"), Next.EdenModule, 2) ||
        !Optional(*Prefs, TEXT("view"), Next.View, 2) ||
        !Optional(*Prefs, TEXT("avatar"), Next.Avatar, 23) ||
        !Optional(*Prefs, TEXT("lastLanding"), Next.LastLanding, 16, 1) ||
        !Flag(*Prefs, TEXT("swap"), Next.bSwap) ||
        !Flag(*Prefs, TEXT("english"), Next.bEnglish) ||
        !Flag(*Prefs, TEXT("effectsMuted"), Next.bEffectsMuted)) return false;
    Next.LastLanding=FrontierMissions::FromSave(Next.LastLanding);
    Out = MoveTemp(Next);
    return true;
}
}

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierUnityTest, "Frontier.Data.UnitySnapshot",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)

bool FFrontierUnityTest::RunTest(const FString&)
{
    const FString Fixture = TEXT(R"json({
        "format":"Frontier.Unity","version":1,"preferences":{"view":2,"english":true,"swap":true,"edenModule":1,"lastLanding":16},
        "talents":[1,0,0,0,0],
        "career":{"classes":[{"level":2,"experience":3},{"level":1,"experience":0},{"level":1,"experience":1},
            {"level":100,"experience":0},{"level":1,"experience":0}],
            "stock":{"credits":47,"premium":2,"materials":[1,2,0,0,0,0],"armor":[0,1,0,0,0,0],
                "outfits":[{"type":3,"weight":2,"roles":16,"grade":1,"stars":0}],
                "cargo":{"items":[{"id":"Cyclone","grade":0,"stars":0,"mainMask":0,"sideMask":0,"moduleMask":0}],"outfits":[]}}},
        "gear":{"role":4,"active":0,"items":[{"id":"Cyclone","grade":0,"stars":0,
            "favorite":true,"mainMask":528,"sideMask":0,"moduleMask":0,"work":{"rank":3,"fitting":2,"livery":1}}]}
    })json");
    FrontierUnity::FSnapshot Saved;
    if (!TestTrue(TEXT("Unity profile"), FrontierUnity::Read(Fixture, Saved))) return false;
    TestEqual(TEXT("Legacy Unity landing"),Saved.LastLanding,15);
    TestTrue(TEXT("profile and levels"), Saved.Classes.Num() == 5 && Saved.Classes[0].Talents == 1 &&
        Saved.Classes[2].Experience == 1 && Saved.Classes[3].Level == 100 && Saved.bSwap && Saved.bEnglish &&
        Saved.EdenModule == 1 && Saved.View == 2 && Saved.Credits == 47 && Saved.Premium == 2);
    TestTrue(TEXT("one equipped, one armor, one pending"), Saved.Items.Num() == 3 &&
        Saved.Items[0].MainMask == 16 && Saved.Items[0].ParkedMain==512 && Saved.Items[0].Rank == 3 && Saved.Items[0].bFavorite &&
        Saved.Items[1].ArmorType == 3 && Saved.Items[1].Weight == 2 && Saved.Items[2].bPending);
    TestTrue(TEXT("Legacy documents retain default options"), Saved.Quality == -1 && Saved.Volume == 100 &&
        !Saved.bMusicMuted && Saved.Nick.IsEmpty() && Saved.InboxRead == 0);
    TestTrue(TEXT("Legacy documents omit species counters"), Saved.Encounters.IsEmpty());
    const FString Populated = Fixture.Replace(TEXT("\"version\":1"),
        TEXT(R"json("version":1,"bestiary":[-7,1,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2147483647])json"));
    FrontierUnity::FSnapshot Known;
    TestTrue(TEXT("Unity discovery offset and signed legacy counters"), FrontierUnity::Read(Populated, Known) &&
        Known.Encounters.Num() == 26 && Known.Encounters[0] == 0 && Known.Encounters[1] == 1 &&
        Known.Encounters[2] == 2 && Known.Encounters[25] == MAX_int32);
    for (const TCHAR* Invalid : {TEXT("2147483648"), TEXT("-2147483649"), TEXT("1.5"), TEXT("null"),
                                 TEXT("\"9\""), TEXT("0,0")})
        TestFalse(TEXT("Malformed species counter or length"), FrontierUnity::Read(
            Populated.Replace(TEXT("2147483647"), Invalid), Known));
    TestFalse(TEXT("Truncated bestiary"), FrontierUnity::Read(Populated.Replace(TEXT("-7,1,2,"), TEXT("1,2,")), Known));
    TestTrue(TEXT("Failed import preserves species records"), Known.Encounters.Num() == 26 && Known.Encounters[25] == MAX_int32);
    constexpr int32 Decoded[] = {0, 2, 3, 1};
    for (int32 Id = 0; Id < 4; ++Id)
    {
        const FString Extra = FString::Printf(TEXT(R"json("view":2,"nick":"Pilot","inboxRead":2,"inboxDeleted":1,
            "noticesRead":5,"Volume":70,"MusicMuted":1,"VoicesMuted":1,"meter":1,"Quality":%d)json"), Id);
        FrontierUnity::FSnapshot Imported;
        TestTrue(TEXT("Audio, graphics and account options"), FrontierUnity::Read(
            Fixture.Replace(TEXT("\"view\":2"), *Extra), Imported) && Imported.Quality == Decoded[Id] &&
            Imported.Volume == 70 && Imported.bMusicMuted && Imported.bVoicesMuted && Imported.bMeter &&
            Imported.Nick == TEXT("Pilot") && Imported.InboxRead == 2 && Imported.InboxDeleted == 1 &&
            Imported.NoticesRead == 5);
    }
    auto Reject = [&](const TCHAR* From, const TCHAR* To)
    {
        TestFalse(From, FrontierUnity::Read(Fixture.Replace(From, To), Saved));
    };
    Reject(TEXT("\"version\":1"), TEXT("\"version\":2"));
    Reject(TEXT("\"view\":2"), TEXT("\"view\":3"));
    Reject(TEXT("\"view\":2"), TEXT("\"Quality\":4"));
    Reject(TEXT("\"view\":2"), TEXT("\"Volume\":101"));
    Reject(TEXT("\"view\":2"), TEXT("\"nick\":\"ab\""));
    Reject(TEXT("\"view\":2"), TEXT("\"nick\":\"Joe\\nPilot\""));
    Reject(TEXT("\"view\":2"), TEXT("\"inboxDeleted\":4"));
    Reject(TEXT("\"view\":2"), TEXT("\"noticesRead\":8"));
    Reject(TEXT("\"credits\":47"), TEXT("\"credits\":2147483648"));
    Reject(TEXT("\"level\":2"), TEXT("\"level\":1.5"));
    Reject(TEXT("\"experience\":3"), TEXT("\"experience\":108"));
    Reject(TEXT("[1,0,0,0,0]"), TEXT("[4,0,0,0,0]"));
    Reject(TEXT("\"active\":0"), TEXT("\"active\":1"));
    Reject(TEXT("\"mainMask\":528"), TEXT("\"mainMask\":512"));
    Reject(TEXT("\"rank\":3"), TEXT("\"rank\":21"));
    Reject(TEXT("\"roles\":16"), TEXT("\"roles\":-1"));
    Reject(TEXT("\"type\":3"), TEXT("\"type\":6"));
    Reject(TEXT("\"grade\":1"), TEXT("\"grade\":2"));
    TestFalse(TEXT("truncated"), FrontierUnity::Read(Fixture.LeftChop(7), Saved));
    TestTrue(TEXT("invalid input leaves previous snapshot intact"), Saved.Credits == 47 && Saved.Items.Num() == 3);
    return true;
}
#endif
