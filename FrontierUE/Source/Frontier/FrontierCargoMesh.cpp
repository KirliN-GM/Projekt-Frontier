#include "FrontierGame.h"
#include "FrontierRelief.h"
#include "FrontierMenuSave.h"
#include "FrontierStudioCapture.h"
#include "FrontierRewards.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Sound/SoundWaveProcedural.h"

namespace FrontierCargo
{
using V=FVector;
const V X(1,0,0),Y(0,1,0),Z(0,0,1);
const V Pin(0,36,61);
constexpr uint32
    Carbon=0x15202C, Black=0x090E15, Metal=0x637687, Steel=0xAEC0CA, Chrome=0xDCE2E4,
    Warning=0xFFB32A, Scarlet=0xBF3423, Lamp=0x00FFFF, White=0xFFFFFF;

struct FPalette
{
    uint32 Enamel,Shoulder,Stripe;
    FLinearColor Light;
};
const FPalette Finish[]={
    {0xC7D1D8,0xF5F6F6,0xAF2524,{.43f,.75f,.93f}},
    {0x228575,0x40B89E,0xA3EB77,{.05f,.95f,.48f}},
    {0x355D96,0x638FC9,0x70DBFF,{.07f,.47f,1.f}},
    {0x694883,0x9371BA,0xFA92FF,{.74f,.17f,1.f}},
    {0xB66D24,0xECAF4F,0xFFE683,{1.f,.55f,.08f}},
    {0xA43320,0xE45021,0xFFD58D,{1.f,.14f,.042f}}
};
constexpr int Tiers=UE_ARRAY_COUNT(Finish);

struct FTravel
{
    float Dog[2],Angle,Flash,Orbit;
    explicit FTravel(float T)
    {
        using FrontierRewards::Ease;
        // Final three impacts of the bundled 48 kHz sample. The lid can only
        // move after both locks clear the top edge of the body.
        Dog[0]=Ease((T-.37f)/.18f);
        Dog[1]=Ease((T-.54f)/.18f);
        Angle=104.f*Ease((T-.72f)/.64f)-5.f*Ease((T-1.36f)/.13f)+2.f*Ease((T-1.49f)/.14f);
        Flash=Ease((T-.76f)/.49f)-.74f*Ease((T-1.29f)/.33f);
        Orbit=Ease(T/1.65f);
    }
};

// Rigid pieces are built once. Fasteners, inserts, gaskets and decals all
// share the alloy section. The remaining two batches are the signal lamps.
struct FPart
{
    struct FStream
    {
        TArray<V> Points,Normals;
        TArray<FVector2D> UV;
        TArray<FProcMeshTangent> Tangents;
        TArray<FColor> Colors;
        TArray<int32> Triangles;
    };
    FStream Surface[3];

    void Face(V A,V B,V C,V D,uint32 Paint,bool Quad=true)
    {
        auto& S=Surface[Paint==Lamp?1:Paint==White?2:0];
        const V N=V::CrossProduct(B-A,C-A).GetSafeNormal();
        const int Base=S.Points.Num();
        FColor Color=FLinearColor::FromSRGBColor(FColor(uint8(Paint>>16),uint8(Paint>>8),uint8(Paint))).ToFColor(false);
        Color.A=Paint==Metal || Paint==Steel || Paint==Chrome?187:108;
        const V Tangent=(B-A).GetSafeNormal(),Bitangent=V::CrossProduct(N,Tangent);
        auto Put=[&](V Pt)
        {
            S.Points.Add(Pt);
            S.Normals.Add(N);
            S.UV.Add(FVector2D(V::DotProduct(Pt,Tangent),V::DotProduct(Pt,Bitangent))*.023);
            S.Tangents.Add(FProcMeshTangent(Tangent,false));
            S.Colors.Add(Color);
        };
        Put(A); Put(B); Put(C);
        S.Triangles.Append({Base,Base+2,Base+1});
        if(Quad){Put(D);S.Triangles.Append({Base,Base+3,Base+2});}
    }

