#pragma once

// Visual state only. The capsule, collision, cooldowns and aim remain authoritative.
struct FFrontierGait
{
    struct FFoot { float Depth, Lift; }; // centimetres, positive depth is forward
    float Phase = 0, Forward = 0, Side = 0, Turn = 0, Speed = 0;
    float Air = 0, Lead = 1, Landing = 0, Load = 0, Recoil = 0, Spin = 0, Brace = 0;
    float Vertical = 0, Impact = 0, Start = 0, Cut = 0;
    float RollX = 1, RollY = 0;
    bool Fired = false;
    constexpr float TimeSinceShot() const { return ShotAge; }
    constexpr float TimeOnFloor() const { return LandingAge; }
    constexpr float ContactEnd() const { return .57f-.27f*Jog-.055f*Sprint; }

    static constexpr float Smooth(float X)
    {
        return X <= 0 ? 0.f : X >= 1 ? 1.f : X*X*(3.f-2.f*X);
    }

    // Sample all tracks at the same phase. Match position AND velocity at wrap.
    constexpr FFoot Foot(bool Right) const
    {
        const float Frame = Wrap(Phase + (Right ? .5f : 0.f))*8.f;
        const int I = int(Frame);
        const float T = Frame - I;
        const FFoot A = Key((I+7)%8), B = Key(I%8), C = Key((I+1)%8), D = Key((I+2)%8);
        const float Lift = Curve(A.Lift,B.Lift,C.Lift,D.Lift,T);
        return {Curve(A.Depth,B.Depth,C.Depth,D.Depth,T),Lift > 0 ? Lift : 0.f};
    }

