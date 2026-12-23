#pragma once

// Visual timing in seconds, independent of the encounter and weapon clocks.
namespace FrontierReaction
{
    constexpr float Unit(float X) { return X<0.f ? 0.f : X>1.f ? 1.f : X; }
    constexpr float Smooth(float X)
    {
        const float T=Unit(X);
        return T*T*(3.f-2.f*T);
    }

    // Brief compression followed by a smaller spring in the opposite direction.
    constexpr float Kick(float Age)
    {
        return Age<0 ? 0.f : Age<.045f ? .38f+.62f*Smooth(Age/.045f) :
            Age<.184f ? 1.f-1.18f*Smooth((Age-.045f)/.139f) :
            -.18f*(1.f-Smooth((Age-.184f)/.105f));
    }
    constexpr float Force(float Damage,bool Armored,bool Broken)
    {
        return (.48f+.52f*Unit(Damage/65.f))*(Broken ? 1.4f : Armored ? .67f : 1.f);
    }
    struct FDown
    {
        float T,Drop,Settle,Sink;
        constexpr FDown(float Age,bool Heavy)
            : T(Age/(Heavy?1.07f:.66f)),
              Drop(Smooth((T-.055f)/.75f)),
              Settle(Smooth((T-.78f)/.10f)*(1.f-Smooth((T-.88f)/.19f))),
              Sink(Smooth((T-1.54f)/.68f)) {}
    };
    constexpr int Quality(int Q) { return Q<0?0:Q>3?3:Q; }
    constexpr int SparkBudget(int Q) { return 36+36*Quality(Q); }
    constexpr int MarkBudget(int Q) { return 8+8*Quality(Q); }
    constexpr int TraceBudget(int Q) { return 3+Quality(Q); }
    constexpr float Gravity=980.f;
    constexpr float Height(float Initial,float Velocity,float Age)
    {
        return Initial+Age*(Velocity-.5f*Gravity*Age);
    }
    static_assert(Kick(.045f)==1.f && Kick(.33f)==0.f);
    static_assert(FDown(.2f,true).Drop<FDown(.2f,false).Drop);
    static_assert(FDown(2.5f,true).Sink==1.f);
    static_assert(Force(100,true,false)<Force(100,false,false) && Force(10,true,true)>Force(10,true,false));
    static_assert(SparkBudget(-1)==36 && SparkBudget(9)==144 && MarkBudget(3)==32);
    static_assert(Height(0,490.f,1.f)==0.f);
}
