#pragma once

#include <cmath>

// FoeCatalog, BossPhases and FoeCombat. A footprint is written exactly once
// at wind-up and used by the renderer and damage code until its last beat.
// Values at the UE boundary are centimetres, seconds and degrees.
namespace FrontierShip
{
    struct FPoint
    {
        double X=0,Y=0;
        constexpr FPoint operator+(FPoint B) const { return {X+B.X,Y+B.Y}; }
        constexpr FPoint operator-(FPoint B) const { return {X-B.X,Y-B.Y}; }
        constexpr FPoint operator*(double S) const { return {X*S,Y*S}; }
        constexpr double Dot(FPoint B) const { return X*B.X+Y*B.Y; }
        constexpr double Squared() const { return Dot(*this); }
        constexpr FPoint Right() const { return {-Y,X}; }
        FPoint Spin(double Degrees) const
        {
            const double R=Degrees*.017453292519943295;
            return *this*std::cos(R)+Right()*std::sin(R);
        }
    };
    struct FRegent
    {
        enum EMove { Rest, Drill, Rivets, Magnets, Ram, Crown, Decree };
        struct FTechnique
        {
            double Reach,Width;
            int Count;
            float Delay,Power;
            double Speed;
            float Interval;
        };
        struct FBolt
        {
            FPoint At,Axis;
            double Left;
            float Power;
        };
        static constexpr FTechnique Get(EMove Move)
        {
            switch (Move)
            {
            case Drill:   return {470,62,2,.92f,11,0,.235f};
            case Rivets:  return {2600,11,5,.84f,10,1300,0};
            case Magnets: return {3000,227,1,1.37f,18,0,.51f};
            case Ram:     return {1300,187,1,1.1f,19,1300/.85,0};
            case Crown:   return {3600,172,1,1.77f,19,0,1.12f};
            case Decree:  return {3600,185,2,1.77f,12,0,1.12f};
            default:      return {};
            }
        }
        static constexpr int Stage(float Integrity) { return Integrity<=.33334f?3:Integrity<=.66667f?2:1; }
        static constexpr double Lesser(double A,double B) { return A<B?A:B; }
        static constexpr double Greater(double A,double B) { return A>B?A:B; }

