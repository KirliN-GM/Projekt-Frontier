#pragma once

// Unity sources: Scripts/FrontierMotion, Campaign/Scripts/{PlayerMovement,
// PlayerRotation,VirtualJoystick}, Campaign/Hangar/HangarCamera and Mapa_2_Hangar.
// Planar vectors use UE coordinates (+X forward, +Y right). Units are cm and seconds.
// The world supplies collision results. The same rules can run in a standalone test.
struct FFrontierMotion
{
    static constexpr float DodgeSeconds = 1.f, RecoverySeconds = 8.f, DodgeCm = 500.f;
    static constexpr float JumpHeightCm = 300.f, JumpSeconds = .7f;
    static constexpr float CameraPitch = -55.f, CameraBackCm = 800.f, CameraHeightCm = 1400.f;
    // Keep the aim plane 85 cm above the floor under the same point in
    // the frame at every height. 1400 cm reproduces the original view.
    static constexpr float TacticalBack(float Height)
    {
        return CameraBackCm * ((Height-85.f)/(CameraHeightCm-85.f));
    }
    static constexpr float VerticalFov = 60.3f, TurnRate = 120.f;
    // AFrontierPilot uses ACharacter::Jump() with these values. The sine
    // curve further below tracks the action phase, not the capsule path.
    static constexpr float JumpSpeedCm = 4.f * JumpHeightCm / JumpSeconds;
    static constexpr float GravityScale = 8.f * JumpHeightCm / (980.f * JumpSeconds * JumpSeconds);

    static constexpr double BallisticHeight(double Seconds)
    {
        // Continue below the take-off plane when jumping down from a ledge.
        return Seconds*(JumpSpeedCm-490.*GravityScale*Seconds);
    }

    struct FInput
    {
        float Forward = 0, Right = 0, Turn = 0; // Keyboard, before the turn this frame.
        float FacingX = 1, FacingY = 0;         // Horizontal unit vector of the view.
        bool bJump = false, bDodge = false, bGrounded = true;
        bool bMoveHeld = false, bLookHeld = false;
        float StickForward = 0, StickRight = 0, StickTurn = 0;
        int MoveSensitivity = 100, LookX = 100, LookZone = 8;
    };

    struct FStep
    {
        float X = 0, Y = 0; // Analog walk vector, or a locked unit direction during a roll.
        float TurnDegrees = 0, RollCm = 0, JumpDeltaCm = 0;
        bool bStartedRoll = false, bRollStep = false, bJump = false, bJumpStep = false;
    };

    constexpr bool Dodging() const { return bRolling && Clock + Tolerance < End; }
    constexpr float Remaining() const { return Clock + Tolerance < Ready ? float(Ready - Clock) : 0.f; }
    constexpr float Progress() const { return Dodging() ? RollProgress : 0.f; }
    constexpr void BlockRoll() { bBlocked = true; } // The protection window continues.
    constexpr void BlockJump() { bJumping = false; }

    constexpr void Stop()
    {
        bRolling = bJumping = bHaveFloor = false;
        MoveThumb = LookThumb = FThumb{};
        // Deliberately keep Ready. Death and control changes do not clear a cooldown.
    }

    static constexpr float GroundAxis(float Value, int Sensitivity = 100, int Zone = 8)
    {
        const float Limit = .01f * Clamp(float(Zone), 0, 30);
        const float Gain = .0125f * Clamp(float(Sensitivity), 50, 150);
        const float Travel = Clamp((Abs(Value) - Limit) / (1.f - Limit), 0, 1);
        return (Value < 0 ? -Gain : Gain) * Travel;
    }

    static constexpr float HorizontalFov(float Aspect)
    {
        // UE horizontal FOV from Unity's 60.3 degree vertical perspective.
        return float(114.59155902616465 * AtanPositive(0.5808462198080815 *
            (Aspect > 0 ? Aspect : 16.f / 9.f)));
    }

