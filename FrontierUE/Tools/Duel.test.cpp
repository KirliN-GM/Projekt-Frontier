// From FrontierUE: cl /nologo /W4 /WX /std:c++17 /c Tools\Duel.test.cpp /Fo%TEMP%\FrontierDuelTest.obj
#include "../Source/Frontier/FrontierDuel.h"

using Duel = FFrontierDuel;

constexpr bool Close(float A, float B)
{
    return A > B - .002f && A < B + .002f;
}

constexpr Duel Start(float Damage = 0)
{
    Duel D;
    D.Reset(65800, 46060);
    D.bActive = true;
    D.Hit(Damage);
    return D;
}

constexpr bool Defence()
{
    Duel D = Start(46070);
    if (D.Armor != 0 || D.HP != 65790) return false;
    D.Step(.01f, 0, 565);
    if (D.Phase != 2 || D.Move != Duel::Idle) return false;
    D.Hit(100000);
    D.Step(3, 0, 565);
    if (D.HP != 0 || D.bActive || D.TellCount || D.ShotCount || D.DamageDue != 0) return false;
    D.Reset(100, 30);
    D.Step(2, 0, 565);
    return !D.bActive && D.Phase == 1 && D.HP == 100 && D.Armor == 30 && D.Z == 575;
}

constexpr bool Suppression()
{
    auto D = Start();
    D.Step(.75f, 0, 563);
    if (D.Move != Duel::Suppression || D.TellCount != 9 || D.ShotCount) return false;
    if (D.Tells[4].Kind != Duel::Lane || !Close(D.Tells[4].EndZ, 566)) return false;
    if (!Close(D.Tells[0].EndX, -D.Tells[8].EndX)) return false;
    auto Miss = D;
    Miss.Step(3, 12, 563);
    if (Miss.DamageDue != 0) return false;
    D.Step(1.2f, 0, 563);
    if (D.ShotCount < 1 || D.DamageDue != 0) return false;
    D.Step(1.55f, 0, 563);
    if (!Close(D.DamageDue, 18.25f)) return false;
    D.Step(.025f, 0, 563);
    return D.DamageDue == 0;
}

constexpr bool Lockdown()
{
    // Crossing the phase boundary while the armour is still up starts the 1.05 s transition.
    auto D = Start(38000);
    D.Step(1, 0, 565);
    if (D.Phase != 2 || D.Move != Duel::Idle || D.Armor <= 0) return false;
    if (D.Transition <= 0 || D.TellCount != 1 || !Close(D.Tells[0].Radius, 2.01f + D.Transition)) return false;
    D.Step(.15f, 0, 565);
    if (D.Move != Duel::Lockdown || D.TellCount != 6 || D.Tells[3].Kind != Duel::Circle) return false;
    const auto& Centre = D.Tells[3];
    if (!Close(Centre.X, 0) || !Close(Centre.Z, 565) || !Close(Centre.Radius, 1.72f)) return false;
    auto Escape = D;
    Escape.Step(1.8f, -3, 565);
    D.Step(1.8f, 0, 565);
    return Escape.DamageDue == 0 && Close(D.DamageDue, 19 * 1.825f * 1.04f);
}

constexpr bool Barrage()
{
    auto D = Start(80000);
    D.Step(1.2f, 0, 565);
    if (D.Phase != 3 || D.Move != Duel::Barrage || D.TellCount != 7 || D.bEcho) return false;
    auto Still = D;
    Still.Step(3, 0, 565);
    if (!Close(Still.DamageDue, 2 * 12 * 1.825f * 1.08f)) return false;
    D.Step(1.55f, 0, 562);
    if (!D.bEcho || D.TellCount != 6 || D.DamageDue != 0 || !Close(D.Tells[3].Z, 565)) return false;
    D.Step(1.2f, -3, 565);
    return D.Move == Duel::Idle && D.DamageDue == 0 && D.TellCount == 0;
}

