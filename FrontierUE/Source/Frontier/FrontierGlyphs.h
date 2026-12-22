#pragma once

#include "CoreMinimal.h"

class AHUD;

namespace FrontierDeck
{
enum class EIcon : uint8
{
    Pilot, GearBag, Crate, Base, Mail, Shield, Shop, Calendar, Beast, Classes,
    Globe, Weapon, Settings, Power, Arrow, Lock, Back, Launch, Exit, Orbit,
    Sound, Display, Language, Control, Pause, Camera, Swap
};

// X and Y are the centre of a square of Size screen pixels.
void Glyph(AHUD& HUD, EIcon Icon, float X, float Y, float Size, FLinearColor Color);
}
