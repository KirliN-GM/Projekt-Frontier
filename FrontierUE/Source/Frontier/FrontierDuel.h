#pragma once

// Map 16, Commandant. World coordinates are Unity X/Z in metres, time in seconds.
// Sources: FoeAgent (defences), FoeMotor, FoeCatalog, FoeCombat and BossPhases.
// The final yard is a single open deck. No engine or renderer dependencies.
struct FFrontierDuel
{
    enum EAttack { Idle, Suppression, Battery, Breach, Shield, Lockdown, Barrage };
    enum EShape { Circle = 1, Lane, Sector };

    struct FTell
    {
        int Kind;
        float X, Z, EndX, EndZ; // Centre, or start/end. For a sector the end points along its bisector.
        float Radius, HalfAngle; // Lane half-width or circle/sector radius. Angle in degrees.
    };
    struct FShot
    {
        float X, Z, Radius, DirX, DirZ, Left, Damage;
    };

    float X = 0, Z = 575;
    float HP = 0, Armor = 0, MaxHP = 0, MaxArmor = 0;
    float DamageDue = 0; // Raw damage this Step. The player applies armour and invulnerability.
    bool bActive = false, bPlayerOnGantry = false, bCloaked = false;
    int Phase = 1, Move = Idle;
    float Remaining = 0; // Time until the next impact or shot. Zero during an active rush.
    float Transition = 0; // Positive during the harmless 1.05 s phase-change ring.
    bool bEcho = false;
    int TellCount = 0, ShotCount = 0;
    FTell Tells[9]{};
    FShot Shots[9]{};

    constexpr void Reset(float Life, float Plating)
    {
        *this = FFrontierDuel{};
        MaxHP = HP = Life;
        MaxArmor = Armor = Plating;
    }

    constexpr void Hit(float Damage)
    {
        if (!bActive || Damage <= 0 || HP <= 0) return;
        const float Taken = Lesser(Armor, Damage);
        Armor -= Taken;
        HP -= Damage - Taken;
        if (HP <= 0)
        {
            HP = DamageDue = Remaining = 0;
            bActive = bEcho = false;
            Move = Idle;
            TellCount = ShotCount = 0;
        }
    }

    constexpr void Step(float Delta, float PlayerX, float PlayerZ)
    {
        DamageDue = 0;
        if (!bActive || HP <= 0 || !(Delta > 0)) return;
        // A hitch must not skip the burst cadence or tunnel through the target.
        while (Delta > 0)
        {
            // Fold a rounding remainder into the last slice instead of producing
            // a near-zero phantom frame at integer multiples of 25 ms.
            const float Dt = Delta <= .025001f ? Delta : .025f;
            Tick(Dt, {PlayerX, PlayerZ});
            Delta -= Dt;
        }
    }

private:
    struct FPoint
    {
        float X, Z;
        constexpr FPoint operator+(FPoint B) const { return {X + B.X, Z + B.Z}; }
        constexpr FPoint operator-(FPoint B) const { return {X - B.X, Z - B.Z}; }
        constexpr FPoint operator*(float K) const { return {X * K, Z * K}; }
        constexpr float Dot(FPoint B) const { return X * B.X + Z * B.Z; }
        constexpr float Squared() const { return Dot(*this); }
        constexpr FPoint Right() const { return {Z, -X}; }
        constexpr float Length() const
        {
            const float S = Squared();
            if (S < .000001f) return 0;
            // Newton's method keeps the same arithmetic in C++17 compile-time tests and play.
            float R = X < 0 ? -X : X;
            const float Other = Z < 0 ? -Z : Z;
            if (R < Other) R = Other;
            for (int I = 0; I < 4; ++I) R = .5f * (R + S / R);
            return R;
        }
    };
public:
    // The bestiary reads the same unscaled phase-one numbers as Pursue.
    struct FTechnique { float Range, Delay, Power, Width; };
    static constexpr FTechnique Technique(int Attack)
    {
        switch (Attack)
        {
        case Suppression: return {35, 1.17f, 10, 5.1f};
        case Battery: return {36, 1.54f, 23, 1.81f};
        case Breach: return {18.6f, 1.26f, 26, 1.95f};
        case Shield: return {6.04f, .97f, 25, 72};
        case Lockdown: return {36, 1.77f, 19, 1.72f};
        case Barrage: return {36, 1.77f, 12, 1.85f};
        default: return {};
        }
    }

private:
    int Cursor = 0, Beat = 0;
    float ReadyIn = .7f, Recoil = 0, Force = 0, RushLeft = 0;
    FPoint Axis{}, Aim{}, Evasion{};
    // FoeMotor seed = frac(575 * .817), weight 3, facing the pilot in the final yard.
    float EvadeIn = .68f + .775f * 1.4f + 3 * .24f, EvadeAge = 0, Side = 1;

