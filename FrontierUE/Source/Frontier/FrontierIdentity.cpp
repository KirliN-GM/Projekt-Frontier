#include "FrontierIdentity.h"
#include "Misc/Crc.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

namespace FrontierIdentity
{
    // Bump when an existing object changes meaning. The full catalog is
    // also matched, including every authored anchor, before state is applied.
    static constexpr uint32 Schema=0x46520401;
    static constexpr int32 Budget=1024*1024;

    static bool Transfer(FArchive& Ar,const FString& Expected,FFrontierObjectState& S)
    {
        FTCHARToUTF8 KeyBytes(*Expected);
        int32 Size=KeyBytes.Length();
        Ar << Size;
        if (Ar.IsError() || Size!=KeyBytes.Length() || Size<1 || Size>512) return false;
        uint8 Buffer[512];
        if (Ar.IsSaving()) FMemory::Memcpy(Buffer,KeyBytes.Get(),Size);
        Ar.Serialize(Buffer,Size);
        if (Ar.IsError() || FMemory::Memcmp(Buffer,KeyBytes.Get(),Size)!=0) return false;
        Ar << S.X << S.Y << S.Z << S.Flags << S.At.X << S.At.Y << S.At.Z;
        return !Ar.IsError() && S.Valid();
    }
}

bool FFrontierObjects::Encode(int32 Map,int32 Crew,TArray<uint8>& Bytes) const
{
    Bytes.Reset();
    if (Rows.IsEmpty()) return false;
    FMemoryWriter Ar(Bytes);
    uint32 Version=FrontierIdentity::Schema;
    int32 Count=Rows.Num();
    Ar << Version << Map << Crew << Count;
    TArray<FString> Keys;
    Rows.GetKeys(Keys);
    Keys.Sort([](const FString& A,const FString& B){return A.Compare(B,ESearchCase::CaseSensitive)<0;});
    for (const auto& Key:Keys)
    {
        auto State=Rows.FindChecked(Key);
        if (!FrontierIdentity::Transfer(Ar,Key,State)) return false;
    }
    uint32 Checksum=FCrc::MemCrc32(Bytes.GetData(),Bytes.Num());
    Ar << Checksum;
    return !Ar.IsError() && Bytes.Num()<=FrontierIdentity::Budget;
}

bool FFrontierObjects::Decode(int32 Map,int32 Crew,const TArray<uint8>& Bytes,const FFrontierObjects& Catalog)
{
    if (Bytes.Num()<20 || Bytes.Num()>FrontierIdentity::Budget || Catalog.Num()==0) return false;
    const int32 Payload=Bytes.Num()-4;
    uint32 Tail=0;
    FMemory::Memcpy(&Tail,Bytes.GetData()+Payload,4);
    if (FCrc::MemCrc32(Bytes.GetData(),Payload)!=Tail) return false;
    FMemoryReader Ar(Bytes);
    uint32 Version=0;
    int32 SavedMap=0,SavedCrew=0,Count=0;
    Ar << Version << SavedMap << SavedCrew << Count;
    if (Version!=FrontierIdentity::Schema || SavedMap!=Map || SavedCrew!=Crew || Count!=Catalog.Num()) return false;
    TArray<FString> Keys;
    Catalog.Rows.GetKeys(Keys);
    Keys.Sort([](const FString& A,const FString& B){return A.Compare(B,ESearchCase::CaseSensitive)<0;});
    FFrontierObjects Result;
    for (const auto& Key:Keys)
    {
        FFrontierObjectState State;
        if (!FrontierIdentity::Transfer(Ar,Key,State) || !Result.Add(Key,State)) return false;
    }
    if (Ar.IsError() || Ar.Tell()!=Payload) return false;
    Rows=MoveTemp(Result.Rows);
    return true;
}
