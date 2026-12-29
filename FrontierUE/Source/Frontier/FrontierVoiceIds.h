#pragma once

// Persisted IDs 0..2 are the original Nova, Atlas and Echo recordings.
namespace FrontierPilotVoice
{
    inline constexpr int OriginalVoices=3, ExtraVoices=4, Voices=OriginalVoices+ExtraVoices;
    inline constexpr bool ValidVoice(int Id) {return Id>=0 && Id<Voices;}
}
