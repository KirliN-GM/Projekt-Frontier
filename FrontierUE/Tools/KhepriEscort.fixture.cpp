// Build using CheckKhepriEscort.py. The generated includes contain unmodified
// production functions and route data. Minimal doubles below only stand in
// for engine math, arrays, pilot observations, cues and scripted NPC state.
// This does not run UE physics, game rendering or networking.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <vector>

using int32 = int;
constexpr int INDEX_NONE = -1;
#define TEXT(x) x
#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr,"Escort check failed at line %d: %s\n",__LINE__,#condition); \
    std::exit(1); } } while(false)

struct FVector2D {
    double X,Y;
    static const FVector2D ZeroVector;
    FVector2D operator+(FVector2D r) const { return {X+r.X,Y+r.Y}; }
    FVector2D operator-(FVector2D r) const { return {X-r.X,Y-r.Y}; }
    FVector2D operator*(double k) const { return {X*k,Y*k}; }
};
const FVector2D FVector2D::ZeroVector{0,0};

struct FVector {
    double X,Y,Z;
    static const FVector UpVector;
    FVector(double x=0,double y=0,double z=0):X(x),Y(y),Z(z){}
    FVector operator+(FVector r) const { return {X+r.X,Y+r.Y,Z+r.Z}; }
    FVector operator-(FVector r) const { return {X-r.X,Y-r.Y,Z-r.Z}; }
    FVector operator*(double k) const { return {X*k,Y*k,Z*k}; }
    static double DotProduct(FVector a,FVector b) { return a.X*b.X+a.Y*b.Y+a.Z*b.Z; }
    static FVector CrossProduct(FVector a,FVector b) {
        return {a.Y*b.Z-a.Z*b.Y,a.Z*b.X-a.X*b.Z,a.X*b.Y-a.Y*b.X};
    }
    double Size() const { return std::sqrt(DotProduct(*this,*this)); }
    FVector GetSafeNormal() const { return Size()>1.e-8 ? *this*(1./Size()) : FVector(); }
};
const FVector FVector::UpVector(0,0,1);

namespace FMath {
    template<class T> T Min(T a,T b){return std::min(a,b);}
    template<class T> T Max(T a,T b){return std::max(a,b);}
    template<class T> T Clamp(T x,T a,T b){return std::clamp(x,a,b);}
    template<class T> T Lerp(T a,T b,double t){return a+(b-a)*t;}
    inline int FloorToInt(double v){return static_cast<int>(std::floor(v));}
    inline double Abs(double v){return std::abs(v);}
    inline float Sqrt(float v){return std::sqrt(v);}
    inline double SmoothStep(double a,double b,double x){
        const double t=Clamp((x-a)/(b-a),0.,1.);
        return t*t*(3.-2.*t);
    }
    inline float FInterpConstantTo(float a,float b,float dt,float speed){
        const float gap=b-a;
        return gap*gap<1.e-8f ? b : a+Clamp(gap,-dt*speed,dt*speed);
    }
}

template<class T> struct Array : std::vector<T> {
    using std::vector<T>::vector;
    int32 Num() const {return static_cast<int32>(this->size());}
    bool IsEmpty() const {return this->empty();}
    bool IsValidIndex(int i) const {return i>=0 && i<Num();}
    void Init(const T& value,int n){this->assign(n,value);}
};

namespace FrontierColony {
    struct FSurvey {Array<FVector2D> Centre;};
    const FSurvey* Survey(int map) {
        static const FSurvey khepri{{
            #include "Stations.inl"
        }};
        CHECK(map==2);
        return &khepri;
    }
}
struct FFrontierColony {
    #include "ColonyRoute.inl"
};
struct AFrontierPilot {
    struct State {
        struct Repair {
            bool online=false;
            bool Solved(int id) const {CHECK(id==101); return online;}
        } Patrol;
    } data;
    State* Shared=&data;
    FVector feet;
    int cues=0;
    FVector Feet() const {return feet;}
    void PlayCue(const char* label){CHECK(std::strcmp(label,"Uplink")==0); ++cues;}
};
struct FFrontierField {
    #include "EscortMembers.inl"
    struct Agent {float HP=1; FVector Feet;};
    Array<Agent> Agents;
    Array<FVector> Optional;
    int spawns=0;
    void SpawnAmbush(AFrontierPilot&) {
        // Script only two live targets. This bypasses UE floor traces and AI.
        CHECK(spawns++==0);
        Ambush=Agents.Num();
        Agents.push_back({1,{111,0,0}});
        Agents.push_back({1,{222,0,0}});
    }
    void Start();
    void RefreshEscortTarget();
    void Escort(AFrontierPilot&,float);
    void Step(AFrontierPilot& p,float Seconds) {
        #include "EscortDt.inl"
        if(Optional.IsValidIndex(Progress)) Escort(p,Dt);
    }
};

#include "EscortFunctions.inl"
void FFrontierField::Start() {
    #include "EscortStart.inl"
}

#include "FreighterChecks.inl"
using FrontierArena::Road;
static bool Same(FVector a,FVector b){return (a-b).Size()<1.e-6;}

static double ReferenceLength(){
    CHECK(Same(Road(47),{4700,-530,520}));
    CHECK(Same(Road(64),{6400,420,504}));
    CHECK(Same(Road(79),{7900,420,37}));
    CHECK(Same(Road(107),{10700,-400,5}));
    double length=0;
    FVector previous=Road(47);
    for (int i=1;i<=60000;++i) {
        const auto next=Road(47.+i*.001);
        CHECK(next.X>previous.X);
        CHECK(next.Y>=-530.001 && next.Y<=420.001);
        CHECK(next.Z<=previous.Z+.00001 && next.Z>=5.);
        length+=(next-previous).Size()*.01;
        previous=next;
    }
    CHECK(std::abs(length-65.901136)<.001);
    return length;
}

