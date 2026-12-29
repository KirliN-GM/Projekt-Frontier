#pragma once
#include <initializer_list>
// No engine dependencies. Exercise the same encounter choices in offline tests and in play.
namespace FrontierEncounters
{
    enum EKind { Cut, Nova, Shot, Dash, Blast, Bomb };
    struct FAttack { EKind Kind; float Reach,Width; int Count; float Delay,Power,Speed,Interval; int Cells,Echo; };
    struct FUnit { int Rank,XP,Threat,Material; FAttack Attacks[2]; };
    struct FLevel { float Integrity,Speed,Armor; };
    struct FBattle { int Boss,Sectors,Indoor,Optional; FAttack Actions[6]; int Tint[3]; };
    #include "FrontierRoster.inl"

    // Journal and mesh IDs are stable. Boss page 41 stays reserved for retired map 16.
    constexpr int CatalogCount=48,FirstVariant=42;
    constexpr int Archetypes[]={22,24,25,7,1,14};
    constexpr bool IsBossPage(int Id){return Id>=26 && Id<FirstVariant;}
    constexpr bool IsUnit(int Id){return (Id>=0 && Id<26) || (Id>=FirstVariant && Id<CatalogCount);}
    constexpr int BaseId(int Id){return Id>=FirstVariant && Id<CatalogCount ? Archetypes[Id-FirstVariant] : Id;}
    constexpr const FUnit& Unit(int Id){return Species[BaseId(Id)];}
    constexpr bool IsDrop(int Id){return IsUnit(Id) && Unit(Id).Rank<3;}
    constexpr bool IsBoss(int Id){return IsBossPage(Id) || (IsUnit(Id) && Unit(Id).Rank==3);}
    constexpr int VariantId(int Id,int Ordinal)
    {
        if(!(Ordinal%2)) for(int I=0;I<CatalogCount-FirstVariant;++I)
            if(Id==Archetypes[I])return FirstVariant+I;
        return Id;
    }
    constexpr int PageKey(int Slot){return Slot<26?Slot:Slot+16;}

    // Basis coordinates in multiples of the Unity blast radius. Lock the frame at wind-up.
    template<class Emit> constexpr void Zones(int Map,int Cells,Emit Add)
    {
        if (Cells)
        {
            for (int I=0;I<9;++I) if (Cells&(1<<I)) Add((I/3-1)*1.74,(I%3-1)*1.74);
            return;
        }
        const auto Zone=[&](double Front,double Left) { Add(1.83*Front,-1.83*Left); };
        switch (Map)
        {
        case 1: Zone(0,.54); Zone(0,-.54); break;
        case 3: for (int I=-2;I<=2;++I) Zone(0,.93*I); break;
        case 4: Zone(0,0); Zone(0,1); Zone(0,-1); Zone(1,0); Zone(-1,0); break;
        case 5: for (int I=-2;I<=2;++I) Zone(.86*I,0); break;
        case 7: Zone(.71,0); Zone(-.4,.69); Zone(-.4,-.69); break;
        case 8: Zone(0,0); Zone(.52,1); Zone(-1,-.8); Zone(1.21,-.58); break;
        case 9:
            Zone(0,0); Zone(1,0); Zone(-1,0);
            for (int S:{-1,1}) { Zone(.5,S*.8660254); Zone(-.5,S*.8660254); }
            break;
        case 10: for (int I=-1;I<=1;++I) for (int J=-1;J<=1;++J) Zone(I*1.12,J*1.12); break;
        case 11:
            for (int I=-2;I<=2;++I) Zone(0,I);
            Zone(-1,0); Zone(-2,0); break;
        case 12:
            Zone(0,0);
            for (int I=-1;I<=1;++I) { Zone(I,1.35); Zone(I,-1.35); }
            Zone(1.38,0); break;
        case 13:
            Zone(0,0);
            for (int I=1;I<=2;++I) { Zone(-I,0); Zone(.7*I,.7*I); Zone(.7*I,-.7*I); }
            break;
        case 14:
            Zone(0,0);
            for (int S:{-1,1}) { Zone(S*1.6,0); Zone(S,1.23); Zone(S,-1.23); }
            break;
        case 15:
            Zone(0,0);
            for (int S:{-1,1}) { Zone(.8,.8*S); Zone(1.6,1.6*S); Zone(-1,.52*S); }
            break;
        case 16: for (int J=0;J<3;++J) for (int I=J-2;I<=2-J;++I) Zone(J,I); break;
        case 17: for(int I=-1;I<=1;++I){Zone(I,-.8);Zone(I,.8);}break;
        case 18: for(int I=-2;I<=2;++I)Zone(.52*I,I);break;
        case 19: Zone(0,0); for(int S:{-1,1}){Zone(S,S);Zone(S,-S);}break;
        case 20: for(int I=-1;I<=1;++I){Zone(I,0);Zone(I+.45,1.25);}break;
        case 21: Zone(0,0); for(int S:{-1,1}){Zone(S*1.5,0);Zone(0,S*1.5);}break;
        default: Zone(0,0); break;
        }
    }

