#pragma once

// CampaignConditions, IndustrialPower, SecretRoom and ColonyHazards translated
// to a per-sortie clock. Seconds, centimetres, UE +X forward. No global RNG.
#include <cstdint>

namespace FrontierWeather
{
    enum class EClimate { Filters, Snow, Rain, Spores, Sand };
    constexpr EClimate Climate(int Map)
    {
        switch(Map)
        {
        case 1: case 3: case 7: case 8: case 10: case 12: case 13: case 16: case 18: case 19: case 20: return EClimate::Filters;
        case 6: case 15: return EClimate::Snow;
        case 4: case 14: case 17: return EClimate::Rain;
        case 9: case 21: return EClimate::Spores;
        default: return EClimate::Sand;
        }
    }

    inline float Sat(float T) { return T<0 ? 0 : T>1 ? 1 : T; }
    inline float Ease(float T) { T=Sat(T); return T*T*(3-2*T); }
    inline float Fade(float A,float B) { return Ease(A<B?A:B); }

    enum class EEvent { Medic, Bounty, Protector, Nothing };
    struct FClock
    {
        EClimate Sky=EClimate::Sand;
        EEvent Deck[3]={EEvent::Medic,EEvent::Bounty,EEvent::Protector};
        std::uint32_t Seed=1;
        int Index=0, Kills=0, Cycle=0;
        float Time=0, Start=0, Duration=0, Next=0, Failure=0, Deadline=0;
        float Heal=0, Shield=0, Fog=0, Dip=0;
        double Motor=0;
        bool Won=false, Lost=false;

        int Roll(int N)
        {
            Seed=Seed*1664525u+1013904223u;
            return int((Seed>>8)%N);
        }

        void Init(int Map,std::uint32_t Key)
        {
            *this=FClock{};
            Sky=Climate(Map); Seed=Key;
            for(int I=2; I>0; --I)
            {
                const int J=Roll(I+1);
                const auto Tmp=Deck[I]; Deck[I]=Deck[J]; Deck[J]=Tmp;
            }
            Duration=float(17+Roll(12));
            Start=float(13+Roll(12));
            Next=Start+Duration*.55f;
            Failure=float(9+Map%3);
        }

        float Tick(float Dt,int Defeated)
        {
            if(Dt<=0) return 0;
            Time+=Dt;
            const float Age=Time-Start;
            Fog=Fade(Age*.25f,(Duration-Age)*.25f);
            if(Age>Duration)
            {
                Start=Time+34+Roll(32);
                Duration=float(17+Roll(12));
            }
            if(Sky==EClimate::Filters)
            {
                const float Trip=Time-Failure;
                Dip=Fade(Trip/.96f,(8.5f-Trip)/1.8f);
                if(Trip>8.5f) Failure=Time+52+7*((++Cycle)%4);
            }
            Motor+=Dt*(1-Ease(Dip));
            const float Repaired=Dt<Heal ? Dt : Heal;
            Heal-=Repaired;
            Shield=Dt<Shield ? Shield-Dt : 0;
            if(Deadline>0 && (Defeated>=Kills+3 || Time>=Deadline))
            {
                Won=Defeated>=Kills+3;
                Lost=!Won;
                Deadline=0;
            }
            if(Index<3 && Time>=Next && Deadline<=0)
            {
                Next=Time+36+Roll(23);
                switch(Deck[Index++])
                {
                case EEvent::Medic: Heal=10; break;
                case EEvent::Bounty: Kills=Defeated; Deadline=Time+30; break;
                case EEvent::Protector: Shield=8; break;
                default: break;
                }
            }
            return Repaired*4;
        }
    };

    struct FVault
    {
        float Scan=0, Door=0, Loot=0;
        bool Claimed=false;
        bool Valid() const
        {
            return Scan>=0 && Scan<=1 && Door>=0 && Door<=1 && Loot>=0 && Loot<=1 &&
                (Door==0 || Scan==1) && (!Claimed || Door==1) && (Loot==0 || Claimed);
        }
        bool Tick(float Dt,double X,double Y,double Z)
        {
            if(Scan<1)
                Scan=X>=-443 && X<=-227 && Y>=-169 && Y<=169 && Z>-80 && Z<80 ? Sat(Scan+Dt) : 0;
            else if(Door<1)
                Door=Sat(Door+Dt*1.35f);
            else if(!Claimed && X>=-98 && X<=74 && Y>=-124 && Y<=124 && Z>=-82 && Z<=82)
                return Claimed=true;
            else if(Claimed)
                Loot=Sat(Loot+Dt*.62f);
            return false;
        }
        int Award(int Map) const { return Claimed?8+2*Map:0; }
    };

    struct FPad
    {
        enum class EPhase { Idle, Charge, Surge, Cooldown };
        EPhase Phase=EPhase::Idle;
        float T=0;
        bool Spent=false;
        static constexpr float ChargeTime=1.25f, SurgeTime=.83f, CooldownTime=2.96f;
        bool Valid() const
        {
            switch (Phase)
            {
                case EPhase::Idle: return T==0;
                case EPhase::Charge: return !Spent && T>=0 && T<ChargeTime;
                case EPhase::Surge: return T>=0 && T<SurgeTime;
                case EPhase::Cooldown: return T>=0 && T<CooldownTime;
                default: return false;
            }
        }
        bool Tick(float Dt,double X,double Y,double Z)
        {
            if(Dt<=0) return false;
            if(X<-128 || X>128 || Y<-471 || Y>471) Spent=false;
            if(Phase==EPhase::Idle)
            {
                if(Spent || X<-830 || X>830 || Y<-606 || Y>606 || Z<-125 || Z>225) return false;
                Phase=EPhase::Charge; Spent=false;
            }
            T+=(Dt>.075f?.075f:Dt);
            if(Phase==EPhase::Charge && T>=ChargeTime) { Phase=EPhase::Surge; T=0; }
            if(Phase==EPhase::Surge && T>=SurgeTime) { Phase=EPhase::Cooldown; T=0; }
            if(Phase==EPhase::Cooldown && T>=CooldownTime) { Phase=EPhase::Idle; T=0; }
            if(Phase!=EPhase::Surge || Spent || X<-103 || X>103 || Y<-446 || Y>446 || Z>=73 || Z<-100) return false;
            Spent=true;
            return true;
        }
    };

    enum class EProp { Fuel, Plasma, Crate, Barricade, Module };
    struct FSpec
    {
        int Length, Width, Height, Health, Radius;
        float BlastPower;
        // Full raw damage up to and including the 3D boundary. Cover and
        // armour are resolved by the appropriate mission/host damage path.
        constexpr bool Reaches(double SquaredCm) const
        {
            return Radius>0 && SquaredCm>=0. && SquaredCm<=double(Radius)*Radius;
        }
    };
    static constexpr FSpec Specs[]={
        {125,125,225,50,770,500.f}, // fuel
        {125,125,225,50,920,500.f}, // plasma
        {165,165,150,65,0,0.f},{75,320,135,115,0,0.f},{165,165,245,135,0,0.f}};
}