static void CheckPlayerGates() {
    // At 70 m, the driver has more room to follow over the slope than at spawn.
    for(const int depth : {47,61,70,81,82,96}){
        const double radius = depth>=61 && depth<82 ? 1500. : 900.;
        for(const double margin : {-1.,1.}){
            FFrontierField f; f.Start();
            f.Depth=float(depth);
            f.Progress=depth<58?0:depth<82?2:4;
            AFrontierPilot p;
            p.feet=Road(depth)-FVector(radius+margin,0,0);
            f.Step(p,.05f);
            CHECK(!f.Waiting && (f.Depth>depth)==(margin<0));
        }
    }
    // At 99 metres the truck points along +X on the flat. Probe both
    // inclusive and exclusive ends of the player's keep-clear zone in cm.
    struct Probe {double x,y; bool waits;};
    constexpr Probe cases[]={
        {-86,0,false}, {-85,0,true}, {299,0,true}, {300,0,false},
        {0,144,true}, {0,145,false}, {0,-144,true}, {0,-145,false}
    };
    for (auto c : cases){
        FFrontierField f; f.Start();
        f.Depth=99; f.Progress=4;
        AFrontierPilot p;
        p.feet=Road(99)+FVector(c.x,c.y,-5);
        f.Step(p,.05f);
        CHECK(f.Waiting==c.waits && (f.Depth==99)==c.waits);
    }
}

static int Run(int fps,bool interruptions,double reference) {
    #include "EscortLimits.inl"
    static_assert(std::size(Min)==6 && std::size(Max)==6);
    const float steps[]={.014f,.04f,.12f,.01f,.03f,.027f,.009f,.023f};
    FFrontierField f; f.Start();
    AFrontierPilot p;
    CHECK(f.Optional.Num()==5 && f.Progress==0 && Same(f.Optional[0],Road(47)));
    int ticks=0,repair=0,ambush=0,front=0,distant=0;
    double length=0,time=0;
    float peak=0;
    while(!f.SideDone()){
        const int before=f.Progress;
        const float x=f.Depth;
        const FVector pos=Road(x);
        const float dt=fps ? 1.f/fps : steps[ticks%std::size(steps)];
        p.feet=Road(x-3.)-FVector(0,0,5);
        const bool block=interruptions && x>=51 && front<12;
        const bool leave=interruptions && x>=68 && distant<12;
        if(block){p.feet=pos+FVector(100,0,0); ++front;}
        if(leave){p.feet=pos+FVector(0,2000,0); ++distant;}
        if(before==1){
            CHECK(x==58 && f.ConvoySpeed==0);
            p.data.Patrol.online=(++repair==9);
        }
        if(before==3){
            CHECK(x==82 && f.spawns==1 && f.ConvoySpeed==0);
            ++ambush;
            if(ambush==5) f.Agents[interruptions ? 1 : 0].HP=0;
            if(ambush==10) f.Agents[interruptions ? 0 : 1].HP=0;
        }
        f.Step(p,dt);
        CheckFreight::CheckStops(f.Depth,x);
        ++ticks;
        CHECK(ticks<20000);
        CHECK(f.Progress==before || f.Progress==before+1);
        CHECK(f.Progress<=5 && p.cues==f.Progress);
        CHECK(f.Depth>=x && f.Depth>=Min[f.Progress] && f.Depth<=Max[f.Progress]);
        CHECK(f.Waiting==block);
        CHECK(f.ConvoySpeed>=0 && f.ConvoySpeed<=6.75f);
        if(block || leave || before==1 || before==3) {
            CHECK(f.Depth==x && f.ConvoySpeed==0);
            if(block || leave || (before==1 && repair<9) || (before==3 && ambush<10))
                CHECK(f.Progress==before);
        } else {
            CHECK(f.Depth>x);
            time+=std::min(dt,.1f);
        }
        if(f.Progress!=before) CHECK(f.ConvoySpeed==0 && f.Depth==Max[before]);
        if(f.Progress==3){
            const int live=(ambush>=5 && !interruptions) ? 1 : 0;
            CHECK(Same(f.Optional[3],f.Agents[live].Feet));
        } else if(!f.SideDone()) {
            CHECK(Same(f.Optional[f.Progress],Road(f.Depth)));
        }
        length+=(Road(f.Depth)-pos).Size()*.01;
        peak=std::max(peak,f.ConvoySpeed);
    }
    CHECK(f.Depth==107 && f.Progress==5 && p.cues==5 && f.spawns==1);
    CHECK(ambush==10 && repair==9 && peak==6.75f);
    CHECK(front==(interruptions?12:0) && distant==front);
    CHECK(std::abs(reference-length)<.01);
    std::printf("fps=%3d held_ticks=%2d updates=%4d path=%.5fm moving=%.3fs goals=%d/5\n",
                fps,front+distant,ticks,length,time,f.Progress);
    return ticks;
}

int main(int argc,char** argv){
    CheckFreight::Survey(argc==2 && std::strcmp(argv[1],"--ground")==0);
    const double reference=ReferenceLength();
    CheckPlayerGates();
    int total=0,runs=0;
    for(int fps : {10,15,24,30,45,60,90,120,144,240,0}) {
        for(bool interruptions : {false,true}){
            total+=Run(fps,interruptions,reference);
            ++runs;
        }
    }
    std::printf("PASS: %d scripted escort runs, %d updates, 12 reach and 8 clearance checks, route=%.6fm. fps=0 is jitter.\n",
                runs,total,reference);
    return 0;
}