    // Clipped corners in the face plane and a narrow, light-catching edge
    // around both faces. U and W are the two axes of the panel.
    void Panel(V Center,double Width,double Height,double Depth,uint32 Paint,double Radius,
               V U=X,V W=Z)
    {
        const double R=FMath::Min(Radius,.46*FMath::Min(Width,Height));
        const double B=FMath::Min(.48*R,.24*Depth);
        const V Axis=V::CrossProduct(U,W);
        auto Corner=[&](int Id,double Edge,double H)
        {
            const double A=Width*.5-Edge,D=Height*.5-Edge,C=R-Edge*.5;
            const double Px[]={-A+C,A-C,A,A,A-C,-A+C,-A,-A};
            const double Py[]={-D,-D,-D+C,D-C,D,D,D-C,-D+C};
            return Center+U*Px[Id]+W*Py[Id]+Axis*H;
        };
        const double Half=Depth*.5;
        for(int I=0;I<8;++I)
        {
            const int J=(I+1)%8;
            const V P=Corner(I,B,-Half),Q=Corner(J,B,-Half),
                E=Corner(I,0,B-Half),F=Corner(J,0,B-Half),
                G=Corner(I,0,Half-B),H=Corner(J,0,Half-B),
                L=Corner(I,B,Half),M=Corner(J,B,Half);
            Face(P,Q,F,E,Paint); Face(E,F,H,G,Paint); Face(G,H,M,L,Paint);
            Face(Center+Axis*Half,L,M,M,Paint,false);
            Face(Center-Axis*Half,Q,P,P,Paint,false);
        }
    }

    void Bar(V P,V U,V W,V H,uint32 Paint)
    {
        const V A=P-U-W-H,B=P+U-W-H,C=P+U+W-H,D=P-U+W-H,L=H*2;
        Face(D,C,B,A,Paint); Face(A+L,B+L,C+L,D+L,Paint);
        Face(A,B,B+L,A+L,Paint); Face(B,C,C+L,B+L,Paint);
        Face(C,D,D+L,C+L,Paint); Face(D,A,A+L,D+L,Paint);
    }
    void Box(V P,V Size,uint32 Paint){Bar(P,X*Size.X*.5,Y*Size.Y*.5,Z*Size.Z*.5,Paint);}
    void Rod(V A,V B,double Radius,uint32 Paint,int Count=12)
    {
        const V Axis=(B-A).GetSafeNormal();
        const V U=V::CrossProduct(FMath::Abs(Axis.Z)>.9?Y:Z,Axis).GetSafeNormal()*Radius;
        const V W=V::CrossProduct(Axis,U);
        V Last=U;
        for(int I=1;I<=Count;++I)
        {
            const double T=6.28318530718*I/Count;
            const V Next=U*FMath::Cos(T)+W*FMath::Sin(T);
            Face(A+Last,A+Next,B+Next,B+Last,Paint);
            Face(B,B+Last,B+Next,B+Next,Paint,false);
            Face(A,A+Next,A+Last,A+Last,Paint,false);
            Last=Next;
        }
    }
    void Nut(V P,V N=-Y)
    {
        Rod(P-N*.2,P+N*.28,1.04,Black,8);
        Rod(P+N*.28,P+N*.49,.73,Steel,6);
        Rod(P+N*.49,P+N*.55,.36,Carbon,6);
    }

