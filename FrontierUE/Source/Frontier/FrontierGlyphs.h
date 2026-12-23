#pragma once

#include "CoreMinimal.h"

class AHUD;
class UCanvas;
class UFont;
struct FSlateFontInfo;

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

// Canvas text uses a single measured face for both layout and rendering.
UFont* CaptionFont();
float CaptionScale(const UFont* Font, float Scale);
FSlateFontInfo CaptionStyle(float PointSize, bool Bold = true);
void DrawCaption(UCanvas& Canvas, const FString& Value, FVector2D Anchor, double Width,
                 float PointSize, FLinearColor Color, float Alignment, bool Bold = true);
}
