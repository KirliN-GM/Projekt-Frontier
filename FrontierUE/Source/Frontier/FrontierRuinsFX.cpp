#include "FrontierRuinsFX.h"
#include "FrontierRuins.h"
#include "FrontierJetSurface.inl"
#include "GameFramework/Actor.h"
#include "Misc/App.h"

namespace FrontierRuinsFX
{
    constexpr int32 Tile=96;
    constexpr int32 Cards=18;
    using FrontierJet::Fade;
    using FrontierJet::Grain;

    // Bake once per live world. Neutral edge pixels keep bilinear filtering
    // from producing dark fringes around small bright particles.
    static FrontierJet::FSample Pixel(int32 Kind,double X,double V)
    {
        const double Y=V*2.-1.,R2=X*X+Y*Y;
        const double Rim=1.-Fade(.68,.982,R2);
        if(Kind==3)return {1,1,1,Rim*std::exp(-4.3*R2)};
        if(Kind==2)return {1,1,1,Rim*std::exp(-4.2*X*X-1.6*Y*Y)};
        const double Distort=Grain(3.2*X+1.,5.*V+9.);
        const double U=X+.13*Distort;
        const double F=.48*Grain(4.5*U,6.1*V)+.32*Grain(11.*U,9.3*V+1.)+
                       .16*Grain(23.*U+1.,21.*V)+.09*Grain(41.*U+7.,47.*V);
        if(Kind==0)return {1,1,1,Rim*Fade(-.21,.56,.47-R2*.67+.57*F)};
        const double Edge=(1.-Fade(.79,.992,std::abs(X)))*Fade(.015,.19,V)*(1.-Fade(.86,.99,V));
        const double Width=.071+.615*V;
        const double Heat=1.-std::abs(U+.17*F)/Width+.45*F;
        const double T=Fade(.03,.93,Heat+.51*(V-.67));
        return {1.,.049+.834*T*T,.007+.402*T*T*T*T,Edge*Fade(-.19,.67,Heat)};
    }
    // Widget3DPassThrough has no vertex-color input. Tint the mission tiles
    // once to keep a single draw. The base uses its own material tints.
    static UTexture2D* Bake(bool bMission)
    {
        static TWeakObjectPtr<UTexture2D> Atlases[2];
        auto& Cache=Atlases[bMission?1:0];
        if(Cache.IsValid())return Cache.Get();
        if(!FApp::CanEverRender())return nullptr;
        TArray64<uint8> Bytes;
        Bytes.SetNumUninitialized(4*Tile*Tile*4);
        for(int32 Row=0;Row<4*Tile;++Row)
            for(int32 Col=0;Col<Tile;++Col)
            {
                const int32 Layer=Row/Tile;
                auto P=Pixel(Layer,Col*2./(Tile-1)-1.,double(Row%Tile)/(Tile-1));
                if(bMission)
                {
                    if(Layer==0)P={.029,.042,.062,P.A*.59};
                    if(Layer==2)P={1.,.352,.058,P.A};
                    if(Layer==3)P={1.,.119,.011,P.A*.32};
                }
                auto* Out=Bytes.GetData()+4*(Row*Tile+Col);
                Out[0]=uint8(P.B*255.+.5);Out[1]=uint8(P.G*255.+.5);
                Out[2]=uint8(P.R*255.+.5);Out[3]=uint8(P.A*255.+.5);
            }
        auto* Texture=UTexture2D::CreateTransient(Tile,Tile*4,PF_B8G8R8A8,NAME_None,Bytes);
        if(Texture)
        {
            Texture->SRGB=false;
            Texture->Filter=TF_Bilinear;
            Texture->AddressX=TA_Clamp;
            Texture->AddressY=TA_Clamp;
            Texture->UpdateResource();
            Cache=Texture;
        }
        return Texture;
    }
    UTexture2D* Atlas(){return Bake(false);}
}

void FFrontierRuinFire::Create(AActor& Site,int32 Level)
{
    using namespace FrontierRuinsFX;
    if(!FApp::CanEverRender())return;
    bOpen=Level==2||Level==4||Level==5||Level==6||Level==9||Level==11||Level==14||Level==15||Level==17;
    for(const auto& Entry:FrontierRuins::Sites)
    {
        if(Entry.level!=Level||Entry.kind!=FrontierRuins::Type::Rover)continue;
        const auto At=Entry.Engine();
        Sources.Emplace(100.*At.x,100.*At.y,100.*At.z);
    }
    if(Sources.IsEmpty())return;
    auto* Skin=FrontierJetSurface::PlumeMaterial(&Site,Bake(true));
    if(!Skin)return;
    Skin->SetVectorParameterValue(TEXT("TintColorAndOpacity"),FLinearColor(2.81f,1.66f,1.08f,1.f));
    auto* Draw=NewObject<UProceduralMeshComponent>(&Site,NAME_None,RF_Transient);
    Draw->SetupAttachment(Site.GetRootComponent());
    Draw->SetCanEverAffectNavigation(false);
    Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Draw->SetGenerateOverlapEvents(false);
    Draw->SetCastShadow(false);
    Draw->SetVisibility(false);
    Draw->SetMaterial(0,Skin);
    TArray<int32> Faces;
    for(int32 I=0;I<Cards;++I)
        for(int32 K:{0,2,1,1,2,3})Faces.Add(I*4+K);
    Points.Init(Sources[0],Cards*4);
    UV.Init(FVector2D::ZeroVector,Cards*4);
    Draw->CreateMeshSection(0,Points,Faces,{},UV,{},{},false);
    Draw->RegisterComponent();
    Mesh=Draw;
}