    int32 Install(UProceduralMeshComponent& Mesh)
    {
        int32 Count=0;
        for(int I=0;I<3;++I)
        {
            auto& S=Surface[I];
            if(S.Points.IsEmpty()) continue;
            Mesh.CreateMeshSection(I,S.Points,S.Triangles,S.Normals,S.UV,S.Colors,S.Tangents,false);
            Count+=S.Triangles.Num()/3;
        }
        return Count;
    }
};

void Chassis(FPart& Part,int Grade)
{
    const auto& P=Finish[Grade];
    // Collector plinth, dark undertray, skids and resilient lower bumper.
    Part.Box(V(0,0,-13),V(1900,1900,10),0x111C2B);
    Part.Rod(-Z*9,-Z*5,94,0x182535,64);
    Part.Rod(-Z*5,-Z*4.6,89,Metal,64);
    Part.Rod(-Z*4.6,-Z*4.3,88,0x192737,64);
    Part.Rod(-Z*4.3,-Z*4.12,78,Black,64);
    Part.Rod(-Z*4.12,-Z*4,74,0x233141,64);
    Part.Panel(V(0,0,-3.84),112,82,.24,Black,10,X,Y);
    for(int I=0;I<60;++I)
    {
        const V U=X.RotateAngleAxis(I*6.,Z),W=V::CrossProduct(Z,U);
        Part.Bar(U*80.-Z*4.3,U*(I%5?1.:2.),W*(I%5?.28:1.55),Z*.2,I%5?Metal:Lamp);
    }
    Part.Panel(V(0,0,5),102,74,11,Carbon,5,X,Y);
    Part.Panel(V(0,0,6),105,77,8,P.Enamel,5,X,Y);
    Part.Panel(V(0,0,10),103,75,1.35,Black,4,X,Y);
    Part.Panel(V(0,0,14),104,76,6,P.Shoulder,4,X,Y);
    Part.Panel(V(0,0,17),103,75,1.25,Carbon,4,X,Y);
    Part.Panel(V(0,0,21),98,70,8,Metal,4,X,Y);
    for(double S:{-1.,1.})
    {
        for(double K:{-1.,1.})
        {
            Part.Panel(V(S*42,K*28,0),19,15,7,Black,3,X,Y);
            Part.Panel(V(S*42,K*28,1),20,16,3,Metal,3,X,Y);
            Part.Panel(V(S*47,K*33,35),11,11,47,Carbon,3,X,Y);
            Part.Panel(V(S*47.5,K*33.5,35),11,11,41,P.Shoulder,3,X,Y);
            Part.Panel(V(S*48,K*34,35),11,11,34,Metal,3,X,Y);
            Part.Panel(V(S*48,K*34,35),11.5,11.5,27,P.Enamel,3,X,Y);
            Part.Nut(V(S*47.5,K*39,52),K*Y);
            Part.Nut(V(S*47.5,K*39,18),K*Y);
            Part.Nut(V(S*53,K*33.5,52),S*X);
            Part.Nut(V(S*53,K*33.5,18),S*X);
        }
        Part.Panel(V(0,S*34,38),93,43,6,Carbon,3);
        Part.Panel(V(0,S*36,37),84,39,4,P.Enamel,3);
        Part.Panel(V(S*47,0,38),67,43,6,Carbon,3,Y,Z);
        Part.Panel(V(S*49,0,37),56,39,4,P.Enamel,3,Y,Z);
        // Flush side handles, cut vents and illuminated side markers.
        Part.Panel(V(S*51,0,43.5),39,16,2,Metal,2,Y,Z);
        Part.Panel(V(S*52,0,43.5),34,12,2,Black,2,Y,Z);
        Part.Rod(V(S*54,-15,46),V(S*54,15,46),1.6,Steel);
        Part.Rod(V(S*54,-10,46),V(S*54,10,46),1.85,Carbon);
        Part.Box(V(S*53,0,40),V(1,19,1),Lamp);
        Part.Panel(V(S*51,0,27),36,11,1.8,Carbon,2,Y,Z);
        for(int I=-4;I<=4;++I)
            Part.Box(V(S*52,I*3.6,27),V(1,1.35,8),Metal);
        for(double K:{-1.,1.})
        {
            Part.Box(V(S*51.5,23*K,36),V(1,3,30),P.Stripe);
            for(int I=-3;I<=3;++I)
                Part.Bar(V(S*52,23*K,36+I*3.8),X*.15,Y*1.6+Z*.8,Z*.82,Carbon);
        }
        Part.Panel(V(0,S*34,58),99,9,4,Metal,2,X,Y);
        Part.Panel(V(S*47,0,58),9,68,4,Metal,2,X,Y);
        Part.Panel(V(0,S*34,60),98,7,1.8,Black,2,X,Y);
        Part.Panel(V(S*47,0,60),7,67,1.8,Black,2,X,Y);
        Part.Box(V(0,S*34,61),V(81,1,.42),Steel);
        Part.Box(V(S*47,0,61),V(1,52,.42),Steel);
        Part.Box(V(0,S*30.4,53),V(73,1,2),Lamp);
        Part.Box(V(S*43.5,0,53),V(1,49,2),Lamp);
        Part.Rod(V(22*S,36,61),V(40*S,36,61),3.7,Carbon);
        Part.Rod(V(21*S,36,61),V(41*S,36,61),2.3,Steel);
        Part.Box(V(S*25,-38.5,12.7),V(26,1.2,2.4),Carbon);
        Part.Box(V(S*25,-39.2,12.7),V(19,.3,1),White);
        Part.Panel(V(S*29,-38.4,37),23,32,1.6,P.Shoulder,2);
        Part.Panel(V(S*29,-39.3,37),20,29,1.3,Carbon,2);
        Part.Box(V(S*29,-39.4,32),V(17,2,15),P.Enamel);
        for(int I=-3;I<=3;++I)
            Part.Bar(V(S*29+I*2.15,-40.5,26.8),X*.57,Z*1.4-X*.52,-Y*.16,P.Stripe);
        Part.Box(V(S*29,-39.5,48),V(15,1.8,2),Lamp);
        for(double K:{-1.,1.}) Part.Nut(V(S*29+K*8.6,-39.9,22.9));
        Part.Nut(V(S*38,-38.4,6)); Part.Nut(V(S*12,-38.4,6));
    }
    // Hazard placard and mechanical ID plate. These are geometry and stay
    // crisp at oblique angles. No font or external textures are needed.
    Part.Panel(V(0,-38.5,38),30,32,2,Metal,3);
    Part.Panel(V(0,-39.5,38),27,29,1.6,Carbon,2);
    auto Sign=[&](double D,double Depth,uint32 Paint)
    {
        const V A(0,Depth,39+D),B(-D,Depth,39-.72*D),C(D,Depth,39-.72*D);
        Part.Face(A,B,C,C,Paint,false);
    };
    if(Grade==0)
    {
        Sign(10,-40.45,Warning); Sign(7.7,-40.55,Carbon);
        Part.Box(V(0,-40.72,40),V(1.7,.35,6.1),Warning);
        Part.Box(V(0,-40.72,35),V(1.7,.35,1.7),Warning);
    }
    else
    {
        // A different seal for each grade, identifiable even in monochrome.
        // Cut-out triangle, hexagon, diamond, star and six-bladed crest.
        constexpr int Petals[]={0,3,6,4,5,6};
        const int Arms=Petals[Grade];
        for(int I=0;I<Arms;++I)
        {
            const V U=Z.RotateAngleAxis(360.*I/Arms,-Y);
            const V W=V::CrossProduct(-Y,U);
            const V C(0,-40.68,39.4);
            const V Nose=C+U*8.95;
            const double Shoulder=Grade<=3?4.6:2.65;
            const V Left=C+U*Shoulder-W*(Grade==1?6.1:3.75),Right=C+U*Shoulder+W*(Grade==1?6.1:3.75);
            Part.Face(Left,Nose,Right,Right,P.Stripe,false);
            if(Grade==5)
                Part.Face(Left,C+U*9.85-W*3.1,Nose,Nose,P.Shoulder,false);
        }
        Part.Rod(V(0,-40.3,39.4),V(0,-40.73,39.4),3.7,Metal,Arms);
        Part.Rod(V(0,-40.74,39.4),V(0,-40.8,39.4),2.6,Lamp,Arms);
    }
    for(int I=-7;I<=7;++I) Part.Box(V(I*1.18,-40.55,28),V(I%3?.48:.98,.35,2.6),Chrome);
    for(int I=0;I<6;++I) Part.Box(V(10-I*4,-38.3,19.5),V(3,1.25,1.56),I<=Grade?Lamp:Black);
    // Fitted liner and luminous containment capsule inside.
    Part.Panel(V(0,0,36),86,60,8,Black,6,X,Y);
    Part.Panel(V(0,0,40),63,41,5,Steel,6,X,Y);
    Part.Panel(V(0,0,42),59,38,5,Carbon,6,X,Y);
    Part.Rod(Z*44,Z*47,17,Metal,24);
    Part.Rod(Z*47,Z*48,14,Lamp,24);
    Part.Rod(Z*48,Z*49,12,Carbon,24);
    Part.Rod(Z*49,Z*50,8,White,16);
    for(double S:{-1.,1.})
        for(int I=-2;I<=2;++I) Part.Box(V(23*S,I*5,45),V(6,2,1.4),Lamp);
}

void Lid(FPart& Part,int Grade)
{
    const auto& P=Finish[Grade];
    Part.Panel(V(0,0,66.4),106,79,10.2,Carbon,5,X,Y);
    Part.Panel(V(0,0,68.2),107,80,10,P.Shoulder,6,X,Y);
    Part.Panel(V(0,0,73.2),96,68,1.6,Metal,5,X,Y);
    Part.Panel(V(0,0,74),92,64,1.6,Carbon,5,X,Y);
    Part.Panel(V(0,0,74.9),85,58,2.4,P.Enamel,5,X,Y);
    Part.Panel(V(0,0,76.4),42,19,1.4,Carbon,3,X,Y);
    Part.Panel(V(0,0,77.1),38,14,1.2,Metal,2,X,Y);
    Part.Box(V(0,0,78),V(24,4,.9),Lamp);
    Part.Panel(V(0,-40,68),36,7,2,Carbon,1.75);
    for(double S:{-1.,1.})
    {
        Part.Nut(V(S*43,-40,68));
        Part.Panel(V(11*S,-41,68),10,2.2,1.4,White,.6);
        Part.Panel(V(S*32,-39.2,68),28,8,2,P.Enamel,1.5);
        for(int I=-3;I<=3;++I)
            Part.Bar(V(S*32+I*3,-40.32,68),X*.95,Z*2-X*.84,-Y*.24,P.Stripe);
        Part.Box(V(0,S*24,76.2),V(32,3,1),Carbon);
        Part.Box(V(0,S*24,76.6),V(24,1.5,.75),White);
        Part.Panel(V(36*S,0,76.6),11,51,2.4,Black,2.8,X,Y);
        Part.Panel(V(36*S,0,78),8,42,3.8,Metal,2.8,X,Y);
        Part.Panel(V(36*S,0,79.8),6,34,2,P.Shoulder,2,X,Y);
        Part.Panel(V(52*S,0,68),39,6,4,Carbon,1.4,Y,Z);
        Part.Box(V(54*S,0,68),V(1.2,32,1.8),Lamp);
        for(double K:{-1.,1.})
        {
            Part.Nut(V(S*36,K*23,77.7),Z);
            Part.Nut(V(S*23,K*22,76.1),Z);
            Part.Panel(V(S*47,K*27,71),11,17,7,Metal,3,X,Y);
            Part.Panel(V(S*47,K*27,74),8,14,3,Carbon,3,X,Y);
        }
    }
    Part.Rod(V(1,-41,68),V(1,-41.8,68),2.1,Lamp);
    // Recessed seal, cooling channels and illuminated locking ring. The model
    // opens far enough that the underside fills the upper third of the view.
    Part.Panel(V(0,0,61.5),82,54,3,Steel,5,X,Y);
    Part.Panel(V(0,0,60),78,50,3,Carbon,5,X,Y);
    Part.Panel(V(0,0,58.4),71,43,1,Metal,4,X,Y);
    Part.Panel(V(0,0,57.8),67,40,1.1,Black,4,X,Y);
    Part.Rod(Z*54,Z*58,17.4,Metal,32);
    Part.Rod(Z*53.6,Z*54,15.7,Lamp,32);
    Part.Rod(Z*53.1,Z*53.6,14,Carbon,32);
    Part.Rod(Z*52.5,Z*53.1,10,P.Enamel,16);
    Part.Rod(Z*52,Z*52.5,8,Black,8);
    for(int I=0;I<3;++I)
    {
        const V U=X.RotateAngleAxis(I*120.,Z),W=V::CrossProduct(Z,U);
        Part.Bar(U*4.4+Z*51.6,U*2.7,W*.82,Z*.56,White);
    }
    for(double S:{-1.,1.})
    {
        for(int I=-3;I<=3;++I)
        {
            Part.Box(V(S*25,I*4,57),V(12,2.3,1),Metal);
            Part.Box(V(S*25,I*4,56.5),V(8,1.2,.7),I==0?White:Lamp);
        }
        for(double K:{-1.,1.}) Part.Nut(V(S*34,K*20,58.6),-Z);
    }
}
void CatchPlate(FPart& Part,int Grade,double Side)
{
    const auto& P=Finish[Grade];
    const V C(Side*29,-42,56);
    Part.Panel(C,12,22,4,Black,2);
    Part.Panel(C-Y*1.6,10,20,3,Steel,2);
    Part.Panel(C-Y*3,7,15,2,P.Shoulder,1.5);
    Part.Rod(C-X*6-Y*2+Z*7,C+X*6-Y*2+Z*7,1.9,Metal);
    Part.Rod(C-X*4-Y*2+Z*7,C+X*4-Y*2+Z*7,2.1,Carbon);
    Part.Box(C-Y*4.3,V(5,1,2.2),Lamp);
    Part.Nut(C-Y*4-Z*5);
}

bool ReadSound(TArray<uint8>& Bytes)
{
    // One fixed-format cooked asset. Reject malformed or compressed files
    // rather than feeding headers, unknown data or partial samples to the mixer.
    static constexpr uint8 Header[]={
        'R','I','F','F',36,238,2,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
        1,0,1,0,128,187,0,0,0,119,1,0,2,0,16,0,'d','a','t','a',0,238,2,0
    };
    return FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("FrontierData/Chest.wav")))
        && Bytes.Num()==44+2*96000 && FMemory::Memcmp(Bytes.GetData(),Header,sizeof(Header))==0;
}
} // namespace FrontierCargo