    static constexpr float Lesser(float A, float B) { return A < B ? A : B; }
    static constexpr float Greater(float A, float B) { return A > B ? A : B; }
    static constexpr float Clamp(float V, float Lo, float Hi) { return Lesser(Hi, Greater(Lo, V)); }
    static constexpr float Smooth(float T) { return T * T * (3 - 2 * T); }
    static constexpr FPoint InYard(FPoint P)
    {
        // Collision hull inner faces in Arsenal.json and the motor's 1.15 m clearance.
        return {Clamp(P.X, -19.79f, 19.79f), Clamp(P.Z, 551.15f, 618.83f)};
    }
    constexpr FPoint Position() const { return {X, Z}; }
    constexpr void Travel(FPoint Shift)
    {
        const FPoint Next = InYard(Position() + Shift);
        X = Next.X;
        Z = Next.Z;
    }

    constexpr int Rotation(int I) const
    {
        constexpr int Order[3][6] = {
            {Suppression, Battery, Breach, Shield},
            {Lockdown, Suppression, Battery, Breach, Shield},
            {Barrage, Suppression, Battery, Lockdown, Breach, Shield}
        };
        return Order[Phase - 1][I % (Phase + 3)];
    }

    constexpr bool Available(int Attack) const
    {
        return !bPlayerOnGantry || (Attack != Breach && Attack != Shield);
    }

    constexpr bool Dodge(float Dt, FPoint Forward)
    {
        constexpr float Duration = .28f + 3 * .066f;
        if (EvadeAge == 0)
        {
            if (EvadeIn > 0) return false;
            for (int I = 0; I < 2; ++I)
            {
                Side = -Side;
                const FPoint Shift = Forward.Right() * (Side * 1.82f);
                Evasion = InYard(Position() + Shift) - Position();
                if (Evasion.Dot(Shift) >= .68f * Shift.Squared()) break;
                if (I == 1) { EvadeIn = .42f; return false; }
            }
            EvadeIn = Duration + 3.9f + 3 * .95f + .775f * 1.24f;
        }
        const float Before = EvadeAge / Duration;
        EvadeAge = Lesser(Duration, EvadeAge + Dt);
        Travel(Evasion * (Smooth(EvadeAge / Duration) - Smooth(Before)));
        if (EvadeAge >= Duration) EvadeAge = 0;
        return true;
    }

