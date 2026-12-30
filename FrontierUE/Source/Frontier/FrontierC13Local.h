#pragma once
#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR && PLATFORM_WINDOWS
#include "Dom/JsonObject.h"
#include "IPAddress.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sockets.h"
#include "SocketSubsystem.h"

namespace FrontierC13
{
// Editor-only interoperability check. No real account data, DNS, HTTP plugins,
// redirects or remote hosts. All inputs are ASCII fixtures, responses are UTF-8.
struct FProbe
{
    int32 Port;
    TSharedPtr<FJsonObject> Data;
    int32 Calls = 0;

    bool Post(const FString& Path, const FString& Body, const FString& Session, int32 Expected)
    {
        Data.Reset();
        ++Calls;
        auto* Sub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
        if (!Sub) return false;
        auto Address = Sub->CreateInternetAddr(FNetworkProtocolTypes::IPv4);
        bool Valid = false;
        Address->SetIp(TEXT("127.0.0.1"), Valid);
        Address->SetPort(Port);
        auto* Peer = Valid ? Sub->CreateSocket(NAME_Stream, TEXT("FrontierC13QA"), FNetworkProtocolTypes::IPv4) : nullptr;
        if (!Peer) return false;
        ON_SCOPE_EXIT { Peer->Close(); Sub->DestroySocket(Peer); };
        if (!Peer->Connect(*Address) || Session.Contains(TEXT("\r")) || Session.Contains(TEXT("\n"))) return false;
        const FString Auth = Session.IsEmpty() ? FString() : TEXT("Authorization: Bearer ") + Session + TEXT("\r\n");
        const FString Message = FString::Printf(
            TEXT("POST /v1/%s HTTP/1.0\r\nHost: 127.0.0.1:%d\r\nConnection: close\r\nContent-Type: application/json\r\n%sContent-Length: %d\r\n\r\n%s"),
            *Path, Port, *Auth, Body.Len(), *Body);
        FTCHARToUTF8 Wire(*Message);
        for (int32 Pos=0; Pos<Wire.Length();)
        {
            int32 Sent = 0;
            if (!Peer->Send(reinterpret_cast<const uint8*>(Wire.Get()) + Pos, Wire.Length()-Pos, Sent) || Sent<=0) return false;
            Pos += Sent;
        }
        TArray<uint8> Reply;
        const double Limit = FPlatformTime::Seconds() + 4.;
        while (Reply.Num()<32768 && FPlatformTime::Seconds()<Limit)
        {
            if (!Peer->Wait(ESocketWaitConditions::WaitForRead, FTimespan::FromMilliseconds(150))) continue;
            uint8 Chunk[2048];
            int32 Count = 0;
            if (!Peer->Recv(Chunk, sizeof Chunk, Count) || Count<=0) break;
            Reply.Append(Chunk, Count);
        }
        if (Reply.IsEmpty() || Reply.Num()>=32768) return false;
        Reply.Add(0);
        const FString Raw(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Reply.GetData())));
        FString Headers, Payload;
        if (!Raw.Split(TEXT("\r\n\r\n"), &Headers, &Payload) ||
            !Headers.StartsWith(FString::Printf(TEXT("HTTP/1.0 %d "), Expected))) return false;
        return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Payload), Data) && Data.IsValid();
    }
};
}

#endif
