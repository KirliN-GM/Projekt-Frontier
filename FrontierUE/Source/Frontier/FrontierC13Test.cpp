#include "FrontierSquad.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "FrontierC13Local.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierC13Local, "Frontier.C13.LocalDirectory",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FFrontierC13Local::RunTest(const FString&)
{
    int32 Port = 0;
    if (!FParse::Value(FCommandLine::Get(), TEXT("FrontierC13Port="), Port))
    {
        AddInfo(TEXT("Use Tools/CheckC13.ps1 to run the local service scenario."));
        return true;
    }
    if (Port<1024 || Port>65535) return false;
    FrontierC13::FProbe Api{Port, nullptr};
    FFrontierSquad Squad;
    constexpr int32 Count = FFrontierSquad::Capacity+1;
    FString Sessions[Count];
    int32 Ids[Count]{};
    if (!TestTrue(TEXT("Incompatible version refused"),
        Api.Post(TEXT("register"), TEXT("{\"name\":\"OldBuild\",\"version\":\"0.0.1\"}"), TEXT(""),409)
        && Api.Data->GetStringField(TEXT("error"))==TEXT("version"))) return false;
    for (int32 i=0;i<Count;++i)
    {
        const FString Name = FString::Printf(TEXT("Pilot%dQA"), i+1);
        const FString Form = FString::Printf(TEXT("{\"name\":\"%s\",\"version\":\"0.1.12\"}"), *Name);
        if (!TestTrue(TEXT("Register ephemeral local pilot"),
            Api.Post(TEXT("register"),Form,TEXT(""),200)
            && Api.Data->TryGetStringField(TEXT("token"),Sessions[i]) && !Sessions[i].IsEmpty()
            && Api.Data->TryGetNumberField(TEXT("id"),Ids[i]) && Squad.Register(Ids[i],Name))) return false;
    }
    int32 Lobby = 0;
    if (!TestTrue(TEXT("Create private lobby"),
        Api.Post(TEXT("create"),TEXT("{\"map\":15,\"role\":5,\"pin\":\"042\"}"),Sessions[0],200)
        && Api.Data->TryGetNumberField(TEXT("lobby"),Lobby) && Lobby>0
        && Squad.Create(Ids[0],15,5,TEXT("042")))) return false;
    const int32 Local = Squad.RoomOf(Ids[0]);
    auto Join = [&](int32 i,const FString& Pin,int32 Status)
    {
        const auto Form = FString::Printf(TEXT("{\"lobby\":%d,\"pin\":\"%s\",\"role\":5}"), Lobby,*Pin);
        if (!Api.Post(TEXT("join"),Form,Sessions[i],Status)) return false;
        if (Squad.Join(Ids[i],Local,5,Pin)!=(Status==200)) return false;
        return Status==200 ? Api.Data->GetIntegerField(TEXT("players"))==Squad.Room(Local).Members.Num()
            : Api.Data->GetStringField(TEXT("error"))==(Status==403?TEXT("pin"):TEXT("full"));
    };
    if (!TestTrue(TEXT("Incorrect PIN"),Join(1,TEXT("123"),403)) ||
        !TestTrue(TEXT("Member 2, same class"),Join(1,TEXT("042"),200)) ||
        !TestTrue(TEXT("Read room list from another account"),Api.Post(TEXT("list"),TEXT("{}"),Sessions[2],200))) return false;
    const TArray<TSharedPtr<FJsonValue>>* Items=nullptr;
    if (!TestTrue(TEXT("Exactly one listed room"),Api.Data->TryGetArrayField(TEXT("lobbies"),Items) && Items->Num()==1)) return false;
    const auto Item=(*Items)[0]->AsObject();
    const auto View=Squad.Room(Local);
    if (!TestTrue(TEXT("Directory snapshot agrees with UE and omits credentials"),
        Item.IsValid() && Item->GetIntegerField(TEXT("lobby"))==Lobby && Item->GetIntegerField(TEXT("map"))==View.Map
        && Item->GetIntegerField(TEXT("players"))==View.Members.Num() && Item->GetBoolField(TEXT("private"))==View.bPrivate
        && !Item->HasField(TEXT("pin")) && !Item->HasField(TEXT("token")) && !Item->HasField(TEXT("key")))) return false;
    if (!TestTrue(TEXT("Member 3"),Join(2,TEXT("042"),200)) ||
        !TestTrue(TEXT("No seat 4"),Join(3,TEXT("042"),409)) ||
        !TestTrue(TEXT("Read member view"),Api.Post(TEXT("room"),TEXT("{}"),Sessions[1],200))) return false;
    const auto Roster=Squad.Room(Local);
    if (!TestTrue(TEXT("No phantom members"),Api.Data->TryGetArrayField(TEXT("members"),Items) &&
        Items->Num()==Roster.Members.Num() && Items->Num()==FFrontierSquad::Capacity)) return false;
    for (int32 i=0;i<Items->Num();++i)
    {
        auto Player=(*Items)[i]->AsObject();
        if (!TestTrue(TEXT("Order, name and class"), Player.IsValid()
            && Player->GetStringField(TEXT("name"))==Roster.Members[i].Name
            && Player->GetIntegerField(TEXT("role"))==Roster.Members[i].Role)) return false;
    }
    const FString Target=TEXT("{\"name\":\"pilot3qa\"}");
    if (!TestTrue(TEXT("Guest cannot remove another player"),
        Api.Post(TEXT("kick"),Target,Sessions[1],403) && !Squad.Kick(Ids[1],Ids[2])) ||
        !TestTrue(TEXT("Host can remove by case-insensitive name"),
        Api.Post(TEXT("kick"),Target,Sessions[0],200) && Squad.Kick(Ids[0],Ids[2]))) return false;
    const FString Return=FString::Printf(TEXT("{\"lobby\":%d,\"pin\":\"042\"}"),Lobby);
    if (!TestTrue(TEXT("Removal persists despite correct PIN"),
        Api.Post(TEXT("join"),Return,Sessions[2],403) && Api.Data->GetStringField(TEXT("error"))==TEXT("kicked")
        && !Squad.Join(Ids[2],Local,5,TEXT("042")))) return false;
    if (!TestTrue(TEXT("Confirm mutual friendship"),
        Api.Post(TEXT("friend"),TEXT("{\"name\":\"PILOT4qa\"}"),Sessions[0],200)
        && !Api.Data->GetBoolField(TEXT("mutual"))
        && Api.Post(TEXT("friend"),TEXT("{\"name\":\"pilot1QA\"}"),Sessions[3],200)
        && Api.Data->GetBoolField(TEXT("mutual")) && Squad.Friend(Ids[0],Ids[3]))) return false;
    if (!TestTrue(TEXT("Friend joins by invite without PIN"),
        Api.Post(TEXT("invite"),TEXT("{\"name\":\"Pilot4QA\",\"via\":\"friend\"}"),Sessions[0],200)
        && Squad.InviteFriend(Ids[0],Ids[3]) && Join(3,TEXT(""),200))) return false;
    if (!TestTrue(TEXT("Late class selection visible to host"),
        Api.Post(TEXT("choose"),TEXT("{\"role\":1}"),Sessions[3],200) && Squad.Choose(Ids[3],1)
        && Api.Post(TEXT("room"),TEXT("{}"),Sessions[0],200)
        && Api.Data->TryGetArrayField(TEXT("members"),Items) && Items->Num()==3
        && (*Items)[2]->AsObject()->GetStringField(TEXT("name"))==Squad.Member(Ids[3]).Name
        && (*Items)[2]->AsObject()->GetIntegerField(TEXT("role"))==Squad.Member(Ids[3]).Role)) return false;
    if (!TestTrue(TEXT("The local UE roster can start"),Squad.Start(Ids[0])
        && Squad.CanAct(Ids[0]) && Squad.CanAct(Ids[1]) && Squad.CanAct(Ids[3]) && !Squad.CanAct(Ids[2]))) return false;
    UE_LOG(LogTemp, Display, TEXT("FRONTIER_C13 PASS requests=%d accounts=%d seats=%d"),Api.Calls, Count, Items->Num());
    return true;
}
#endif