    constexpr void Pursue(float Dt, FPoint Player)
    {
        if (EvadeAge > 0) { Dodge(Dt, {}); return; }
        if (ShotCount == 0)
        {
            const float Integrity = (HP + Armor) / Greater(1, MaxHP + MaxArmor);
            const int Next = Integrity <= .33334f ? 3 : Integrity <= .66667f ? 2 : 1;
            if (Next > Phase)
            {
                Phase = Next;
                Cursor = 0;
                Transition = 1.05f;
                ReadyIn = Greater(ReadyIn, Transition);
            }
            TellCount = 0;
            if (Transition > 0)
            {
                Disc(Position(), 1.76f + .25f + Transition);
                return;
            }
        }
        if (Recoil > 0) return;
        int Choice = Cursor;
        while (!Available(Rotation(Choice))) ++Choice;
        const int Attack = Rotation(Choice);
        const FPoint Gap = Player - Position();
        const float Distance = Gap.Length();
        if (Distance < .01f) return;
        const FPoint Forward = Gap * (1 / Distance);
        if (Distance < 16 && Dodge(Dt, Forward)) return;
        const float Stop = Attack == Shield ? 6.04f * .75f : Attack == Breach ? 18.6f * .65f : 14;
        const float Speed = 3.44f * (1 + .024f * 15);
        Travel(Forward * Clamp(Distance - Stop, 0, Speed * Dt));
        if (ReadyIn > 0 || ShotCount > 0) return;

        const FPoint Offset = Player - Position();
        const float Range = Offset.Length();
        for (int I = 0; I < Phase + 3; ++I)
        {
            if (I > 0 && ReadyIn > -2.3f) break; // Let a kited melee attack try a ranged fallback.
            const int Candidate = Rotation(Choice + I);
            const FTechnique Data = Technique(Candidate);
            if (!Available(Candidate) || Range > Data.Range * (Candidate == Shield ? .93f : 1)) continue;
            Cursor = (Choice + I + 1) % (Phase + 3);
            Move = Candidate;
            Beat = 0;
            // These are the Commandant's own attack values, not the Regent's
            // starting stats. Only phase escalation modifies the card damage.
            Force = Data.Power * (1 + .04f * (Phase - 1));
            Remaining = Data.Delay * (1 - .09f * (Phase - 1));
            Axis = Offset * (1 / Range);
            Aim = Player;
            Warn(Range);
            return;
        }
    }

    // Sines and cosines for the nine fixed rays, 5.1 degrees apart, centred on Axis.
    constexpr FPoint Ray(int I) const
    {
        constexpr float S[] = {0, .08889430f, .17708474f, .26387305f, .34857205f};
        constexpr float C[] = {1, .99604107f, .98419561f, .96455742f, .93728199f};
        const int K = I < 4 ? 4 - I : I - 4;
        return Axis * C[K] + Axis.Right() * (I < 4 ? -S[K] : S[K]);
    }

    constexpr void Disc(FPoint Centre, float Radius)
    {
        Tells[TellCount++] = {Circle, Centre.X, Centre.Z, Centre.X, Centre.Z, Radius, 180};
    }

    constexpr void Warn(float Range)
    {
        TellCount = 0;
        const FTechnique Data = Technique(Move);
        if (Move == Suppression)
        {
            for (int I = 0; I < 9; ++I)
            {
                const FPoint End = Position() + Ray(I) * Lesser(9, Range + 1.6f);
                Tells[TellCount++] = {Lane, X, Z, End.X, End.Z, .043f, 0};
            }
        }
        else if (Move == Breach || Move == Shield)
        {
            RushLeft = Lesser(Data.Range, Range + 1.6f);
            const bool Bash = Move == Shield;
            const FPoint End = Position() + Axis * (Bash ? Data.Range : RushLeft);
            Tells[TellCount++] = {Bash ? Sector : Lane, X, Z, End.X, End.Z,
                Bash ? Data.Range : Data.Width, Bash ? Data.Width : 0};
        }
        else if (Move == Battery)
        {
            for (int Row = 0; Row < 3; ++Row)
                for (int I = Row - 2; I <= 2 - Row; ++I)
                    Disc(Aim + (Axis * float(Row) - Axis.Right() * float(I)) * (Data.Width * 1.83f), Data.Width);
        }
        else
        {
            // Keypad 5 is the original target. Echo reuses both the original aim and axis.
            const char* Cells = Move == Barrage && !bEcho ? "1234567" : "123578";
            for (; *Cells; ++Cells)
            {
                const int K = *Cells - '1';
                const FPoint Offset = Axis.Right() * float(K % 3 - 1) + Axis * float(K / 3 - 1);
                Disc(Aim + Offset * (Data.Width * 1.74f), Data.Width);
            }
        }
    }

    constexpr void Finish()
    {
        Recoil = .27f;
        ReadyIn = (1.16f - .19f * (Phase - 1)) * .72f;
        Move = Idle;
        Remaining = 0;
        TellCount = 0;
        bEcho = false;
    }