    constexpr float CameraZ(float FeetCm, bool bGrounded, float Seconds)
    {
        if (!bHaveFloor)
        {
            Elevation = Support = FeetCm;
            bHaveFloor = true;
        }
        if (bGrounded) Support = FeetCm;
        const float MaxChange = Seconds > 0 ? Seconds * 800.f : 0;
        Elevation += Clamp(Support - Elevation, -MaxChange, MaxChange);
        return CameraHeightCm + Elevation;
    }

    constexpr FStep Step(float Seconds, const FInput& Input)
    {
        FStep Frame;
        if (!(Seconds > 0)) return Frame;
        Clock += Seconds;
        MoveThumb.Read(Clock, Input.bMoveHeld, {Input.StickForward,Input.StickRight});
        LookThumb.Read(Clock, Input.bLookHeld, {0,Input.StickTurn});

        const FPair Keys {Input.Forward,Input.Right};
        if (bJumping && Input.bGrounded && !bLastGrounded) BlockJump();
        bLastGrounded = Input.bGrounded;
        if (Input.bGrounded && !bJumping && !Dodging())
        {
            // In PlayerMovement, a simultaneous jump takes priority over a roll.
            if (Input.bJump)
            {
                Frame.bJump = bJumping = true;
                JumpAge = PreviousHeight = 0;
            }
            else if (Input.bDodge && Remaining() == 0)
            {
                Heading = World(Input, DodgeDirection(Keys));
                End = Clock + DodgeSeconds;
                Ready = Clock + RecoverySeconds;
                RollProgress = 0;
                bBlocked = false;
                Frame.bStartedRoll = bRolling = true;
            }
        }

        FPair Direction;
        if (bRolling)
        {
            // Integrate the exact distance, even on a frame crossing the end of the roll.
            Frame.bRollStep = true;
            Direction = Heading;
            const float Fraction = Dodging() ? Clamp(1.f - float(End - Clock) / DodgeSeconds, 0, 1) : 1.f;
            if (!bBlocked) Frame.RollCm = DodgeCm * (Travel(Fraction) - Travel(RollProgress));
            RollProgress = Fraction;
            if (Fraction >= 1.f) bRolling = false;
        }
        else
        {
            Direction = World(Input, MoveThumb.bLive
                ? Walk(MoveThumb.Axis, Input.MoveSensitivity) : Keys.Limited());
        }
        Frame.X = Direction.X;
        Frame.Y = Direction.Y;

        if (!Dodging())
        {
            const float Stick = Input.bLookHeld ? GroundAxis(Input.StickTurn, Input.LookX, Input.LookZone) : 0.f;
            Frame.TurnDegrees = (Stick != 0 ? Stick : Input.Turn) * TurnRate * Clamp(Seconds,0,.05f);
        }
        if (bJumping)
        {
            Frame.bJumpStep = true;
            const float Before = JumpAge;
            JumpAge += Seconds;
            // Keep the summit in the swept path on frames that straddle the apex.
            const float Apex = .5f * JumpSeconds;
            const float Height = Before < Apex && JumpAge >= Apex ? JumpHeightCm : JumpHeight(JumpAge);
            Frame.JumpDeltaCm = Height - PreviousHeight;
            PreviousHeight = Height;
            if (JumpAge + Tolerance >= JumpSeconds && Height < .001f) bJumping = false;
        }
        return Frame;
    }

    static constexpr float JumpHeight(float Age)
    {
        if (Age <= 0 || Age + Tolerance >= JumpSeconds) return 0.f;
        const double T = double(Age) / JumpSeconds;
        const double A = (T < .5 ? T : 1. - T) * 3.141592653589793;
        const double Q = -A * A;
        // sin on [0, pi/2], evaluated at compile time in the C++17 tests as well.
        return float(JumpHeightCm * A * (1. + Q / 6. * (1. + Q / 20. * (1. + Q / 42. *
               (1. + Q / 72. * (1. + Q / 110. * (1. + Q / 156.)))))));
    }

private:
    static constexpr double Tolerance = .000001; // Float frame delta accumulation at boundaries.
    static constexpr float Dead = .08f;
    static constexpr float Abs(float V) { return V < 0 ? -V : V; }
    static constexpr float Clamp(float V, float Low, float High) { return V < Low ? Low : V > High ? High : V; }

