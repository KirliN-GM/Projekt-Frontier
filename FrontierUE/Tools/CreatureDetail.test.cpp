// c++ -std=c++17 -O2 Tools/CreatureDetail.test.cpp -o detail
// ./detail Content/FrontierData/Fauna/Field.bin Content/FrontierData/Fauna
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "../Source/Frontier/FrontierCreatureDetail.h"
#include <algorithm>
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <utility>
using namespace FrontierCreatureDetail;

template<class T> T Read(std::ifstream& In)
{
    T V{};
    In.read(reinterpret_cast<char*>(&V),sizeof V);
    assert(In);
    return V;
}
static_assert(sizeof(FPoint)==12);
struct FBone
{
    FPoint T,Q;
    float W;
    FPoint Scale;
    FPoint Transform(FPoint P) const
    {
        P={P.X*Scale.X,P.Y*Scale.Y,P.Z*Scale.Z};
        return P+Q.Cross(Q.Cross(P)+P*W)*2.f+T;
    }
};
static_assert(sizeof(FBone)==40);

struct FRig
{
    std::vector<FPoint> Points;
    std::vector<FTriangle> Root;
    int Bones=0;
    explicit FRig(std::ifstream& In,bool Close)
    {
        const int V=Read<int>(In),N=Read<int>(In);
        Bones=Read<int>(In);
        assert(V>0&&V<360001&&N>0&&N%3==0&&Bones>0&&Bones<=32);
        std::vector<bool> Rooted;
        for(int I=0;I<V;++I)
        {
            Points.push_back(Read<FPoint>(In));
            Rooted.push_back(!(Read<std::uint32_t>(In)>>24));
            (void)Read<std::uint32_t>(In);
        }
        auto Next=[&](){return Close?Read<int>(In):int(Read<std::uint16_t>(In));};
        for(int I=0;I<N;I+=3)
        {
            int A=Next(),B=Next(),C=Next();
            if(Rooted.at(A)&&Rooted.at(B)&&Rooted.at(C))Root.push_back({A,B,C});
        }
    }

    // A ray must pass through a closed part of the root between the buried
    // hinge/base and its exposed shell, in the coordinates used by the game.
    bool Anchored(FPoint Base,FPoint Direction) const
    {
        for(const auto& Face:Root)
        {
            const FPoint P=Points[Face.A],U=Points[Face.B]-P,V=Points[Face.C]-P;
            const FPoint H=Direction.Cross(V),W=Base-P,J=W.Cross(U);
            const float Det=U.Dot(H);
            if(Det>=-1.e-6f)continue;
            const float A=W.Dot(H)/Det,B=Direction.Dot(J)/Det,T=V.Dot(J)/Det;
            if(A>=0 && B>=0 && A+B<=1 && T>0 && T<1)return true;
        }
        return false;
    }
};