    constexpr int Shape(int Id)
    {
        return Id==6?8:Id==13?1:Id==14?5:Id==19?3:Id==21?7:0;
    }
    constexpr int Technique(int Phase,int Step)
    {
        constexpr int Rotation[][6]={{0,1,2,3},{4,0,1,2,3},{5,0,1,4,2,3}};
        return Rotation[Phase-1][Step%(3+Phase)];
    }
    constexpr int PhaseFor(double Integrity) { return Integrity<=.33334?3:Integrity<=.66667?2:1; }
    constexpr int RobotCount(int Map,int Count) {return (Count*(Finals[Map-1].Indoor?8:3)+5)/10;}
    constexpr int Preferred(int Map,int Sector,int Index,int Count)
    {
        const auto& R=Mix[Map-3];
        int Size=Count<3?0:3+(Map+Sector)%3;
        const bool Epic=Sector>1 && Sector%2==0 && Count>=4;
        if (Size>Count-int(Epic)) Size=Count-int(Epic);
        if (Index<Size) return R[Index==Size/2?4+Sector%2:(Sector+Index)%4];
        if (Epic && Index==Count-1) return R[6+(Sector/2)%2];
        return R[(Index+Sector)%4];
    }
    struct FPopulation
    {
        int Map,Occupied,Robots;
        explicit constexpr FPopulation(int Id):Map(Id),Occupied(1+int(Id==3)),
            Robots(int(Finals[Id-1].Boss>=19)+int(Id==3)) {}
        constexpr int Select(int Id,bool Upper)
        {
            const bool Machine=RobotCount(Map,++Occupied)>Robots;
            Robots+=int(Machine);
            if (!Upper && Machine==(Id>=19)) return Id;
            const int Rank=Species[Id].Rank, Key=(Machine?Robots:Occupied-Robots)+Map+Id;
            constexpr int Synth[3][2]={{23,25},{21,24},{19,22}};
            constexpr int Animal[3][9]={{1,3,5,8,9,12,13,15,18},{0,6,14,16},{4,7,17}};
            constexpr int UpperPost[3][4]={{18,3,9,1},{6,14,16},{4,17}};
            constexpr int Counts[]={9,4,3};
            if (Machine) return Upper && Rank==0?25:Synth[Rank][Key%2];
            return Upper?UpperPost[Rank][Key%(4-Rank)]:Animal[Rank][Key%Counts[Rank]];
        }
    };
    constexpr int XP(int Budget,int TotalWeight,int KilledWeight)
    {
        if (TotalWeight<=0 || KilledWeight<=0) return 0;
        if (KilledWeight>=TotalWeight) return Budget;
        return (Budget*KilledWeight+TotalWeight/2)/TotalWeight;
    }
}