// Exactly one depth-tested batch near the camera. The baker spaces wrecks
// farther apart than two visibility radii, so none can pop through a closer one.
void FFrontierRuinFire::Update(const FVector& Eye,float Seconds,int32 Quality)
{
    using namespace FrontierRuinsFX;
    using FrontierJet::Pulse;
    auto* Draw=Mesh.Get();
    if(!Draw)return;
    Time+=Seconds;
    if(Time<Next)return;
    Next=Time+(Quality>1?1./24.:1./16.);
    double Distance=1.e20;
    FVector At=FVector::ZeroVector;
    for(const FVector& P:Sources)
    {
        const double D=(P-Eye).SizeSquared();
        if(D<Distance){Distance=D;At=P;}
    }
    const double Alpha=1.-Fade(3600.*3600.,5500.*5500.,Distance);
    if(Alpha<.002)
    {
        if(Draw->IsVisible())Draw->SetVisibility(false);
        return;
    }
    const FVector Up=FVector::UpVector,View=(Eye-At).GetSafeNormal();
    FVector Right=View^Up;
    if(!Right.Normalize())Right=FVector::RightVector;
    const FVector Lift=(Right^View).GetSafeNormal();
    const double T=Time+At.X*.0004;
    const FVector Drift=bOpen?FVector(74,38,0):FVector(17,11,0);
    int32 Index=0;
    auto Card=[&](int32 TileIndex,FVector Center,FVector HalfX,FVector HalfY,double Size)
    {
        HalfX*=Size*Alpha;
        HalfY*=Size*Alpha;
        for(int32 J=0;J<4;++J)
        {
            const bool R=(J&1)!=0,B=(J&2)!=0;
            Points[Index]=Center+(R?HalfX:-HalfX)+(B?-HalfY:HalfY);
            UV[Index]=FVector2D(R?.995:.005,(TileIndex+(B?.995:.005))*.25);
            ++Index;
        }
    };
    // Place smoke before luminous elements. Dissolve puffs at both ends of
    // their lifespan. Shorten both ascent and drift beneath deck ceilings.
    for(int32 I=0;I<5;++I)
    {
        const double P=FMath::Frac(T*.358+(4-I)*.2);
        const double Size=(bOpen?48.:34.)+P*(bOpen?84.:58.);
        const double Angle=.45*Pulse(.64*T,unsigned(I+47));
        const FVector A=Right*std::cos(Angle)+Lift*std::sin(Angle);
        const FVector B=Lift*std::cos(Angle)-Right*std::sin(Angle);
        const FVector O=At+Up*(58.+P*(bOpen?340.:142.))+Drift*(P*P)+Right*(24.*Pulse(.78*T,unsigned(I)));
        Card(0,O,A*Size,B*Size,Fade(0.,.22,P)*(1.-Fade(.58,1.,P)));
    }
    const double Heat=1.+.21*Pulse(T*7.,91);
    Card(3,At+Up*17.,Right*(134.*Heat),Lift*(112.*Heat),1.);
    for(int32 I=0;I<5;++I)
    {
        const double Peak=(I==2?88.:52.)*(1.+.34*Pulse(5.1*T,unsigned(I+66)));
        const double W=(I==2?58.:41.)*(1.+.31*Pulse(6.7*T,unsigned(I+14)));
        const FVector Bend=Right*(10.*Pulse(4.7*T,unsigned(I+2)))+Drift*.091;
        const FVector Tip=Up*Peak+Lift*(.21*Peak)+Bend;
        const FVector Root=At+Right*((I-2)*18.)+View*(I*3.)-Up*10.;
        Card(1,Root+Tip*Alpha,Right*(I%2?W:-W),Tip,1.);
    }
    for(int32 I=0;I<7;++I)
    {
        const double P=FMath::Frac(T*(.69+.043*I)+.327*I);
        const FVector Spark=At+Right*((I-3)*14.+28.*Pulse(2.6*T,unsigned(I+83)))+Up*(31.+P*167.)+Drift*(P*P*.43);
        Card(2,Spark,Right*1.68,Up*(3.+P*4.)+Drift*(P*.035),Fade(0.,.15,P)*(1.-Fade(.6,1.,P)));
    }
    check(Index==Cards*4);
    Draw->UpdateMeshSection(0,Points,{},UV,{},{});
    if(!Draw->IsVisible())Draw->SetVisibility(true);
}