        EMove Attack=Rest;
        int Phase=1,Cursor=0,Beat=0,ZoneCount=0,ShotCount=0;
        float Ready=.52f, Transition=0, Delay=0, Period=0, Recoil=0, Damage=0;
        FPoint Source, Axis, Lock, Zones[5]{};
        FBolt Bolts[5]{};
        double Distance=0, Travel=0;
        constexpr EMove Rotation(int Index) const
        {
            constexpr EMove Order[3][6]={
                {Drill,Rivets,Magnets,Ram},
                {Crown,Drill,Rivets,Magnets,Ram},
                {Decree,Drill,Rivets,Crown,Magnets,Ram}};
            return Order[Phase-1][Index%(Phase+3)];
        }
        constexpr double Stop() const
        {
            const EMove Next=Rotation(Cursor);
            return Next==Drill?Get(Drill).Reach*.75:Next==Ram?Get(Ram).Reach*.65:1400.;
        }
        constexpr void Tick(float Dt,float Integrity)
        {
            Ready-=Dt;
            if (Recoil>0) Recoil-=Dt;
            if (Transition>0) Transition-=Dt;
            if (Attack!=Rest)
            {
                Delay-=Dt;
                return;
            }
            if (!ShotCount && Stage(Integrity)>Phase)
            {
                Phase=Stage(Integrity);
                Cursor=0;
                Transition=1.05f;
                if (Ready<Transition) Ready=Transition;
            }
        }
        bool Begin(FPoint Here,FPoint Player)
        {
            if (Attack!=Rest || ShotCount || Ready>0 || Transition>0 || Recoil>0) return false;
            const FPoint Gap=Player-Here;
            const double Range=std::sqrt(Gap.Squared());
            if (Range<1.) return false;
            for (int I=0;I<Phase+3;++I)
            {
                if (I>0 && Ready> -2.3f) break;
                const EMove Next=Rotation(Cursor+I);
                const auto Spec=Get(Next);
                if (Range>Spec.Reach*(Next==Drill?.93:1.)) continue;
                Cursor=(Cursor+I+1)%(Phase+3);
                Attack=Next;
                Source=Here;
                Lock=Player;
                Axis=Gap*(1./Range);
                Damage=Spec.Power*(1.f+.04f*(Phase-1));
                Delay=Period=Spec.Delay*(1.f-.09f*(Phase-1));
                Travel=0;
                Distance=Lesser(Spec.Reach,Range+160.);
                Beat=0;
                PlaceZones();
                return true;
            }
            return false;
        }
        constexpr void PlaceZones()
        {
            ZoneCount=0;
            const auto Width=Get(Attack).Width;
            if (Attack==Magnets)
            {
                const FPoint Offset=Axis.Right()*(Width*1.83*.54);
                Zones[ZoneCount++]=Lock-Offset;
                Zones[ZoneCount++]=Lock+Offset;
            }
            else if (Attack==Crown || Attack==Decree)
            {
                const char* Cells=Attack==Decree && Beat==0 ? "45789":"12456";
                for (int I=0;I<5;++I)
                {
                    const int Key=Cells[I]-'1';
                    Zones[ZoneCount++]=Lock+(Axis.Right()*(Key%3-1)+Axis*(Key/3-1))*(1.74*Width);
                }
            }
        }
        FPoint Blade() const { return Axis.Spin((Beat%2?-1.:1.)*.33*Get(Drill).Width); }
        FPoint Ray(int I) const { return Axis.Spin((I-2)*Get(Rivets).Width); }
        bool Hits(FPoint Hero,double Elevation) const
        {
            if (Elevation>75) return false;
            const auto Spec=Get(Attack);
            if (Attack==Drill)
            {
                const FPoint Delta=Hero-Source;
                return Delta.Squared()<=Spec.Reach*Spec.Reach &&
                    Delta.Dot(Blade())>=std::sqrt(Delta.Squared())*std::cos(Spec.Width*.017453292519943295);
            }
            for (int I=0; I<ZoneCount; ++I)
                if ((Hero-Zones[I]).Squared()<=Spec.Width*Spec.Width) return true;
            return false;
        }
        constexpr bool HitsRam(FPoint Start,double Advance,FPoint Hero,double Elevation) const
        {
            const FPoint Delta=Hero-Start;
            const double Along=Delta.Dot(Axis);
            const double Span=Greater(155.+48.,Get(Ram).Width);
            return Along>=-10. && Elevation<155. &&
                (Delta-Axis*Lesser(Advance,Greater(0.,Along))).Squared()<=Span*Span;
        }
        static constexpr bool HitsBolt(const FBolt& Bolt,double Step,FPoint Hero,double Elevation)
        {
            const FPoint Delta=Hero-Bolt.At;
            const double T=Lesser(Step,Greater(0.,Delta.Dot(Bolt.Axis)));
            const double Raised=Greater(0.,Elevation-49.);
            return (Delta-Bolt.Axis*T).Squared()+Raised*Raised<=67.*67.;
        }
        constexpr void Finish()
        {
            Attack=Rest;
            Recoil=.27f;
            Ready=1.16f-.19f*(Phase-1);
            Delay=0;
            ZoneCount=0;
        }
        void Release()
        {
            if (Attack==Rest || Attack==Ram || Delay>0) return;
            const auto Spec=Get(Attack);
            if (Attack==Rivets)
            {
                for (int I=0;I<Spec.Count;++I)
                {
                    const auto Aim=Ray(I);
                    Bolts[I]={Source+Aim*78.,Aim,Spec.Reach+150.,Damage};
                }
                ShotCount=Spec.Count;
                Finish();
            }
            else if (++Beat<Spec.Count)
            {
                Delay=Period=Spec.Interval;
                PlaceZones();
            }
            else Finish();
        }
    };
}