// Use a bit for each event so an individual failed move is visible in compiler diagnostics.
constexpr int Sequence(float Dt)
{
    auto D = Start();
    int Seen = 0;
    for (int I = 0; I * Dt < 14; ++I)
    {
        D.Step(Dt, 0, 565);
        if (D.Move == Duel::Battery && D.TellCount == 9) Seen |= 1;
        if (D.Move == Duel::Breach && D.TellCount == 1 && D.Tells[0].Kind == Duel::Lane) Seen |= 2;
        if (D.Move == Duel::Shield && D.TellCount == 1 && D.Tells[0].HalfAngle == 72) Seen |= 4;
        if (Close(D.DamageDue, 23 * 1.825f)) Seen |= 8;
        if (Close(D.DamageDue, 26 * 1.825f)) Seen |= 16;
        if (Close(D.DamageDue, 25 * 1.825f)) Seen |= 32;
        if (Seen == 63) break;
    }
    return Seen;
}

constexpr bool Counters()
{
    auto D = Start();
    int Verified = 0;
    for (int I = 0; I < 140; ++I)
    {
        D.Step(.1f, 0, 565);
        if (D.Move == Duel::Battery && Verified == 0)
        {
            auto TowardGun = D;
            TowardGun.Step(1.7f, D.X * .35f, 565 + (D.Z - 565) * .35f);
            if (TowardGun.DamageDue != 0 || TowardGun.Move != Duel::Idle) return false;
            ++Verified;
        }
        if (D.Move == Duel::Breach && Verified == 1)
        {
            auto Sidestep = D;
            Sidestep.Step(2.2f, 9, 565);
            if (Sidestep.DamageDue != 0 || Sidestep.Move != Duel::Idle) return false;
            ++Verified;
        }
        if (D.Move == Duel::Shield && Verified == 2)
        {
            const auto Tell = D.Tells[0];
            D.Step(1.1f, D.X - (Tell.EndX - D.X) * .5f, D.Z - (Tell.EndZ - D.Z) * .5f);
            return D.DamageDue == 0 && D.Move == Duel::Idle;
        }
    }
    return false;
}

constexpr bool SplitDeck()
{
    auto D = Start();
    D.bPlayerOnGantry = true;
    int Volleys = 0;
    for (int I = 0; I < 115; ++I)
    {
        const int Previous = D.Move;
        D.Step(.1f, 0, 565);
        if (D.Move == Duel::Shield || D.Move == Duel::Breach) return false;
        if (Previous != D.Move && D.Move == Duel::Suppression) ++Volleys;
    }
    return Volleys >= 2;
}

constexpr bool StageWaitsForVolley()
{
    auto D = Start();
    D.Step(2.1f, 0, 560);
    D.Hit(80000);
    D.Step(.5f, 0, 560);
    if (D.Phase != 1 || D.ShotCount == 0) return false;
    D.Step(1.7f, 0, 560);
    return D.Phase == 3 && D.Move == Duel::Idle && D.ShotCount == 0;
}

static_assert(Defence(), "Armour spill, death and reset");
static_assert(Suppression(), "Nine locked muzzle rays, swept projectile and no lingering damage");
static_assert(Lockdown(), "Phase II uses combined durability, telegraph and one area hit");
static_assert(Barrage(), "Phase III echo never reacquires the player");
constexpr int Events = Sequence(.1f);
static_assert((Events & 1) != 0, "Battery warning");
static_assert((Events & 2) != 0, "Breach warning");
static_assert((Events & 4) != 0, "Shield warning");
static_assert((Events & 8) != 0, "Battery damage");
static_assert((Events & 16) != 0, "Breach damage");
static_assert((Events & 32) != 0, "Shield damage");
static_assert(Sequence(1.f / 60) == Events, "Expected strikes at 10 and 60 frames per second");
static_assert(Counters(), "Approach the battery, sidestep the charge, get behind the shield");
static_assert(SplitDeck(), "No melee against an elevated player");
static_assert(StageWaitsForVolley(), "Phase changes wait for live shots to clear");
