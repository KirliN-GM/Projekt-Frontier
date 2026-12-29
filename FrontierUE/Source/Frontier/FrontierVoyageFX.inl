// One local, additive batch for the nearest installation. All positions are in metres.
// No collision, replicated state, particle emitters or individual dynamic lights.
struct FSignalField
{
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    int32 Level=0;
    double Previous=-1.;
    TArray<FVector> Locations;
    TArray<FColor> Colors;
    FProcMeshSection S;
    void Create(AActor& Site,int32 Id)
    {
        if(!FrontierMissions::Voyage(Id) || !FApp::CanEverRender()) return;
        auto* Ion=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Frontier/Surfaces/M_VoyageIon.M_VoyageIon"));
        if(!Ion)return;
        auto* Component=NewObject<UProceduralMeshComponent>(&Site,NAME_None,RF_Transient);
        Component->SetupAttachment(Site.GetRootComponent());
        Component->SetCastShadow(false);
        Component->SetGenerateOverlapEvents(false);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCanEverAffectNavigation(false);
        Component->SetMaterial(0,Ion);
        Component->RegisterComponent();
        Mesh=Component;
        Level=Id;
    }
    void Update(const FVector& Focus,double Clock)
    {
        auto* C=Mesh.Get();
        if(!C || (Clock>=Previous && Clock-Previous<1./24.))return;
        Previous=Clock;
        const int32 Index=FMath::Clamp(FMath::RoundToInt((Focus.X-2600.)/15000.),0,3);
        const double Origin=150.*Index;
        const bool Show=FMath::Abs(Focus.X-(Origin+26.)*100.)<5800.;
        if(Show!=C->IsVisible())C->SetVisibility(Show);
        if(!Show)return;
        const FVector X(1,0,0),Y(0,1,0),Z(0,0,1);
        const FColor Plasma(44,162,255),Gold(255,96,12),Sea(8,237,149),Ice(176,243,255);
        const double T=Clock+.971*Index;
        const int32 OldCount=S.ProcVertexBuffer.Num();
        S.ProcVertexBuffer.Reset();
        S.ProcIndexBuffer.Reset();
        S.SectionLocalBox.Init();
        S.ProcVertexBuffer.Reserve(1900);
        S.ProcIndexBuffer.Reserve(4200);
        auto Vertex=[&](FVector P,FColor Hue,double A)
        {
            FProcMeshVertex& V=S.ProcVertexBuffer.AddDefaulted_GetRef();
            V.Position=P*100.;
            V.Color=Hue;
            V.Color.A=uint8(255.*FMath::Clamp(A,0.,1.));
            V.Normal=Z;
            S.SectionLocalBox+=V.Position;
        };
        auto Strip=[&](FVector P,FVector Q,FVector Axis,FColor Hue,double A,double B)
        {
            const uint32 I=uint32(S.ProcVertexBuffer.Num());
            Vertex(P,Hue,A);Vertex(Q,Hue,A);Vertex(Q+Axis,Hue,B);Vertex(P+Axis,Hue,B);
            S.ProcIndexBuffer.Append({I,I+1,I+2,I,I+2,I+3});
        };
        auto Line=[&](FVector P,FVector Q,double Width,FColor Col,double Strength)
        {
            const FVector Side=((Q-P)^Z).GetSafeNormal(1.e-6,Y);
            for(double Sign:{-1.,1.})
                Strip(P,Q,Side*(Sign*Width),Col,Strength,0.);
        };
        auto Ray=[](double A){return FVector(FMath::Cos(A),FMath::Sin(A),0);};
        auto Halo=[&](FVector P,FColor Hue,double R,double A,FVector U,FVector V)
        {
            const uint32 I=uint32(S.ProcVertexBuffer.Num());
            Vertex(P,Hue,A);
            for(int32 J=0;J<=16;++J)
            {
                const double Phi=UE_TWO_PI*J/16.;
                Vertex(P+(U*FMath::Cos(Phi)+V*FMath::Sin(Phi))*R,Hue,0.);
                if(J)S.ProcIndexBuffer.Append({I,I+J,I+J+1});
            }
        };
        auto Lamp=[&](FVector P,FColor Hue,double R,double A)
        {
            Halo(P,Hue,R,A,X,Y);Halo(P,Hue,R,A,Y,Z);Halo(P,Hue,R,A,X,Z);
        };
        auto Ring=[&](FVector P,double R,double Angle,double Sweep,FColor Hue,double A)
        {
            const int32 N=FMath::CeilToInt(7.*Sweep);
            for(int32 J=0;J<N;++J)
                Line(P+Ray(Angle+J*Sweep/N)*R,P+Ray(Angle+(J+1)*Sweep/N)*R,.043,Hue,A);
        };
        switch(Level)
        {
        case 17:
            for(int32 J=0;J<2;++J)
            {
                const FVector P(31.+J*8,11.,6.85);
                const double Phase=2.2*T+J*UE_PI;
                const double Flash=FMath::Pow(.5+.5*FMath::Cos(Phase),8.);
                Lamp(P,Gold,.52+Flash*.6,.22+Flash*.63);
                for(double Sign:{-1.,1.})
                {
                    const FVector Q=P+Sign*Ray(Phase)*3.25;
                    Strip(P,Q,Ray(Phase+UE_HALF_PI)*.36,Gold,.064,0);
                    Line(P,Q,.053,Gold,.12);
                }
                Halo(P-Z*.08,Gold,2.1,.135+.09*Flash,X,Y);
            }
            break;
        case 18:
        {
            const FVector Centre(24,-11,1.19);
            Halo(Centre,Sea,1.75,.125,X,Y);
            for(int32 J=0;J<6;++J)
            {
                const double R=.22+.117*J+.032*FMath::Sin(T*2.-J);
                const FVector P=Centre+Z*(.48-J*.073)+Ray(.86*J)*.046;
                Ring(P,R,T*.28+J*.42,5.63,J%3?Sea:Ice,.24);
            }
            Line(Centre,Centre+Ray(T)*1.05,.061,Sea,.92);
            Lamp(Centre+Z*.57,Sea,.46,.26);
            break;
        }
        case 19:
        {
            const FVector Hub(26.,0.,.29);
            Halo(Hub,Plasma,4.35,.23,X,Y);
            Lamp(Hub,Ice,1.1,.61);
            Ring(Hub,1.17,2.1*T,5.42,Plasma,.76);
            for(double DX:{-5.8,5.8})for(double DY:{-7.5,7.5})
            {
                const FVector Tip=Hub+FVector(DX,DY,3.54);
                const FVector Axis=FVector(DY,-DX,0).GetSafeNormal();
                FVector P=Tip;
                const double B=DX+DY*.52,Power=.56+.32*FMath::Sin(B+T*17.);
                Lamp(Tip,Plasma,.74,Power);
                for(int32 J=1;J<=23;++J)
                {
                    const double F=J/23., Envelope=FMath::Sin(UE_PI*F);
                    const double K=T*21.-J*2.17+B;
                    const FVector Q=FMath::Lerp(Tip,Hub,F)+Envelope*(Axis*(.2*FMath::Sin(K)+.125*FMath::Cos(K*1.76))+
                        Z*(.38+.17*FMath::Cos(K*2.53)));
                    Line(P,Q,.21,Plasma,.105+.12*Power);
                    Line(P,Q,.048,Ice,.46+.48*Power);
                    if(J%7==3) Line(P,Q+Axis*FMath::Cos(K)*.52-Z*.38,.027,Plasma,Power*.7);
                    P=Q;
                }
            }
            break;
        }
        case 20:
        {
            const double Height=2.31+.46*FMath::Sin(T*2.2);
            const FVector P(26,0,Height);
            Halo(P,Sea,2.,.09,X,Y);
            Strip(P-Y*1.58,P+Y*1.58,-Z*.67,Sea,.28,0.);
            Line(P-Y*1.58,P+Y*1.58,.054,Sea,.83);
            Ring(P,1.3,-T,4.8,Sea,.53);
            for(int32 J=0;J<3;++J)
            {
                const double U=.5+.5*FMath::Cos(T*2.+J*2.);
                Line(P+X*(J*.14-.14)-Y*.91,P+X*(J*.14-.14)+Y*.91,.014,Ice,U*.37);
            }
            break;
        }
        case 21:
            for(int32 J=0;J<5;++J)
            {
                const FVector P(J==4?42.:(J<2?20.:32.),J==4?0.:(J%2?7.:-7.),J==4?2.2:1.9);
                const double A=T*1.67-J*.69, Pulse=.5+.5*FMath::Cos(A);
                Halo(P-Z*(P.Z-.08),Plasma,3.2,.11+.09*Pulse,X,Y);
                Lamp(P,Sea,.53+.37*Pulse,.31);
                Ring(P+Z*(Pulse*.52),.89,A,4.19,Plasma,.42);
                for(int32 K=0;K<5;++K)
                {
                    const double F=FMath::Frac(Clock*.45+K*.2);
                    const FVector Q=P+Ray(A+K*2.4)*(.37+.14*F)+Z*(1.72*F-.31);
                    Lamp(Q,Ice,.074,.47*FMath::Sin(F*UE_PI));
                }
            }
            break;
        }
        C->SetRelativeLocation(FVector(Origin*100.,0.,0.));
        // Each installation has a fixed index order. Keep the scene proxy and GPU buffers alive.
        if(OldCount!=S.ProcVertexBuffer.Num())C->SetProcMeshSection(0,S);
        else
        {
            Locations.Reset(OldCount);Colors.Reset(OldCount);
            for (const FProcMeshVertex& V:S.ProcVertexBuffer)
            {
                Locations.Add(V.Position);
                Colors.Add(V.Color);
            }
            C->UpdateMeshSection(0,Locations,{},{},Colors,{});
        }
    }
};