int main(int argc,char** argv)
{
    std::ifstream In;
    if(argc>1)
    {
        In.open(argv[1],std::ios::binary);
        assert(Read<int>(In)==0x31465243&&Read<int>(In)==48);
    }
    int Organic=0,Triangles=0,Hinges=0,Anchors=0,Vertices=0,Poses=0;
    for(int Id=0;Id<48;++Id)
    {
        const FShape Shape(Id);
        Organic+=int(Shape.Organic);
        Triangles+=int(Shape.Faces.size());
        Vertices+=int(Shape.Corners.size());
        assert(Shape.Faces.size()>3000&&Shape.Faces.size()<12000);
        const auto& Joints=Shape.Joints;
        std::map<std::pair<int,int>,int> Edges;
        double Volume=0;
        for(const auto& F:Shape.Faces)
        {
            const auto& A=Shape.Corners.at(F.A);
            const auto& B=Shape.Corners.at(F.B);
            const auto& C=Shape.Corners.at(F.C);
            const FPoint Normal=(B.Position-A.Position).Cross(C.Position-A.Position);
            assert(Normal.Dot(Normal)>1.e-10f);
            Volume+=Normal.Dot(A.Position)/6.;
            ++Edges[{F.A,F.B}];++Edges[{F.B,F.C}];++Edges[{F.C,F.A}];
        }
        for(const auto& E:Edges)
            assert(E.second==1&&Edges.at({E.first.second,E.first.first})==1);
        assert(Volume>0 && !Joints.empty());
        const int Count=int(Joints.size());
        for(int I=0;I<Count;++I)
        {
            const auto& Joint=Joints[I];
            const int End=I+1<Count?Joints[I+1].First:int(Shape.Corners.size());
            assert(End>Joint.First);
            const auto Rest=Motion(Joint,Id,{0,0,0,0,0,0,0});
            const auto Warn=Motion(Joint,Id,{0,0,0,1,0,0,0});
            float Delta=0;
            for(int K=Joint.First;K<End;++K)
            {
                const auto& V=Shape.Corners.at(K);
                assert(std::abs(V.Normal.Dot(V.Normal)-1)<1.e-4f);
                const auto D=Warn.Pose(V.Position)-Rest.Pose(V.Position);
                Delta=std::max(Delta,D.Dot(D));
            }
            if(Joint.Type!=EDrive::Fixed)
            {
                assert(Delta>.25f);
                ++Hinges;
            }
            else assert(Delta<1.e-7f);
            for(int Frame=0;Frame<=120;++Frame)
            {
                const float Time=Frame*.016f;
                const auto M=Motion(Joint,Id,{Time-Coast(Time),0,0,0,0,0,std::min(1.f,Time/.54f)});
                assert(M.Glow>=0&&M.Glow<=1);
                if(Time>=.54f)
                {
                    const auto Final=Motion(Joint,Id,{.27f,0,0,0,0,0,1});
                    assert(M.Glow==0&&std::abs(M.C-Final.C)<1.e-5f&&std::abs(M.S-Final.S)<1.e-5f);
                }
            }
        }
        if(argc==1)continue;
        auto CheckMounts=[&](const FRig& Rig)
        {
            for(const auto& Joint:Joints)
            {
                if(Joint.Type==EDrive::Fan)continue;
                if(Joint.Type==EDrive::Rib)
                {
                    const auto Last=Shape.Corners.at(Joint.First+12*14).Position;
                    assert(Rig.Anchored(Joint.Pivot,Last-Joint.Pivot));
                }
                else
                {
                    const float R=Housing(Id).Y*.38f;
                    assert(Rig.Anchored(Joint.Pivot-Joint.Axis*(1.47f*R),Joint.Axis*(2.08f*R)));
                }
                ++Anchors;
            }
        };
        const FRig Field(In,false);
        CheckMounts(Field);
        if(argc>2)
        {
            std::ifstream High(std::string(argv[2])+"/"+(Id<10?"0":"")+std::to_string(Id)+".bin",std::ios::binary);
            const FRig Near(High,true);
            assert(Near.Bones==Field.Bones);
            CheckMounts(Near);
        }
        for(int Pose=0;Pose<51;++Pose)
        {
            ++Poses;
            const FBone Root=Read<FBone>(In);
            In.seekg((Field.Bones-1)*40,std::ios::cur);
            for(int J=0;J<Count;++J)
            {
                const auto& Joint=Joints[J];
                const int End=J+1<Count?Joints[J+1].First:int(Shape.Corners.size());
                const auto M=Motion(Joint,Id,{Pose/12.f,float(Pose%24),float(Pose>=24&&Pose<48),
                    float(Pose==48),float(Pose==49),0,float(Pose==50)});
                assert(M.Glow>=0&&M.Glow<=1);
                for(int I=Joint.First;I<End;++I)
                {
                    const auto& P=Shape.Corners[I];
                    const auto N=M.Rotate(P.Normal),V=Root.Transform(M.Pose(P.Position));
                    assert(std::abs(N.Dot(N)-1)<1.e-4f && V.Dot(V)<100000.f);
                    if(Pose<50) assert(V.Z>0);
                }
            }
        }
    }
    if(argc>1) assert(In.peek()==std::char_traits<char>::eof());
    assert(Organic==27);
    std::cout<<"PASS 48 rigs, "<<Organic<<" organic, "<<48-Organic<<" mechanical, "
        <<Hinges<<" moving joints, "<<Vertices<<" vertices, "<<Triangles<<" new triangles, "
        <<Anchors<<" root contacts, "<<Poses<<" posed frames.\n";
}
