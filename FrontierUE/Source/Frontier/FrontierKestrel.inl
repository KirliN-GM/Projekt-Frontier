#pragma once
#include "FrontierFlight.h"
#include "FrontierLanding.inl"

// Kestrel 07, third airframe. Add the aeroshell to the original pressure
// vessel, suspension and door in their own local spaces. All dimensions in cm.
// The same geometry stream is checked by Tools/FrontierFlight.test.cpp.
namespace FrontierKestrel
{
using V=FrontierLanding::FSitePoint;
using Paint=FrontierLanding::Paint;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
constexpr Paint Composite=0x1B2635,Titanium=0x4E6479,Panel=0xA7BEC7,Ceramic=0xE2EAEB,
    Edge=0x738991,Rescue=0xF25721,Warning=0xFFB338,Window=0x163754,
    Lens=0x4DC2E7,Socket=0x101921,Cold=0x8FF2FF,Hot=0xFF5038;

struct FShot
{
    V Eye,Target;
    float Vertical;
};
// Face() immediately reads positions to determine winding. Submit a complete
// ring before referencing any of its vertices, including the wraparound seam.
constexpr int JetSides=16;
template<class Mesh> void JoinJetRing(Mesh& Output,int VertexCount,int Sides=JetSides)
{
    const int Start=VertexCount-Sides;
    for (int J=0;J<Sides;++J)
    {
        const int K=Start+J,Next=Start+(J+1)%Sides;
        Output.Face(K-Sides,K,Next);
        Output.Face(K-Sides,Next,Next-Sides);
    }
}
inline FShot Frame(int Map,bool Pickup,float Time,const FrontierFlight::FCourse& P)
{
    using namespace FrontierFlight;
    const V Craft(100.*P.Forward,100.*P.Right,100.*P.Height);
    const V Feet(100.*P.Walker,0,100.*Floor(P.Walker));
    const double Sign=Side(Map);
    if (Time<Landing)
    {
        const float Glide=Ease(0,Landing,Time);
        const double Arc=std::sin(Glide*3.14159265);
        if (Pickup)
        {
            // Hold the passenger in the foreground as the ship comes in.
            return {{-1178+26.*Glide,Sign*(148+161.*Glide),101+63.*Glide},
                {-193+Craft.X*.55,Craft.Y*.27,95+35.*Glide+Craft.Z*.38},70-16*Glide};
        }
        return {{-836-278.*Glide-70*Arc,Sign*(803-481.*Glide),401-204.*Glide+70*Arc},
            Craft*.92+V(-59,0,181),35+10*Glide};
    }
    if (!Pickup || Time<Sealed)
    {
        // Keep the boots above the HUD. Dolly inward on pickup and arc
        // away from the ramp in the opposite direction during deployment.
        const float WalkT=Ease(Landing,Sealed,Time);
        const float A=Pickup?1-WalkT:WalkT;
        const double Arc=std::sin(A*3.14159265);
        return {{-766-361.*A+53*Arc,Sign*(132+87.*A+59*Arc),184-32.*A+23*Arc},
            Feet+V(7,Sign*6*Arc,82),37+10*A};
    }
    const float A=Time-Sealed;
    if (A<.83f)
    {
        const float Lock=Ease(0,.83f,A);
        return {{-796-149.*Lock,Sign*(128+83.*Lock),185+37.*Lock},
            Craft+V(-236,0,163),44+6*Lock};
    }
    const float Pan=Ease(.83f,2.65f,A);
    return {{693+159.*Pan,-829+175.*Pan,96+191.*Pan},
        Craft+V(0,0,154),52+14*Ease(.93f,1.83f,A)};
}

// Baked material IDs from the Unity shuttle. Leave the lamps, hose fittings
// and cockpit displays untouched. Do not recolour the landing site.
inline Paint Enamel(unsigned Id,Paint Original)
{
    switch (Id)
    {
        case 254: return Ceramic;
        case 253: return Titanium;
        case 252: return Warning;
        case 251: return Rescue;
        case 110: return Window;
        default: return Original;
    }
}

template<class Writer> struct TAirframe
{
    Writer& Emit;
    // Two bevelled stations along the same axis. Orient the section from
    // its actual centreline, so mirrored wings have outward normals too.
    void Loft(V A,V B,V U,V W,double ScaleU,double ScaleW,Paint Tint)
    {
        const V N=U.Cross(W),D=B-A;
        if (N.X*D.X+N.Y*D.Y+N.Z*D.Z<0) W=W*-1.;
        constexpr double S[8]={1,.72,-.72,-1,-1,-.72,.72,1};
        constexpr double H[8]={.61,1,1,.61,-.61,-1,-1,-.61};
        const auto Point=[&](int I,bool End)
        {
            return (End?B:A)+U*(S[I]*(End?ScaleU:1.))+W*(H[I]*(End?ScaleW:1.));
        };
        for (int I=0;I<8;++I)
        {
            const int J=(I+1)%8;
            const V P=Point(I,false),Q=Point(J,false),R=Point(J,true),T=Point(I,true);
            Emit(P,Q,R,T,Tint);
            Emit(A,Q,P,P,Tint);
            Emit(B,T,R,R,Tint);
        }
    }
    void Beam(V A,V B,double Width,double Depth,Paint Tint)
    {
        const V Axis=(B-A).Unit();
        const V U=Axis.Cross(std::abs(Axis.Z)<.94?Z:Y).Unit();
        const V W=Axis.Cross(U);
        const V Across=U*(.5*Width),Lift=W*(.5*Depth);
        const V L=A-Across-Lift,R=A+Across-Lift,T=A+Across+Lift,P=A-Across+Lift;
        const V D=B-A;
        Emit(P,T,R,L,Tint); Emit(L+D,R+D,T+D,P+D,Tint);
        Emit(L,R,R+D,L+D,Tint); Emit(R,T,T+D,R+D,Tint);
        Emit(T,P,P+D,T+D,Tint); Emit(P,L,L+D,P+D,Tint);
    }
    void Airfoil(double Side)
    {
        // Swept outboard wing, stepped orange identification band and
        // downturned anti-collision fence clear of the swivelling turbines.
        auto Wing=[&](double A,double B,Paint Tint)
        {
            const auto Axis=[&](double T){return V(99-108*T,Side*(181+287*T),219+36*T);};
            const auto Chord=[](double T){return 142-93*T;};
            const auto Camber=[](double T){return 28-19*T;};
            Loft(Axis(A),Axis(B),X*Chord(A),Z*Camber(A),Chord(B)/Chord(A),Camber(B)/Camber(A),Tint);
        };
        Wing(0,.39,Titanium); Wing(.39,.72,Ceramic); Wing(.72,.79,Composite);
        Wing(.79,.88,Rescue); Wing(.88,1.,Panel);
        Loft({-5,Side*463,260},{-34,Side*481,202},X*60,Y*7,.46,.54,Composite);
        Beam({30,Side*469,253},{-39,Side*469,253},5,8,Side<0?Hot:Cold);
        Beam({106,Side*293,212},{15,Side*428,239},7,10,Titanium);
        Beam({-43,Side*281,231},{-53,Side*441,251},5,6,Composite);
        Beam({157,Side*299,228},{48,Side*456,251},6,7,Panel);
        // Twin canted stabilisers. Cap height stays below the pad's 535 cm
        // clearance even on the tallest variant of the approach.
        Loft({-119,Side*92,344},{-246,Side*173,466},X*128,Y*17,.34,.45,Composite);
        Loft({-127,Side*98,357},{-224,Side*163,450},X*94,Y*20,.43,.54,Panel);
        Loft({-245,Side*172,463},{-255,Side*178,478},X*46,Y*8,.82,.95,Rescue);
        Beam({-288,Side*176,473},{-214,Side*176,473},7,4,Warning);
        Beam({-247,Side*98,356},{-289,Side*172,465},11,11,Titanium);
        Beam({-264,Side*137,412},{-274,Side*153,435},12,12,Rescue);
        Beam({-79,Side*117,362},{-160,Side*171,438},7,7,Titanium);
    }
    void Nose(double Side)
    {
        // Tapered cheeks flank the canopy. Raised brow and raked panes
        // leave the original, smaller glass behind as the cockpit interior.
        Loft({254,Side*107,169},{444,Side*86,175},Y*24,Z*36,.81,.55,Panel);
        Loft({344,Side*111,178},{450,Side*89,181},Y*13,Z*16,.85,.58,Composite);
        Beam({338,Side*125,177},{443,Side*102,180},4,6,Rescue);
        Beam({321,Side*121,194},{445,Side*96,197},7,8,Ceramic);
        Beam({273,Side*79,313},{432,Side*66,291},10,12,Composite);
        Beam({431,Side*66,291},{461,Side*70,194},10,10,Titanium);
        Beam({433,Side*66,286},{443,Side*90,258},9,9,Composite);
        Beam({443,Side*90,258},{460,Side*98,195},9,10,Composite);
        // Reverse the mirrored face order to keep the exterior visible.
        auto Pane=[&](V A,V B,V C,V D,Paint Tint)
        {
            if (Side>0) Emit(A,B,C,D,Tint);
            else Emit(A,D,C,B,Tint);
        };
        const V A(464,0,194),B(461,Side*70,194),C(431,Side*66,291),D(435,0,291);
        const V E(460,Side*98,195),F(443,Side*90,258);
        Pane(A,B,C,D,Window);
        Pane(B,E,F,C,0x1C4E68);
        Pane(F,E,{345,Side*120,195},{342,Side*119,267},0x214B65);
        Beam({352,Side*119,267},{351,Side*120,194},6,9,Composite);
        Beam({343,Side*119,269},{444,Side*90,258},6,9,Titanium);
        // Reflected strip in the windscreen, pitched along the actual pane.
        Pane(A+(D-A)*.78+X,B+(C-B)*.78+X,B+(C-B)*.82+X,A+(D-A)*.82+X,0x3E829F);
        Beam({465,Side*34,184},{466,Side*75,184},8,9,Socket);
        Beam({469,Side*36,184},{470,Side*72,184},3,4,Cold);
        Beam({188,Side*112,100},{404,Side*75,135},6,9,Rescue);
    }
    void Keel()
    {
        // The undercarriage fills the frame during liftoff. Split the keel
        // into heat plates, service access and a stepped sensor fairing.
        Loft({-274,0,66},{85,0,72},Y*72,Z*14,.97,1.3,Composite);
        Loft({-242,0,54},{-162,0,54},Y*56,Z*5,1.,1.,Titanium);
        Loft({-154,0,55},{-22,0,57},Y*57,Z*7,1.,1.,Panel);
        Loft({-134,0,49},{-42,0,50},Y*44,Z*5,1.,1.,Composite);
        Loft({-16,0,57},{77,0,60},Y*56,Z*6,1.,1.,Titanium);
        Loft({72,0,72},{312,0,116},Y*66,Z*20,.74,.92,Composite);
        Loft({128,0,74},{268,0,99},Y*44,Z*19,.7,.62,Titanium);
        Loft({283,0,105},{389,0,126},Y*41,Z*17,.57,.79,Panel);
        for (double S:{-1.,1.})
        {
            Beam({-246,S*62,54},{76,S*61,57},9,9,Edge);
            Beam({75,S*61,57},{276,S*47,97},7,9,Rescue);
            Beam({-251,S*97,65},{76,S*95,77},12,11,Composite);
            for (double D:{-219.,-201.,-183.})
                Beam({D,S*6,48},{D-10,S*47,48},8,5,Rescue);
            Beam({-124,S*36,44},{-52,S*36,45},5,4,Cold);
            Beam({-7,S*16,51},{61,S*16,53},16,7,Socket);
            for (int J=0;J<6;++J)
            {
                const double D=11.*J;
                Beam({-2+D,S*8,48+D*.03},{-2+D,S*24,48+D*.03},4,4,Edge);
            }
        }
    }
    void Bay(double Side)
    {
        // Load-bearing arch and external conduits frame the passenger
        // corridor. Keep the centre line unobstructed for every armour rig.
        Loft({-283,Side*140,86},{-289,Side*147,301},X*27,Y*17,.92,.78,Titanium);
        Beam({-317,Side*144,104},{-317,Side*145,262},9,10,Composite);
        Beam({-318,Side*145,105},{-318,Side*145,181},10,11,Rescue);
        Beam({-311,Side*141,264},{-313,Side*139,313},10,14,Panel);
        Beam({-315,Side*141,308},{-317,Side*92,346},14,15,Panel);
        Beam({-315,Side*90,347},{-315,Side*35,347},10,12,Ceramic);
        for (int I=0;I<4;++I)
        {
            const double H=193+14.*I;
            Beam({-323,Side*138,H},{-323,Side*152,H+6},5,5,Edge);
        }
        for (double D:{-272.,-228.,-184.,-140.})
        {
            // Side bench surrounds, webbing and overhead grip rail.
            Beam({D,Side*74,112},{D,Side*74,164},5,7,Composite);
            Beam({D,Side*74,217},{D,Side*74,272},5,7,Rescue);
            Beam({D,Side*73,261},{D,Side*54,294},4,4,Titanium);
        }
        Beam({-292,Side*54,293},{-141,Side*54,293},5,5,Warning);
        Beam({-290,Side*48,301},{-127,Side*48,301},3,4,Cold);
        // Twin orange umbilicals disappear through strain-relief collars
        // on the aft shoulder. Keep all service lines outside the airlock.
        const auto Point=[&](double Across,double Height){return V(-325,Side*Across,Height);};
        for(double K:{0.,6.})
        {
            const auto Tint=K>0?Edge:Rescue;
            Beam(Point(119+K,140),Point(119+K,168),4,4,Tint);
            Beam(Point(119+K,168),Point(134+K,184),4,4,Tint);
            Beam(Point(134+K,184),Point(134+K,256),4,4,Tint);
            Beam(Point(134+K,256),Point(117+K,277),4,4,Tint);
        }
        for(double H:{140.,188.,249.,277.})
        {
            const double Centre=H>150&&H<270?137:120;
            Beam(Point(Centre-8,H)+X*3,Point(Centre+8,H)+X*3,14,8,Composite);
            Beam(Point(Centre-6,H)-X*4,Point(Centre+6,H)-X*4,2,3,Edge);
        }
        // Thin light traps and alternating rescue markers on the top arch.
        for(int I=0;I<3;++I)
        {
            const double V0=97.+I*8.;
            Beam(Point(V0,316)+X*7,Point(V0+9,330)+X*7,5,3,I==1?Warning:Composite);
        }
    }
    void Hull()
    {
        Loft({354,0,150},{471,0,171},Y*94,Z*32,.94,.87,Composite);
        Loft({467,0,172},{491,0,164},Y*89,Z*25,.65,.56,Ceramic);
        Loft({484,0,164},{496,0,164},Y*48,Z*10,.89,.73,Titanium);
        Loft({494,0,164},{498,0,164},Y*23,Z*6,.83,.57,Lens);
        Beam({464,0,192},{435,0,294},6,6,Composite);
        Beam({435,-67,292},{435,67,292},10,10,Composite);
        Loft({-296,0,335},{-312,0,349},Y*91,Z*12,.89,.55,Titanium);
        Keel();
        for (double S:{-1.,1.}) { Airfoil(S); Nose(S); Bay(S); }
    }
    void Turbines()
    {
        for (double S:{-1.,1.})
        {
            // Local +Z faces aft at hover. Shape the intake and the
            // articulated outboard pod around the original tilt joint.
            const double C=S*235;
            Loft({-54,C,0},{47,C,0},Y*68,Z*69,.99,1.,Composite);
            Loft({-48,C,0},{32,C,0},Y*70,Z*71,.99,.99,Panel);
            Loft({33,C,0},{47,C,0},Y*69,Z*70,1.,1.,Rescue);
            Loft({-38,C,70},{20,C,70},Y*38,Z*5,1.,1.,Titanium);
            for (int J=-2;J<=2;++J)
            {
                const double U=J*10.;
                Beam({U-10,C-24,76},{U-10,C+24,76},5,4,Composite);
            }
            Loft({-87,S*329,0},{88,S*330,0},Y*34,Z*73,.92,.78,Composite);
            Loft({-71,S*335,0},{69,S*335,0},Y*33,Z*69,.96,.8,Titanium);
            Loft({-35,S*339,0},{54,S*339,0},Y*31,Z*66,.98,.79,Panel);
            Beam({-59,S*368,25},{19,S*370,25},6,18,Rescue);
            for (int J=-2;J<=2;++J)
                Beam({J*12.-6,S*370,-8},{J*12.+5,S*370,-31},6,7,Composite);
            Beam({-68,S*322,72},{61,S*322,61},16,7,Composite);
            Beam({-66,S*322,76},{-25,S*322,74},10,4,S<0?Hot:Cold);
            // Stencilled 07 on both gimbal fairings. The engine is rotated
            // ninety degrees on approach so local X is now the vertical.
            Beam({-2,S*329,68},{34,S*329,68},37,10,Socket);
            auto Mark=[&](double A,double B,double D,double E,Paint PaintCode=Panel)
            {
                Beam({A,S*329-B,74},{D,S*329-E,74},3,3,PaintCode);
            };
            Mark(29,12,29,1); Mark(29,12,7,12); Mark(29,1,7,1); Mark(7,12,7,1);
            Mark(29,-3,29,-16); Mark(29,-16,7,-8);
            Mark(2,12,2,-16,Rescue);
            // Recessed heat fins and the two side latches are attached to
            // the motor, so they also stay in place during the pivot.
            for(double K:{-1.,1.})
            {
                const double Q=C+K*32;
                Beam({-32,Q,68},{15,Q,68},5,8,Edge);
                Beam({-34,Q,73},{-21,Q,73},5,3,Warning);
                Beam({-66,Q,51},{-50,Q,57},6,7,Composite);
                Beam({-66,Q,55},{-59,Q,58},3,2,Panel);
            }
            for(int J=0;J<6;++J)
            {
                const double T=FrontierLanding::Turn*J/6.;
                const V D(0,std::cos(T),std::sin(T)),E(0,-std::sin(T),std::cos(T));
                const V O(-129,C,0);
                Beam(O+D*55-E*9,O+D*55+E*9,4,4,J%2?Edge:Rescue);
            }
            for (int J=0;J<12;++J)
            {
                const double T=FrontierLanding::Turn*J/12.;
                const V D(0,std::cos(T),std::sin(T)),O(0,C,0);
                Beam(O-X*90+D*45,O-X*129+D*55,8,6,J%3?Titanium:Panel);
                Beam(O-X*110+D*52,O-X*122+D*55,3,3,J%3?Edge:Warning);
            }
        }
    }
    void Suspension()
    {
        for(double Side:{-1.,1.})
        for(int J=0;J<2;++J)
        {
            const V Foot(J?214.4:-215.7,Side*(J?103.4:123.8),0);
            for(double D:{-1.,1.})
            {
                const V Rod=Foot+X*(D*16.5);
                Beam(Rod+Z*28,Rod+Z*32,16,16,Rescue);
                Beam(Rod+Z*44,Rod+Z*48,15,15,Edge);
            }
            Beam(Foot-X*33+Y*(Side*23)+Z*8,Foot+X*33+Y*(Side*23)+Z*8,3,3,Warning);
        }
    }
    void Ramp()
    {
        // In ramp space +X is the tread normal. Segmented path arrows are
        // clear of the sliding piston pins on both edges.
        for (double S:{-1.,1.})
        {
            for (int I=0;I<4;++I)
            {
                const double H=33+I*46.;
                Beam({1.,S*23,H},{1.,S*47,H+11},4,1.9,Warning);
                Beam({1.,S*58,H-8},{1.,S*58,H+8},5,1.9,Edge);
            }
            Beam({-17,S*66,22},{-17,S*66,171},5,4,Rescue);
        }
    }
    void Status()
    {
        // One emissive circuit on the fixed frame. Amber flight interlock,
        // green boarding clearance only after the ramp has fully extended.
        for (double S:{-1.,1.})
        {
            Beam({-314,S*125.9,197},{-314,S*125.9,238},8,9,Cold);
            Beam({-319,S*84,347},{-319,S*52,347},5,4,Cold);
        }
    }
};
}
