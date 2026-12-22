#pragma once

// ShipMission.East: at deck centre North=800, East=100*(depth-12) cm.
// The doors sit inside the existing, baked transfer gate jambs.
namespace FrontierShip
{
    inline constexpr int Depths[]={2335,6535,11135,16135};
    inline constexpr int Guards[]={3,5,7,9,1};
    inline constexpr int SideNorth=420, SideEast=5272; // FieldJobs.ClearSite, after avoiding the cargo wall.
    inline constexpr int MainNorth=1118, MainEast=9400;
    inline constexpr int EvacNorth=800, EvacEast=22550;
    struct FProgress
    {
        int Down[5]{};
        int Variant=0;
        bool Main=false, Side=false, Sealed=false, Extracting=false, Paid=false;
        float Extraction=0;
        constexpr bool Cleared(int Sector) const
        {
            return Sector>=0 && Sector<5 && Down[Sector]==Guards[Sector];
        }
        constexpr bool Open(int Gate) const
        {
            return Gate>=0 && Gate<4 && Cleared(Gate) && (Gate!=2 || Main) && (Gate!=3 || !Sealed);
        }
        constexpr bool Defeat(int Sector)
        {
            if (Sector<0 || Sector>=5 || Cleared(Sector)) return false;
            if (Sector==4 ? !Sealed : Sealed || (Sector>0 && !Open(Sector-1))) return false;
            ++Down[Sector];
            return true;
        }
        constexpr bool EnterBridge()
        {
            if (!Open(3)) return false;
            Sealed=true;
            return true;
        }
        constexpr bool Complete(bool Optional)
        {
            if (Sealed || !Open(Optional?0:1)) return false;
            bool& Done=Optional ? Side:Main;
            if (Done) return false;
            Done=true;
            return true;
        }
        // A short countdown is interrupted by leaving the pad. Only the frame
        // crossing the threshold is allowed to hand the award to the career.
        constexpr bool Extract(bool OnPad,float Dt)
        {
            if (Paid || !Cleared(4) || !Sealed) return false;
            Extracting=OnPad;
            if (!OnPad) { Extraction=0; return false; }
            if (Dt>0) Extraction+=Dt;
            if (Extraction<1.5f) return false;
            Paid=true;
            return true;
        }
    };

    // CircuitPanel. Two terminals per tile, clockwise N/E/S/W bits.
    // Using path search makes the assist button work after *any* manual turns.
    struct FCircuit
    {
        int Cells[12]{10,3,6,5,3,5};
        int Powered=0, Turns=0, Next=-1, Optimal=99;
        int Columns=3, Rows=2, Input=0, Output=1;
        constexpr int Count() const { return Columns*Rows; }
        constexpr void Open(int Stage)
        {
            constexpr int Board[4][12]={
                {10,3,6,5,3,5},
                {9,10,6,3,9,10,9,9},
                {3,3,9,12,10,9,12,9,3},
                {9,10,3,3,3,3,12,9,10,3,5,9}
            };
            if (Stage<1 || Stage>4) Stage=1;
            Columns=Stage%2?3:4;
            Rows=Stage<3?2:3;
            Input=Stage==1?0:Stage==4?2:1;
            Output=Stage%2?1:0;
            for (int I=0;I<12;++I) Cells[I]=Board[Stage-1][I];
            Turns=0;
            Check();
        }
        static constexpr int Rotate(int Mask) { return ((Mask<<1)&15)|(Mask>>3); }
        static constexpr int Out(int Mask,int From)
        {
            const int Other=Mask^(1<<From);
            return Other==1 ? 0:Other==2 ? 1:Other==4 ? 2:3;
        }
        static constexpr int DX(int Side) { return Side==1?1:Side==3?-1:0; }
        static constexpr int DY(int Side) { return Side==2?1:Side==0?-1:0; }
        constexpr void Search(int X,int Y,int From,int Seen,int Cost,int First)
        {
            if (X<0 || X>=Columns || Y<0 || Y>=Rows || Cost>=Optimal) return;
            const int Index=X+Columns*Y, Bit=1<<Index;
            if (Seen&Bit) return;
            int Mask=Cells[Index];
            const int Variants=Mask==5 || Mask==10 ? 2:4;
            for (int Step=0; Step<Variants && Cost+Step<Optimal; ++Step, Mask=Rotate(Mask))
            {
                if (!(Mask&(1<<From))) continue;
                const int Exit=Out(Mask,From);
                const int Turn=(First<0 && Step>0)?Index:First;
                if (X==Columns-1 && Y==Output && Exit==1) { Optimal=Cost+Step; Next=Turn; }
                else Search(X+DX(Exit),Y+DY(Exit),(Exit+2)%4,Seen|Bit,Cost+Step,Turn);
            }
        }
        constexpr void Check()
        {
            int X=0,Y=Input,From=3;
            Powered=0;
            while (X>=0 && X<Columns && Y>=0 && Y<Rows)
            {
                const int Index=X+Columns*Y;
                if ((Powered&(1<<Index)) || !(Cells[Index]&(1<<From))) break;
                Powered|=1<<Index;
                const int Exit=Out(Cells[Index],From);
                From=(Exit+2)%4;
                X+=DX(Exit);
                Y+=DY(Exit);
            }
            Next=-1;
            Optimal=99;
            Search(0,Input,3,0,0,-1);
        }
        constexpr bool Turn(int Index)
        {
            if (Index<0 || Index>=Count() || !Optimal) return false;
            Cells[Index]=Rotate(Cells[Index]);
            ++Turns;
            Check();
            return true;
        }
    };

    // SignalPanel's SOS receiver has a fixed 0 degree phase. Tuning is discrete.
    struct FReceiver
    {
        int Dial[3]{2,3,4};
        int Stage=1;
        constexpr int Count() const { return Stage==1?2:3; }
        constexpr void Open(int Level)
        {
            constexpr int Settings[3][3]={{2,3,4},{6,5,2},{2,2,7}};
            Stage=Level>=1 && Level<=3?Level:1;
            for (int I=0;I<3;++I) Dial[I]=Settings[Stage-1][I];
        }
        constexpr int Goal(int Index) const
        {
            constexpr int Targets[3][3]={{4,5,4},{3,3,5},{7,6,3}};
            return Targets[Stage-1][Index];
        }
        static constexpr int Hz(int Value) { return 240+60*Value; }
        static constexpr int Gain(int Value) { return 20+10*Value; }
        static constexpr int Phase(int Value) { return (Value-4)*30; }
        constexpr int Error() const
        {
            int Sum=0;
            for (int I=0;I<Count();++I)
            {
                const int Change=Goal(I)-Dial[I];
                Sum+=Change<0?-Change:Change;
            }
            return Sum;
        }
        constexpr int Assist() const
        {
            for (int I=0;I<Count();++I)
                if (Goal(I)!=Dial[I]) return 2*I+(Goal(I)>Dial[I]?1:0);
            return -1;
        }
        constexpr bool Step(int Key)
        {
            if (Key<0 || Key>=Count()*2 || !Error()) return false;
            int& Value=Dial[Key/2];
            const int New=Value+(Key%2?1:-1);
            if (New<0 || New>8) return false;
            Value=New;
            return true;
        }
    };
}