    constexpr void Rush(float Dt, FPoint Player)
    {
        const FPoint From = Position();
        const FPoint Delta = Player - From;
        const float StepSize = Lesser(RushLeft, 18.6f / .89f * Dt);
        const float Projection = Delta.Dot(Axis);
        // Keep the boss outside the pilot's collision disc even when the frame overshoots.
        const float Separation = 1.76f + .38f;
        const float Across = Delta.Dot(Axis.Right());
        float Distance = StepSize;
        if (Projection > 0 && Across * Across < Separation * Separation)
        {
            const float LimitSq = Separation * Separation - Across * Across;
            float Limit = Separation;
            for (int I = 0; I < 6; ++I) Limit = .5f * (Limit + LimitSq / Limit);
            Distance = Clamp(Projection - Limit, 0, StepSize);
        }
        Travel(Axis * Distance);
        const float Along = Greater(0, (Position() - From).Dot(Axis));
        RushLeft -= Along;
        const FPoint Miss = Delta - Axis * Clamp(Projection, 0, Along);
        constexpr float Span = 1.76f + .48f;
        const bool Contact = !bPlayerOnGantry && Projection >= -.1f && Miss.Squared() <= Span * Span;
        if (Contact) DamageDue += Force;
        if (Contact || RushLeft <= .025f || Along + .0001f < StepSize * .32f) Finish();
    }

    constexpr void Resolve(float Dt, FPoint Player)
    {
        Remaining -= Dt;
        if (Remaining > 0) return;
        if (Move == Breach) { Remaining = 0; Rush(Dt, Player); return; }
        if (Move == Suppression)
        {
            const FPoint Direction = Ray(Beat++);
            const FPoint Muzzle = Position() + Direction * .78f;
            Shots[ShotCount++] = {Muzzle.X, Muzzle.Z, .23f, Direction.X, Direction.Z, 36.5f, Force};
            TellCount = 0;
            if (Beat < 9) { Remaining += .075f; return; }
        }
        else if (Move == Shield)
        {
            const FPoint Offset = Player - Position();
            const float Range = Offset.Length();
            if (!bPlayerOnGantry && Range <= 6.04f && Offset.Dot(Axis) >= Range * .309016994f)
                DamageDue += Force; // cos(72 degrees)
        }
        else
        {
            for (int I = 0; I < TellCount; ++I)
            {
                const FTell& Zone = Tells[I];
                if ((Player - FPoint{Zone.X, Zone.Z}).Squared() <= Zone.Radius * Zone.Radius)
                {
                    DamageDue += Force;
                    break; // Multiple overlapping circles count as one impact per beat.
                }
            }
            if (Move == Barrage && !bEcho)
            {
                bEcho = true;
                Remaining = 1.12f;
                Warn(0);
                return;
            }
        }
        Finish();
    }

    constexpr void AdvanceShots(float Dt, FPoint Player)
    {
        for (int I = ShotCount - 1; I >= 0; --I)
        {
            FShot& Shot = Shots[I];
            const FPoint Direction{Shot.DirX, Shot.DirZ};
            const FPoint Gap = Player - FPoint{Shot.X, Shot.Z};
            const float Distance = Lesser(Shot.Left, 31 * Dt);
            const FPoint Offset = Gap - Direction * Clamp(Gap.Dot(Direction), 0, Distance);
            const float Radius = .44f + Shot.Radius;
            const bool Contact = Offset.Squared() <= Radius * Radius;
            if (Contact) DamageDue += Shot.Damage;
            Shot.X += Direction.X * Distance;
            Shot.Z += Direction.Z * Distance;
            Shot.Left -= Distance;
            if (Contact || Shot.Left <= .001f || Shot.X <= -20.94f || Shot.X >= 20.94f ||
                Shot.Z <= 550 || Shot.Z >= 619.98f)
                Shot = Shots[--ShotCount];
        }
    }

    constexpr void Tick(float Dt, FPoint Player)
    {
        ReadyIn -= Dt;
        EvadeIn -= Dt;
        Recoil -= Dt;
        Transition = Greater(0, Transition - Dt);
        if (Move == Idle) { if (!bCloaked) Pursue(Dt, Player); }
        else Resolve(Dt, Player);
        AdvanceShots(Dt, Player);
    }
};
