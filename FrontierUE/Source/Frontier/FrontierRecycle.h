#pragma once

// Keep the bit assignments stable across releases. Zero is the pre-filter
// save value. It always leaves the feature disabled.
namespace FrontierRecycle
{
    enum EFlag : int
    {
        Enabled=1, Weapons=2, Armor=4, Common=8, Uncommon=16, Rare=32,
        IncludeEqual=64, KeepTwo=128
    };
    inline constexpr int Grades=Common|Uncommon|Rare;
    inline constexpr int Types=Weapons|Armor;
    inline constexpr int All=Enabled|Types|Grades|IncludeEqual|KeepTwo;
    inline constexpr int Preset=Types|Common|IncludeEqual;
    inline constexpr int Units=2;
    constexpr bool Valid(int Rules)
    {
        return !(Rules & ~All) && (!(Rules & Enabled) || ((Rules & Types) && (Rules & Grades)));
    }
    constexpr int Safe(int Rules)
    {
        return Rules && Valid(Rules) ? Rules : Preset;
    }
}