    static constexpr double AtanPositive(double V)
    {
        if (V > 1.) return 1.5707963267948966 - AtanPositive(1. / V);
        const bool bFold = V > .414213562373095;
        const double Z = bFold ? (V - 1.) / (V + 1.) : V;
        double Sum = Z, Term = Z;
        for (int I = 3; I <= 19; I += 2)
        {
            Term *= -Z * Z;
            Sum += Term / I;
        }
        return (bFold ? .7853981633974483 : 0.) + Sum;
    }

    struct FPair
    {
        float X = 0, Y = 0;

        constexpr float Squared() const { return X*X + Y*Y; }
        constexpr float Length() const
        {
            const float N = Squared();
            if (!(N > 0)) return 0;
            float V = N > 1 ? N : 1.f;
            for (int I = 0; I < 10; ++I)
            {
                const float Next = .5f * (V + N/V);
                if (Next == V) break;
                V = Next;
            }
            return V;
        }
        constexpr FPair Scaled(float Factor) const { return {X*Factor,Y*Factor}; }
        constexpr FPair Limited() const { return Squared() > 1 ? Scaled(1.f/Length()) : *this; }
    };

    struct FThumb
    {
        bool bHeld = false, bLive = false;
        FPair Axis;
        double Stamp = -1;

        constexpr void Read(double Now, bool bTouching, FPair Sample)
        {
            if (bTouching)
            {
                bLive = Sample.Squared() > Dead*Dead;
                Axis = bLive ? Sample : FPair{};
                Stamp = -1;
            }
            else
            {
                if (bHeld && bLive) Stamp = Now;
                bLive = false;
                if (Now - Stamp > .12 + Tolerance) Axis = FPair{};
            }
            bHeld = bTouching;
        }
    };

    constexpr FPair DodgeDirection(FPair Keys) const
    {
        FPair Input = MoveThumb.Axis;
        if (!MoveThumb.bLive)
        {
            if (Keys.Squared() > 0) Input = Keys;
            else if (Abs(LookThumb.Axis.Y) > Dead && (LookThumb.bLive || LookThumb.Stamp > MoveThumb.Stamp))
                Input = {0,LookThumb.Axis.Y < 0 ? -1.f : 1.f};
        }
        if (Input.Squared() == 0) return {1,0};
        if (Abs(Input.X) <= .08f * Abs(Input.Y)) Input.X = 0;
        return Input.Scaled(1.f / Input.Length());
    }

    static constexpr FPair World(const FInput& Input, FPair Local)
    {
        return {Input.FacingX*Local.X - Input.FacingY*Local.Y, Input.FacingY*Local.X + Input.FacingX*Local.Y};
    }

    static constexpr FPair Walk(FPair Axis, int Sensitivity)
    {
        const float Radius = Axis.Length();
        float Amount = Clamp(Radius,0,1);
        constexpr float Threshold = .325f;
        if (Amount < Threshold)
        {
            const float T = Clamp((Amount - Dead)/(Threshold - Dead), 0, 1);
            Amount = T*T*(Threshold + (Threshold + Dead)*(1.f-T));
        }
        Amount += (Clamp(float(Sensitivity),50,150)-100.f)*.01f*Amount*(1.f-Amount);
        return Axis.Scaled(Amount / Radius);
    }

    static constexpr float Travel(float T)
    {
        constexpr float Brake = .3f, Speed = 1.f / (1.f - .5f * Brake);
        return T < 1.f - Brake ? T * Speed : 1.f - (1.f-T)*(1.f-T)*Speed/(2.f*Brake);
    }

    double Clock = 0, End = 0, Ready = 0;
    float RollProgress = 0, JumpAge = 0, PreviousHeight = 0, Elevation = 0, Support = 0;
    bool bRolling = false, bBlocked = false, bJumping = false, bLastGrounded = true, bHaveFloor = false;
    FPair Heading;
    FThumb MoveThumb, LookThumb;
};
