#include "FrontierGlyphs.h"

#include "GameFramework/HUD.h"
#include <initializer_list>

namespace FrontierDeck
{
namespace
{
// The same 24-unit grid and stroke weight serve the narrow rail and large navigation buttons.
struct FIconInk
{
    AHUD& HUD;
    float Left, Top, Scale, Weight;
    FLinearColor Color;

    void Line(float AX, float AY, float BX, float BY, float Width = 1.f) const
    {
        HUD.DrawLine(Left + Scale * AX, Top + Scale * AY,
                     Left + Scale * BX, Top + Scale * BY, Color, Weight * Width);
    }

    void Path(std::initializer_list<FVector2f> Points) const
    {
        auto Previous = Points.begin();
        for (auto Next = Previous + 1; Next != Points.end(); ++Next)
        {
            Line(Previous->X, Previous->Y, Next->X, Next->Y);
            Previous = Next;
        }
    }

    void Block(float X, float Y, float W, float H) const
    {
        HUD.DrawRect(Color, Left + Scale * X, Top + Scale * Y, Scale * W, Scale * H);
    }

    // Clockwise angles in screen space, starting at three o'clock.
    void Arc(float CX, float CY, float RX, float RY, float Start = 0.f, float Sweep = 360.f, float Tilt = 0.f) const
    {
        const int32 Count = FMath::Max(6, FMath::CeilToInt(Sweep / 15.f));
        float S, C;
        FMath::SinCos(&S, &C, FMath::DegreesToRadians(Tilt));
        FVector2f Last(0,0);
        for (int32 I = 0; I <= Count; ++I)
        {
            float SinAngle, CosAngle;
            FMath::SinCos(&SinAngle, &CosAngle, FMath::DegreesToRadians(Start + Sweep * I / Count));
            const FVector2f Point(CX + C * RX * CosAngle - S * RY * SinAngle,
                                  CY + S * RX * CosAngle + C * RY * SinAngle);
            if (I > 0) Line(Last.X, Last.Y, Point.X, Point.Y);
            Last = Point;
        }
    }
};
}

void Glyph(AHUD& HUD, EIcon Icon, float X, float Y, float Size, FLinearColor Color)
{
    if (Size <= 0.f || Color.A <= 0.f) return;
    const FIconInk Ink{HUD, X - Size * .5f, Y - Size * .5f, Size / 24.f, FMath::Max(1.f, Size * .073f), Color};
    switch (Icon)
    {
    case EIcon::Pilot:
        Ink.Path({{7,6},{10,3},{14,3},{17,6},{17,11},{14,14},{10,14},{7,11},{7,6}});
        Ink.Line(9,8,15,8,1.3f);
        Ink.Path({{3,22},{3,20},{7,17},{17,17},{21,20},{21,22}});
        break;
    case EIcon::GearBag:
        Ink.Path({{8,7},{8,4},{9,3},{15,3},{16,4},{16,7}});
        Ink.Path({{2,9},{4,7},{20,7},{22,9},{22,19},{20,21},{4,21},{2,19},{2,9}});
        Ink.Line(2,13,22,13);
        Ink.Block(6,11,2.5f,5);
        Ink.Block(15.5f,11,2.5f,5);
        break;
    case EIcon::Crate:
        Ink.Path({{3,7},{12,2},{21,7},{21,17},{12,22},{3,17},{3,7},{12,12},{21,7}});
        Ink.Line(12,12,12,22);
        Ink.Path({{7.5f,4.5f},{16.5f,9.5f},{16.5f,13}});
        break;
    case EIcon::Base:
        Ink.Path({{2,11},{12,3},{22,11}});
        Ink.Path({{5,9},{5,21},{19,21},{19,9}});
        Ink.Path({{9,21},{9,14},{15,14},{15,21}});
        Ink.Block(10,9,4,2);
        break;
    case EIcon::Mail:
        Ink.Path({{2,7},{4,5},{20,5},{22,7},{22,17},{20,19},{4,19},{2,17},{2,7}});
        Ink.Path({{3,6},{12,13},{21,6}});
        Ink.Line(3,18,8,13);
        Ink.Line(21,18,16,13);
        break;
    case EIcon::Shield:
        Ink.Path({{12,2},{21,5},{20,13},{17,18},{12,22},{7,18},{4,13},{3,5},{12,2}});
        Ink.Path({{8,12},{12,8},{16,12}});
        Ink.Line(12,8,12,16);
        break;
    case EIcon::Shop:
        Ink.Path({{3,3},{12,3},{22,13},{13,22},{3,12},{3,3}});
        Ink.Arc(8,8,1.8f,1.8f);
        Ink.Line(11,16,16,11);
        break;
    case EIcon::Calendar:
        Ink.Path({{3,5},{21,5},{21,19},{19,21},{5,21},{3,19},{3,5}});
        Ink.Line(3,10,21,10);
        Ink.Line(8,2,8,8,1.35f);
        Ink.Line(16,2,16,8,1.35f);
        Ink.Block(6,13,2.5f,3);
        Ink.Block(10.75f,13,2.5f,3);
        Ink.Block(15.5f,13,2.5f,3);
        break;
    case EIcon::Beast:
        Ink.Path({{3,3},{8,7},{12,5},{16,7},{21,3},{20,13},{16,17},{14,21},{10,21},{8,17},{4,13},{3,3}});
        Ink.Line(7,11,10,13,1.4f);
        Ink.Line(17,11,14,13,1.4f);
        Ink.Block(10.5f,16,3,2);
        break;
    case EIcon::Classes:
        Ink.Path({{3,9},{12,3},{21,9},{21,14},{12,8},{3,14},{3,9}});
        Ink.Path({{4,19},{12,14},{20,19}});
        Ink.Block(10.5f,19,3,3);
        break;
    case EIcon::Globe:
        Ink.Arc(12,12,9.5f,9.5f);
        Ink.Arc(12,12,4,9.5f);
        Ink.Line(2.5f,12,21.5f,12);
        break;
    case EIcon::Weapon:
        Ink.Path({{2,8},{17,8},{19,10},{17,13},{10,13},{7,19},{4,19},{6,13},{2,13},{2,8}});
        Ink.Line(19,10,22,10,1.5f);
        Ink.Path({{8,8},{8,5},{14,5},{14,8}});
        Ink.Line(13,13,15,18,1.5f);
        break;
    case EIcon::Pause:
        Ink.Block(5,3,5,18);
        Ink.Block(14,3,5,18);
        break;
    case EIcon::Camera:
        Ink.Path({{2,7},{7,7},{9,4},{15,4},{17,7},{22,7},{22,20},{2,20},{2,7}});
        Ink.Arc(12,13,4,4);
        Ink.Block(18,9,2,2);
        break;
    case EIcon::Swap:
        Ink.Path({{3,8},{20,8},{15,3}});
        Ink.Path({{21,16},{4,16},{9,21}});
        break;
    case EIcon::Settings:
        Ink.Arc(12,12,7.3f,7.3f);
        Ink.Arc(12,12,3,3);
        for (int32 I = 0; I < 8; ++I)
        {
            float S, C;
            FMath::SinCos(&S, &C, FMath::DegreesToRadians(45.f * I));
            Ink.Line(12+7*C,12+7*S,12+10.5f*C,12+10.5f*S,1.9f);
        }
        break;
    case EIcon::Power:
        Ink.Arc(12,13,8.5f,8.5f,302,296);
        Ink.Line(12,2,12,13,1.4f);
        break;
    case EIcon::Arrow:
        Ink.Path({{8,4},{16,12},{8,20}});
        break;
    case EIcon::Lock:
        Ink.Arc(12,8,5,5,180,180);
        Ink.Line(7,8,7,11);
        Ink.Line(17,8,17,11);
        Ink.Path({{4,11},{20,11},{20,19},{18,21},{6,21},{4,19},{4,11}});
        Ink.Block(11,14,2,4);
        break;
    case EIcon::Back:
        Ink.Path({{11,4},{3,12},{11,20}});
        Ink.Line(3,12,22,12);
        break;
    case EIcon::Launch:
        Ink.Path({{4,9},{21,3},{15,20},{11,13},{4,9}});
        Ink.Line(11,13,20,4);
        Ink.Line(8,16,3,21);
        break;
    case EIcon::Exit:
        Ink.Path({{12,6},{12,3},{3,3},{3,21},{12,21},{12,18}});
        Ink.Line(8,12,22,12);
        Ink.Path({{16,6},{22,12},{16,18}});
        break;
    case EIcon::Orbit:
        Ink.Arc(12,12,7.8f,7.8f);
        Ink.Arc(12,12,11.8f,3.2f,310,280,-29);
        break;
    case EIcon::Sound:
        Ink.Path({{2,9},{6,9},{12,4},{12,20},{6,15},{2,15},{2,9}});
        Ink.Arc(12,12,5,5,313,94);
        Ink.Arc(12,12,9.5f,9.5f,313,94);
        break;
    case EIcon::Display:
        Ink.Path({{2,6},{4,4},{20,4},{22,6},{22,16},{2,16},{2,6}});
        Ink.Line(12,16,12,20);
        Ink.Line(7,20,17,20);
        break;
    case EIcon::Language:
        Ink.Path({{3,5},{5,3},{19,3},{21,5},{21,15},{19,17},{12,17},{7,21},{7,17},{3,17},{3,5}});
        Ink.Path({{8.5f,14},{12,6},{15.5f,14}});
        Ink.Line(10,11.5f,14,11.5f);
        break;
    case EIcon::Control:
        Ink.Path({{2,17},{4,8},{7,5},{17,5},{20,8},{22,17},{19,19},{15,15},{9,15},{5,19},{2,17}});
        Ink.Line(5.5f,10.5f,10.5f,10.5f);
        Ink.Line(8,8,8,13);
        Ink.Block(14,10.5f,2,2);
        Ink.Block(16.5f,8,2,2);
        break;
    }
}
}