    constexpr void Advance(float Dt, float ForwardCm, float SideCm, float SpeedCm, float MaxCm,
        float TurnFraction, bool OnFloor, bool Rolling, bool Heavy, float RemainingReload,
        float VerticalRatio=0.f)
    {
        if (!(Dt > 0) || !(MaxCm > 0)) return;
        const bool Moving = OnFloor && !Rolling && SpeedCm > .1f;
        const float Target = Moving ? Min(SpeedCm/MaxCm,1.f) : 0.f;
        const float AxisGain = Gain(Dt*16.f);
        // Difference of fast and slow filters gives a bounded start, stop or
        // change-of-direction impulse. It fades at constant velocity.
        const float PrevX=Speed*Forward, PrevY=Speed*Side;
        Forward += ((Moving ? ForwardCm/SpeedCm : 0.f)-Forward)*AxisGain;
        Side += ((Moving ? SideCm/SpeedCm : 0.f)-Side)*AxisGain;
        Turn += (TurnFraction-Turn)*Gain(Dt*12.f);
        Speed += (Target-Speed)*Gain(Dt*(Target > Speed ? 14.f : 11.f));
        const float Decay=1.f-Gain(Dt*(Heavy ? 6.4f : 8.f));
        Start = Rolling || !OnFloor ? 0.f : (Start+Speed*Forward-PrevX)*Decay;
        Cut = Rolling || !OnFloor ? 0.f : (Cut+Speed*Side-PrevY)*Decay;
        Jog = Smooth((Speed-.33f)/.32f);
        Sprint = Smooth((Speed-.65f)/.34f);
        // Same cycle distances as ScoutStride. Use resolved velocity, never raw input.
        const float Cycle = (148.f+84.f*Jog+82.f*Sprint)*(Heavy ? 1.074f : 1.f)
            *(1.f-.16f*Abs(Side)+.11f*Min(Forward,0.f));
        const float Walking = Moving ? Min(SpeedCm/Cycle,1.92f+.25f*Abs(Side)) : 0.f;
        const float Pivot = Abs(Turn)*(1.f-Speed)*120.f/116.f;
        if (OnFloor && !Rolling) Phase = Wrap(Phase + Dt*(Walking+Pivot));

        if (OnFloor && !Grounded && Air > .3f)
        {
            LandingAge = 0;
            Impact = PeakFall;
        }
        if (!OnFloor && !Rolling)
        {
            if (Grounded)
            {
                // Negative is the left leg. Keep whichever foot was reaching
                // forwards at liftoff in front through the crest.
                Lead = Foot(false).Depth >= Foot(true).Depth ? -1.f : 1.f;
                PeakFall = 0.f;
                LandingAge = 1.f;
            }
            const float V=Min(1.f,Max(-1.f,VerticalRatio));
            Vertical = Grounded ? V : Vertical+(V-Vertical)*Gain(Dt*30.f);
            PeakFall = Max(PeakFall,-V);
        }
        Grounded = OnFloor;
        Air += ((OnFloor || Rolling ? 0.f : 1.f)-Air)*Gain(Dt*(OnFloor?32.f:15.f));
        LandingAge = Min(1.f,LandingAge+Dt);
        Landing = Smooth(LandingAge/.075f)*(1.f-Smooth((LandingAge-.075f)/.17f));

        // Trigger on accepted shots. A held key without ammo never drives the rotor.
        ShotAge = Fired ? 0.f : Min(1.f,ShotAge+Dt);
        Fired = false;
        // The gun moves immediately. Shoulders and hips take longer to accept
        // the load and remain braced between rounds of a sustained burst.
        const float Pressure=1.f-Smooth((ShotAge-.16f)/.35f);
        Brace += (Pressure-Brace)*Gain(Dt*(Pressure>Brace ? (Heavy?15.f:20.f):24.f));
        Recoil = 1.f-Smooth(ShotAge/.115f);
        Load += (Smooth(RemainingReload/.16f)-Load)*Gain(Dt*17.f);
        Spin += ((ShotAge < .065f ? 1.f : 0.f)-Spin)*Gain(Dt*(ShotAge < .065f ? 20.f : 7.f));
    }

private:
    bool Grounded = true;
    float Jog = 0, Sprint = 0, LandingAge = 1, ShotAge = 1, PeakFall = 0;
    static constexpr float Min(float A,float B) { return A < B ? A : B; }
    static constexpr float Max(float A,float B) { return A > B ? A : B; }
    static constexpr float Abs(float A) { return A < 0.f ? -A : A; }
    static constexpr float Wrap(float A) { return A - int(A); }
    // Stable approximation of 1-exp(-x) across frame rates, with no overshoot.
    static constexpr float Gain(float X)
    {
        return 1.f-1.f/(1.f+X*(1.f+X*(.5f+X*(1.f/6.f+X/24.f))));
    }
    static constexpr float Curve(float A,float B,float C,float D,float T)
    {
        return B+.5f*T*((C-A)+T*((2.f*A-5.f*B+4.f*C-D)+T*(3.f*(B-C)+D-A)));
    }
    // Every fourth key of Campaign/Scout/ScoutStride.cs, rounded to millimetres.
    // Unity source tracks derived from KinemIQ / Quaternius (CC0).
    constexpr FFoot Key(int I) const
    {
        constexpr FFoot Walk[] = {{34.8f,.2f},{19.9f,0},{1.5f,0},{-16.1f,0},
            {-31.6f,0},{-45.f,4.8f},{-14.7f,16.f},{33.3f,8.f}};
        constexpr FFoot Run[] = {{28.f,1.f},{2.4f,0},{-18.9f,.7f},{-46.f,24.3f},
            {-35.9f,23.2f},{3.6f,21.1f},{29.f,23.f},{45.4f,18.2f}};
        constexpr FFoot Fast[] = {{30.6f,.4f},{-5.f,0},{-38.3f,2.7f},{-60.4f,28.7f},
            {-54.5f,36.8f},{-22.4f,17.1f},{20.4f,16.9f},{49.2f,15.f}};
        const float A = 1.f-Jog, B = Jog-Sprint;
        return {Walk[I].Depth*A+Run[I].Depth*B+Fast[I].Depth*Sprint,
            Walk[I].Lift*A+Run[I].Lift*B+Fast[I].Lift*Sprint};
    }
};