struct FFrontierCargo
{
    TWeakObjectPtr<AActor> Studio;
    TWeakObjectPtr<USceneCaptureComponent2D> Lens;
    TWeakObjectPtr<UProceduralMeshComponent> Cover,Locks[2];
    TWeakObjectPtr<UPointLightComponent> Beacon;
    TWeakObjectPtr<UAudioComponent> Voice;
    int32 Grade=INDEX_NONE;
    float Previous=-1,Sample=-1;
    double SoundEnd=0;

    ~FFrontierCargo()
    {
        if(auto* Channel=Voice.Get()) Channel->Stop();
        if(auto* Rig=Studio.Get())
            if(auto* World=Rig->GetWorld(); World && !World->bIsTearingDown) Rig->Destroy();
    }
    void Sound(AActor& Owner,const UFrontierMenuSave& Prefs)
    {
        if(Prefs.bMuted || Prefs.EffectsLevel<=0) return;
        TArray<uint8> Bytes;
        if(!FrontierCargo::ReadSound(Bytes))
        {
            UE_LOG(LogTemp,Warning,TEXT("FRONTIER_CHEST invalid or missing PCM cue"));
            return;
        }
        auto* W=NewObject<USoundWaveProcedural>(&Owner,NAME_None,RF_Transient);
        W->SetSampleRate(48000);
        W->NumChannels=1;
        W->Duration=2.f;
        W->bLooping=false;
        W->QueueAudio(Bytes.GetData()+44,Bytes.Num()-44);
        Voice=UGameplayStatics::SpawnSound2D(&Owner,W,.009f*FMath::Clamp(Prefs.EffectsLevel,0,100));
        // A skip advances only the view clock. Finish the sample on real
        // time even if a tap skips the opening and shows the results early.
        SoundEnd=FPlatformTime::Seconds()+2.1;
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_CHEST pcm=96000 channel=%d"),Voice.IsValid()?1:0);
    }
    void Init(AActor& Owner,int32 Rarity)
    {
        using namespace FrontierCargo;
        Grade=Rarity;
        auto* Enamel=FrontierRelief::Select(TEXT("Alloy"),LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_OperatorAlloy.M_OperatorAlloy")));
        auto* Signal=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_Signal.M_Signal"));
        if(!Enamel || !Signal)
        {
            UE_LOG(LogTemp,Error,TEXT("FRONTIER_CHEST invalid material"));
            return;
        }
        const V Origin(0,0,267000);
        FActorSpawnParameters Options;
        Options.Owner=&Owner;
        Options.ObjectFlags|=RF_Transient;
        Options.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Actor=Owner.GetWorld()->SpawnActor<AActor>(AActor::StaticClass(),Origin,FRotator::ZeroRotator,Options);
        if(!Actor) return;
        Studio=Actor;
        Actor->SetActorEnableCollision(false);
        Actor->SetActorTickEnabled(false);
        auto* Root=NewObject<USceneComponent>(Actor,NAME_None,RF_Transient);
        Actor->SetRootComponent(Root);
        Root->SetWorldLocation(Origin);
        Root->RegisterComponent();
        auto* Camera=NewObject<USceneCaptureComponent2D>(Actor,NAME_None,RF_Transient);
        Lens=Camera;
        Camera->SetupAttachment(Root);
        Camera->bCaptureEveryFrame=false;
        Camera->bCaptureOnMovement=false;
        Camera->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Camera->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
        Camera->ShowFlags.SetAtmosphere(false);
        Camera->ShowFlags.SetFog(false);
        Camera->ShowFlags.SetMotionBlur(false);
        const bool DetailedPreview=FrontierMobile::ArtDetail();
        Camera->ShowFlags.SetDynamicShadows(DetailedPreview);
        Camera->ShowFlags.SetTemporalAA(false);
        auto& Post=Camera->PostProcessSettings;
        Post.bOverride_AutoExposureMethod=true;
        Post.AutoExposureMethod=AEM_Manual;
        Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
        Post.AutoExposureApplyPhysicalCameraExposure=false;
        Post.bOverride_AutoExposureBias=true;
        Post.AutoExposureBias=-.2f;
        Post.bOverride_BloomIntensity=true;
        Post.BloomIntensity=.22f;
        if(!DetailedPreview) FrontierStudioCapture::ConfigureMobile(*Camera);
        const int W=DetailedPreview?1536:576+FrontierStudioCapture::Quality()*96;
        auto* Image=NewObject<UTextureRenderTarget2D>(Camera,NAME_None,RF_Transient);
        Image->RenderTargetFormat=RTF_RGBA8_SRGB;
        Image->TargetGamma=2.2f;
        Image->ClearColor=FLinearColor(.005f,.011f,.023f,1);
        Image->InitAutoFormat(W,W*3/4);
        Image->UpdateResourceImmediate(true);
        Camera->TextureTarget=Image;
        Camera->RegisterComponent();

        auto Light=[&](V P,FLinearColor Color,float Power,float Radius,bool bKey=false)
        {
            auto* Source=NewObject<UPointLightComponent>(Actor,NAME_None,RF_Transient);
            Source->SetupAttachment(Root);
            Source->SetRelativeLocation(P);
            Source->SetUseInverseSquaredFalloff(false);
            Source->SetLightColor(Color);
            Source->SetIntensity(Power);
            Source->SetAttenuationRadius(Radius);
            Source->SetCastShadows(bKey && DetailedPreview);
            Source->RegisterComponent();
            return Source;
        };
        Light(V(-96,-156,220),FLinearColor(1.f,.9f,.76f),5.5f,620.f,true);
        Light(V(210,-48,134),FLinearColor(.65f,.82f,1.f),3.7f,590.f);
        Light(V(-20,145,197),FLinearColor(.47f,.65f,.97f),6.2f,510.f);
        Beacon=Light(V(0,-3,79),Finish[Grade].Light,0,130.f);
        auto* Strips=UMaterialInstanceDynamic::Create(Signal,Actor);
        Strips->SetVectorParameterValue(TEXT("Color"),Finish[Grade].Light*2.8f);
        auto* Headlamp=UMaterialInstanceDynamic::Create(Signal,Actor);
        Headlamp->SetVectorParameterValue(TEXT("Color"),FLinearColor(3.4f,3.6f,3.7f));
        int32 Tris=0;
        auto Make=[&](auto Build)
        {
            auto* Part=NewObject<UProceduralMeshComponent>(Actor,NAME_None,RF_Transient);
            Part->SetupAttachment(Root);
            Part->SetVisibleInSceneCaptureOnly(true);
            Part->SetCastShadow(DetailedPreview);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            Part->SetMaterial(0,Enamel);
            Part->SetMaterial(1,Strips);
            Part->SetMaterial(2,Headlamp);
            FPart Kit;
            Build(Kit);
            Tris+=Kit.Install(*Part);
            Part->RegisterComponent();
            Camera->ShowOnlyComponent(Part);
            return Part;
        };
        Make([&](FPart& Part){Chassis(Part,Grade);});
        Cover=Make([&](FPart& Part){Lid(Part,Grade);});
        for(int I=0;I<2;++I) Locks[I]=Make([&](FPart& Part){CatchPlate(Part,Grade,I?1.:-1.);});
        UE_LOG(LogTemp,Display,TEXT("FRONTIER_CHEST rig tier=%d triangles=%d width=%d"),Grade,Tris,W);
    }

    UTextureRenderTarget2D* Present(float T)
    {
        Previous=T;
        if(Voice.IsValid() && FPlatformTime::Seconds()>=SoundEnd){Voice->Stop();Voice.Reset();}
        auto* Camera=Lens.Get();
        if(!Camera || !Cover.IsValid() || !Locks[0].IsValid() || !Locks[1].IsValid() || !Beacon.IsValid()) return nullptr;
        // Hold the final image without any further scene rendering.
        constexpr float End=FrontierRewards::RevealTime;
        if(Sample>=End || (T<End && Sample>=0 && !FrontierStudioCapture::Ready(T-Sample,FrontierStudioCapture::MotionInterval)))
            return Camera->TextureTarget;
        Sample=FMath::Min(T,End);
        using namespace FrontierCargo;
        const FTravel Pose(Sample);
        for(int I=0;I<2;++I)
        {
            const double Release=Pose.Dog[I];
            Locks[I]->SetRelativeLocation(V(0,-Release*3,-Release*Release*14));
        }
        const FQuat Rotation(X,FMath::DegreesToRadians(-double(Pose.Angle)));
        Cover->SetRelativeLocationAndRotation(Pin-Rotation.RotateVector(Pin),Rotation);
        Beacon->SetIntensity(22*Pose.Flash);
        const double Open=FrontierRewards::Ease((Sample-.72f)/.46f);
        const V Focus(0,0,30+35*Open);
        const V Eye=V(144-70*Pose.Orbit,-247-37*Open,162+60*Open);
        Camera->SetRelativeLocationAndRotation(Eye,(Focus-Eye).Rotation());
        Camera->FOVAngle=34.8f+8.2f*float(Open);
        FrontierStudioCapture::Submit(*Camera,true);
        return Camera->TextureTarget;
    }
};

void AFrontierHUD::DrawLinkedChest(AFrontierPilot& Pilot,float Seconds,int32 Grade,float Left,float Top,float Width)
{
    const int32 Tier=FMath::Clamp(Grade,0,FrontierCargo::Tiers-1);
    if(!RewardCase || Tier!=RewardCase->Grade || Seconds+.05f<RewardCase->Previous)
    {
        RewardCase=MakeShared<FFrontierCargo>();
        RewardCase->Init(*this,Tier);
        if(Seconds<FrontierRewards::RevealTime && Pilot.Preferences) RewardCase->Sound(*this,*Pilot.Preferences);
    }
    if(auto* Texture=RewardCase->Present(Seconds))
        DrawTexture(Texture,Left,Top,Width,Width*.75f,0,0,1,1,FLinearColor::White,BLEND_Opaque);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontierChestAnimationTest,"Frontier.Data.ChestAnimation",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EditorContext |
    EAutomationTestFlags::CommandletContext | EAutomationTestFlags::ProductFilter)
bool FFrontierChestAnimationTest::RunTest(const FString&)
{
    using namespace FrontierCargo;
    TArray<uint8> Bytes;
    TestTrue(TEXT("Bundled 2 s mono 48 kHz PCM"),ReadSound(Bytes));
    TestEqual(TEXT("Two mechanical latches"),FTravel(.55f).Dog[0],1.f);
    TestEqual(TEXT("Second latch at 720ms"),FTravel(.72f).Dog[1],1.f);
    TestTrue(TEXT("Full travel at the stop"),FTravel(1.36f).Angle>103.95f);
    TestEqual(TEXT("Settles before report"),FTravel(FrontierRewards::RevealTime).Angle,101.f);
    bool Valid=true;
    for(int I=0;I<210;++I)
    {
        const FTravel Travel(I*.01f);
        const FQuat Swing(X,FMath::DegreesToRadians(-double(Travel.Angle)));
        const V Offset=Pin-Swing.RotateVector(Pin);
        Valid&=(Travel.Angle<.001f || FMath::Min(Travel.Dog[0],Travel.Dog[1])>=.999f)
            && Travel.Angle<=104.001f && Travel.Angle>=0 && Travel.Flash>=0 && Travel.Flash<=1
            && (Swing.RotateVector(Pin+X*38)+Offset).Equals(Pin+X*38,1.e-5);
    }
    TestTrue(TEXT("No premature travel or broken hinge across the whole motion"),Valid);
    for(int Tier=0;Tier<Tiers;++Tier)
    {
        FPart Model;
        Chassis(Model,Tier);
        Lid(Model,Tier);
        CatchPlate(Model,Tier,1.);
        CatchPlate(Model,Tier,-1.);
        int32 Faces=0;
        bool Good=true;
        for(const auto& S:Model.Surface)
        {
            const int32 Count=S.Points.Num();
            Good&=Count>0 && S.Triangles.Num()%3==0 && S.Normals.Num()==Count &&
                S.Colors.Num()==Count && S.UV.Num()==Count && S.Tangents.Num()==Count;
            Faces+=S.Triangles.Num()/3;
            for(int32 I:S.Triangles) Good&=S.Points.IsValidIndex(I);
            if(!Good) break;
            for(int32 I=0;I<S.Triangles.Num();I+=3)
            {
                const int32 A=S.Triangles[I],B=S.Triangles[I+1],C=S.Triangles[I+2];
                const V Cross=V::CrossProduct(S.Points[C]-S.Points[A],S.Points[B]-S.Points[A]);
                Good&=V::DotProduct(Cross,S.Normals[A])>1.e-5 && S.Normals[A].IsNormalized();
            }
        }
        TestTrue(FString::Printf(TEXT("Tier %d valid metal, signal and headlamp geometry"),Tier),Good);
        TestTrue(FString::Printf(TEXT("Tier %d mobile triangle budget"),Tier),Faces>1000 && Faces<18000);
    }
    return true;
}
#endif
