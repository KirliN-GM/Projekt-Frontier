#pragma once

#include "CoreMinimal.h"
#include "Internationalization/TextChar.h"

// Keep the exact spelling in the profile. Build a folded key only when
// searching the directory. Reject pasted whitespace, including at the edges.
namespace FrontierCallsign
{
    inline bool Valid(const FString& Value)
    {
        if (Value.Len()<3 || Value.Len()>20) return false;
        int32 Count=0;
        for (int32 Pos=0; Pos<Value.Len(); ++Count)
        {
            int32 Width=0;
            const UTF32CHAR Code=FTextChar::GetCodepoint(*Value+Pos,&Width);
            if (Width<1 || Pos+Width>Value.Len()) return false;
            bool Allowed=FTextChar::IsAlnum(Code);
#if !UE_ENABLE_ICU
            // Same fallback as the directory on non-ICU hosts.
            if (!Allowed && Code && Code<=0xffff)
                Allowed=FCString::Strchr(TEXT("ĄĆĘŁŃÓŚŹŻąćęłńóśźż"),TCHAR(Code))!=nullptr;
#endif
            if (!Allowed) return false;
            Pos+=Width;
        }
        return Count>=3;
    }
}
