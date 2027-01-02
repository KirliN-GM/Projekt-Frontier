#pragma once
#include "FrontierArsenal.h"
#include <vector>
#include <string>
#include <cmath>
#include <algorithm>
#include <utility>

// Artist units in cm. Right-handed, looking down +X, Z up. CCW outside.
// The inspection table, the rig and the offline GLB exporter use this same surface.
namespace FrontierArms
{
using Color=unsigned;
struct V { float x,y,z,nx,ny,nz; Color rgb; };
struct Mesh
{
    std::vector<V> vertices;
    std::vector<unsigned> indices;
    // Ranges in the index buffer. All vertices are in the assembled pose.
    unsigned rotorStart=0, feedStart=0;
    double tip=0;
};

struct Point
{
    double x,y,z;
    Point operator+(Point q)const{return {x+q.x,y+q.y,z+q.z};}
    Point operator-(Point q)const{return {x-q.x,y-q.y,z-q.z};}
    Point operator*(double k)const{return {x*k,y*k,z*k};}
    double dot(Point q)const{return x*q.x+y*q.y+z*q.z;}
    Point cross(Point q)const{return {y*q.z-z*q.y,z*q.x-x*q.z,x*q.y-y*q.x};}
    Point unit() const { return *this*(1./std::sqrt(dot(*this))); }
};
constexpr Color Iron=0x394550, Gunmetal=0x222C38, Seal=0x121A24, Black=0x090F18,
    Edge=0x9FAEB7, Alloy=0x667888, Copper=0xB77B51, Gold=0xFFB63F, Stop=0xF04C26;
constexpr Color Tier[]={0xDCE3E8,0x78E68E,0x6CBAFF,0xD49AFF,0xFFC352,0xFF717F};
constexpr Color Paint[]={0xAEB8C7,0x2AC7D2,0xFA6E26,0xA8C354,0xA16EE0,0xEECF6E};
constexpr double Circle=6.283185307179586;
// In the rotating joint's local frame, shared by the mesh and the firing FX.
inline Point RotorPort(int index,int count)
{
    const double angle=index*Circle/count;
    return {0.,9.09*std::sin(angle),9.09*std::cos(angle)};
}
// Campaign.json mount numbers. Keep modules on the same buffers as the
// corresponding moving part so a full loadout adds no rendering sections.
struct Accessory
{
    int grade=-1, paint=0, model=0, stars=0;
    explicit operator bool() const { return grade>=0 && grade<6; }
    Color accent() const { return paint>0 && paint<6 ? Paint[paint] : Tier[std::clamp(grade,0,5)]; }
    double size() const { return .16*(model%6)+.05*std::clamp(stars,0,5); }
};
struct Rack
{
    static constexpr int Count=11;
    Accessory mounts[Count];
    const Accessory& operator[](int slot) const { return mounts[slot]; }
};
struct Finish {Color shell,rail,mark,glow;};
// Ceramic, black oxide, anodised skeleton, field brass, lunar and rescue liveries.
constexpr Finish Coats[]={
    {0xD9E1E0,0x375469,0xF45921,0x17ECFA},{0x4C575D,0x202530,0xFE4922,0x57DDEF},
    {0x927057,0x393D43,0xED6E18,0xFFC336},{0x32525E,0xCCE2DD,0xEA373A,0x38FFD2},
    {0x323845,0xAA784D,0xDA3225,0xFF765F},{0xDBDDDF,0x39424F,0x1E9BBA,0x43F8FF},
    {0x545840,0x31383C,0xF7B32D,0xA9E9FF},{0x3B4D77,0x839CB3,0x8B6EEF,0x5FFAD7},
    {0xA55528,0x3A4149,0xFFB531,0x67E8FF},{0x515462,0x272F3F,0xAF78FF,0xD9FF4C}
};
struct Surface
{
    Mesh out;
    bool high;
    unsigned vertex(Point p,Point n,Color c)
    {
        const auto i=unsigned(out.vertices.size());
        out.vertices.push_back({float(p.x),float(p.y),float(p.z),float(n.x),float(n.y),float(n.z),c});
        return i;
    }
    void tri(unsigned a,unsigned b,unsigned c){out.indices.insert(out.indices.end(),{a,b,c});}
    void quad(Point a,Point b,Point c,Point d,Color col)
    {
        const auto n=(b-a).cross(c-a).unit();
        const auto v=vertex(a,n,col);
        vertex(b,n,col);vertex(c,n,col);vertex(d,n,col);
        tri(v,v+1,v+2);tri(v,v+2,v+3);
    }
    // A convex XZ silhouette, mitred before extrusion. Each boundary has a
    // separate normal so that the fillet catches the studio lights at any yaw.
    struct XZ{double x,z;};
    // Narrow edges catch the light even on a small projected silhouette. Mix
    // only the chamfers, leaving the colour of the livery and badges intact.
    static Color brushed(Color paint,unsigned amount)
    {
        Color outColor=0;
        for(unsigned shift:{0u,8u,16u})
        {
            const auto part=(paint>>shift)&255u;
            const auto metal=(0xC2CBD0u>>shift)&255u;
            outColor|=((part*(256u-amount)+metal*amount)>>8)<<shift;
        }
        return outColor;
    }
    // Break the uniform glint on long painted edges into worn and sheltered
    // sections. Subdivide the actual chamfer rather than draw a coplanar decal.
    // Local geometry seeds the cut, so a reload or rotation cannot move it.
    void exposed(Point a, Point b, Point c, Point d, Color paint, double bevel)
    {
        const Point outer=d-a,inner=c-b;
        if(!high || bevel<.145 || std::min(outer.dot(outer),inner.dot(inner))<5.4)
        {
            quad(a,b,c,d,paint);
            return;
        }
        const auto key=[](double t){return unsigned(int(std::round(t*137.)));};
        const unsigned seed=(key(a.x)*73856093u ^ key(a.y)*19349663u ^ key(a.z)*83492791u);
        const double offset=.17+.59*(seed%137)/137.;
        const double span=std::min(.12, (.13+(seed%7)*.047)/std::sqrt(outer.dot(outer)));
        const Point e=a+outer*offset,f=b+inner*(offset-.17*span);
        const Point g=a+outer*(offset+span*.71),h=b+inner*(offset+span);
        quad(a,b,f,e,paint);
        quad(e,f,h,g,brushed(paint,50u+(seed%86u)));
        quad(g,h,c,d,paint);
    }
    void plate(std::initializer_list<XZ> profile,double half,Color col,double bevel=.22,double y=0)
    {
        Point p[16],q[16];
        const int n=int(profile.size());
        if (n<3 || n>16 || half<=0.) return;
        int j=0;
        for(auto t:profile) p[j++]={t.x,y,t.z};
        if ((p[1]-p[0]).cross(p[2]-p[0]).y>0) std::reverse(p,p+n);
        double b=std::min(half*.73,bevel);
        for(int i=0;i<n;++i)
        {
            const Point edge=p[(i+1)%n]-p[i];
            b=std::min(b,std::sqrt(edge.dot(edge))*.29);
        }
        for(int i=0;i<n;++i)
        {
            auto a=(p[(i+n-1)%n]-p[i]).unit(),d=(p[(i+1)%n]-p[i]).unit();
            q[i]=p[i]+(a+d)*(b/std::max(.58,1.+a.dot(d)));
        }
        const Point h{0,half-b,0}, f{0,half,0};
        for(int s:{-1,1})
        {
            const unsigned v=unsigned(out.vertices.size());
            for(int i=0;i<n;++i) vertex(q[s<0?i:n-1-i]+f*s,{0,double(s),0},col);
            for(unsigned k=1;k+1<unsigned(n);++k) tri(v,v+k,v+k+1);
        }
        for(int i=0;i<n;++i)
        {
            const int k=(i+1)%n;
            quad(p[i]-h,p[i]+h,p[k]+h,p[k]-h,col);
            if(b>0)
            {
                const Color edge=brushed(col,b<.07?10u:(p[k].x<p[i].x?42u:24u));
                exposed(q[i]-f,p[i]-h,p[k]-h,q[k]-f,edge,b);
                exposed(p[i]+h,q[i]+f,q[k]+f,p[k]+h,edge,b);
            }
        }
    }
    void slab(double a,double b,double low,double top,double half,Color col,double cut=.55,double y=0)
    {
        cut=std::min(cut,.405*std::min(top-low,b-a));
        if(cut<=0)return;
        plate({{a,low+cut},{a+cut,low},{b-cut,low},{b,low+cut},{b,top-cut},{b-cut,top},{a+cut,top},{a,top-cut}},
            half,col,high?.38:.14,y);
    }
    void brace(double x,double z,double X,double Z,double radius,double half,Color col,double y=0)
    {
        auto n=Point{z-Z,0,X-x}.unit()*radius;
        plate({{x-n.x,z-n.z},{X-n.x,Z-n.z},{X+n.x,Z+n.z},{x+n.x,z+n.z}},half,col,.23,y);
    }
    // Turned solids of revolution and annuli, including a real inner wall.
    // Axis may point in any direction. The outside and bore use smooth normals.
    void tube(Point a,Point b,double r,double t,Color col,int count=14,double bore=0)
    {
        const Point axis=b-a, w=axis.unit(), u=w.cross(std::abs(w.z)<.92?Point{0,0,1}:Point{0,1,0}).unit(), v=w.cross(u);
        const double len=std::sqrt(axis.dot(axis));
        if(!high && count>8)count=std::max(8,(count/4)*2);
        unsigned ring[40][8];
        unsigned origin=0,end=0;
        if(bore==0){origin=vertex(a,w*(-1),col);end=vertex(b,w,col);}
        for(int i=0;i<count;++i)
        {
            const double angle=Circle*(i+.5)/count;
            Point d=u*std::cos(angle)+v*std::sin(angle);
            Point n=(d*len+w*(r-t)).unit();
            auto& row=ring[i];
            row[0]=vertex(a+d*r,n,col);row[1]=vertex(b+d*t,n,col);
            row[2]=vertex(a+d*r,w*(-1),col);row[3]=vertex(b+d*t,w,col);
            if(bore>0)
            {
                row[4]=vertex(a+d*bore,w*(-1),col);row[5]=vertex(b+d*bore,w,col);
                row[6]=vertex(a+d*bore,d*(-1),Iron);row[7]=vertex(b+d*bore,d*(-1),Iron);
            }
        }
        for(int i=0;i<count;++i)
        {
            const auto& l=ring[i];const auto& k=ring[(i+1)%count];
            tri(l[0],k[0],k[1]);tri(l[0],k[1],l[1]);
            if(!bore){tri(origin,k[2],l[2]);tri(end,l[3],k[3]);}
            else
            {
                tri(l[4],k[2],l[2]);tri(l[4],k[4],k[2]);
                tri(l[5],l[3],k[3]);tri(l[5],k[3],k[5]);
                tri(l[6],l[7],k[7]);tri(l[6],k[7],k[6]);
            }
        }
    }
    void ring(double a,double b,double z,double r,Color col,double hole=0,double y=0,int n=16)
    {tube({a,y,z},{b,y,z},r,r,col,n,hole);}
    void bolt(double x,double z,double y,double radius=.38)
    {
        if(!high)return;
        for(int s:{1,-1})
        {
            tube({x,s*(y-.12),z},{x,s*(y+.07),z},radius*1.24,radius,Seal,10);
            tube({x,s*(y+.04),z},{x,s*(y+.125),z},radius*.81,radius*.78,Edge,6);
            tube({x,s*(y+.122),z},{x,s*(y+.14),z},radius*.38,radius*.38,Black,6);
        }
    }
    void stripe(double a,double b,double z,double thick,double y,Color col)
    {
        for(int s:{-1,1}) brace(a,z,b,z,thick,.07,col,y*s);
    }
};

// Stocks: telescopic, open triangle, padded frame, cantilever, thumbhole.
// Fore-ends: slotted plates, long spine, thermal barrel, split, rail, shrouded.
// Optics: irons, reflex, scope, panoramic. An entry defines physical parts,
// independent from paint grade. Order matches FDesign::Style within each family.
struct Pattern {int stock,front,sight,brake,clip,coat,length;};
inline Pattern PatternFor(int kind,int style)
{
    static constexpr Pattern designs[][14]={
        {{3,2,0,1,1,3,33},{4,3,1,0,0,0,36},{0,5,3,3,2,4,40},{1,0,1,2,1,9,38},
         {3,1,0,2,0,7,33},{1,2,1,3,1,0,36},{4,5,3,2,3,8,38},{2,3,1,1,0,5,35},
         {0,0,0,3,3,1,39},{4,2,1,2,2,9,37},{3,0,3,0,1,3,34},{2,1,1,0,3,4,38}},
        {{0,0,0,1,1,3,48},{4,5,1,3,0,1,50},{3,2,3,0,2,7,55},{2,3,2,2,1,0,59},
         {1,0,1,0,1,0,53},{4,2,0,2,0,4,45},{2,5,2,2,3,1,55},{0,3,3,1,1,3,57},
         {4,4,1,3,3,5,53},{2,1,0,3,0,6,56},{3,4,2,0,2,8,54},{1,5,3,2,3,7,48},
         {0,1,1,2,1,4,49},{3,0,2,1,0,2,57}},
        {{3,1,3,1,0,1,69},{4,4,2,2,3,5,82},{2,2,2,3,2,7,74},{1,0,2,2,0,2,84},
         {4,0,2,2,0,2,76},{1,3,2,0,3,5,79},{0,5,3,2,2,6,73},{2,1,2,0,3,4,80},
         {3,4,2,3,1,1,74},{1,1,3,1,1,7,78}},
        {{0,1,0,0,0,6,50},{4,5,1,1,3,4,45},{1,2,0,3,2,1,48},{2,3,3,0,2,8,57},
         {3,5,1,1,1,7,43},{1,1,0,2,3,2,56},{4,0,3,3,0,0,49}},
        {{0,0,0,0,0,1,19},{0,1,0,1,0,0,22},{0,2,3,3,0,2,24},{0,3,1,2,0,4,28},
         {0,3,0,1,0,3,16},{0,2,0,1,0,7,20},{0,1,1,1,0,4,23},{0,0,1,3,0,9,22},
         {0,3,3,0,0,5,20},{0,0,0,2,0,8,24},{0,1,3,2,0,1,26},{0,2,1,0,0,3,25},{0,0,3,1,0,4,18}},
        {{0,3,0,1,0,6,71},{1,5,0,3,1,0,80},{2,4,0,0,2,4,74},{3,6,0,2,3,1,81},
         {4,4,0,1,3,7,77},{0,5,0,2,2,8,74},{1,3,0,0,1,5,77},{3,6,0,3,0,1,78}},
        {{3,1,0,0,0,3,47},{0,3,1,1,0,6,56},{1,4,3,3,0,7,48},{2,6,2,2,0,4,60},
         {2,1,1,1,0,6,52},{1,4,0,2,0,0,54},{4,6,3,3,0,8,45}},
        {{3,3,1,1,3,3,49},{4,4,0,0,3,5,58},{1,2,3,3,3,7,54},{2,5,2,2,3,9,61},
         {1,4,1,3,3,5,56},{2,0,0,0,3,0,54},{3,2,1,1,3,9,51},{4,5,3,0,3,3,53},{0,3,2,2,3,7,59}},
        {{3,2,0,0,2,4,48},{1,4,1,1,3,9,53},{2,5,3,2,2,3,60},{4,3,2,3,2,5,56},
         {0,2,1,2,3,8,50},{2,4,0,1,3,0,58},{4,2,3,3,2,9,50},{3,3,0,3,2,7,56},{1,5,1,2,3,1,53}}
    };
    return designs[kind][style];
}
struct Sculpt:Surface
{
    Pattern p;
    Finish f;
    Color trim;
    int grade,kind,style,stars;
    double tip;
    bool shortArm,energy;
    Sculpt(int cat,int variant,int quality,bool close,int livery,int upgrades):
        p(PatternFor(cat,variant)),f(Coats[p.coat]),trim(Tier[quality]),
        grade(quality),kind(cat),style(variant),stars(upgrades),tip(p.length),shortArm(cat==0),energy(cat==7||cat==8)
    {
        if(livery>0 && livery<=5)f.mark=Paint[livery];
        high=close;
        out.tip=tip;
        out.vertices.reserve(high?42000:29000);out.indices.reserve(high?84000:55000);
    }
    void rail(double a,double b,double z,double width)
    {
        slab(a,b,z-.3,z+.54,width-.17,Seal,.25);
        const int steps=int((b-a)/1.28);
        for(int i=0;i<steps;++i)
        {
            const double x=a+i*1.28;
            slab(x,x+.84,z+.4,z+.99,width,i%5==4&&grade>2?trim:Iron,.15);
        }
    }
    void brand(double x,double y,double z)
    {
        for(int s:{-1,1})
        {
            slab(x-3.1,x+2.9,z-1.08,z+1.08,.14,Black,.38,s*y);
            for(int i=0;i<=grade;++i)
                brace(x-2.8+i*.85,z-.62,x-2.32+i*.85,z+.62,.235,.09,trim,s*(y+.17));
            if(stars>0)slab(x-2.95,x+2.42,z-1.6,z-.86,.14,Black,.16,s*y);
            for(int i=0;i<stars;++i)
                brace(x-2.7+i,z-1.36,x-2.08+i,z-1.36,.137,.09,trim,s*(y+.17));
        }
    }
    void optic(double a,double base,bool compact=false)
    {
        if(p.sight==0 && grade<3)
        {
            slab(a-2.6,a+1.2,base-.5,base+.86,1.45,Gunmetal,.3);
            for(int s:{-1,1})slab(a-1,a+.9,base,base+1.77,.35,Iron,.33,s*1.35);
            return;
        }
        if(p.sight==2 && !compact)
        {
            const double z=base+3.46;
            slab(a-6,a+6,base-.52,base+.81,1.95,Iron);
            for(int s:{-1,1})
            {
                slab(a+4*s-1,a+4*s+1,base+.15,z,1.6,Gunmetal);
                ring(a+4*s-1,a+4*s+1,z,2.4,Iron);
                bolt(a+4*s,base+1.02,1.62);
            }
            ring(a-9.5,a+7,z,1.94,Gunmetal,0,0,24);
            tube({a+6,0,z},{a+9,0,z},2.04,3.54,Iron,24);
            ring(a+8.9,a+14,z,3.58,Gunmetal,2.9,0,24);
            ring(a+9,a+13.15,z,2.98,0x125978);
            ring(a+10,a+10.52,z,3.64,f.mark);
            ring(a+13.5,a+14,z,3.68,Alloy,2.84,0,24);
            ring(a-12,a-7,z,2.64,Iron,2.1,0,24);
            ring(a-11.42,a-9.1,z,2.2,0x153D5A);
            for(int i=0;i<4;++i)ring(a-10.9+.71*i,a-10.5+.71*i,z,2.8,i==3?trim:Seal);
            tube({a,0,z+1.4},{a,0,z+3.38},1.59,1.58,Iron);
            tube({a,0,z+3.1},{a,0,z+3.54},1.68,1.64,Seal);
            tube({a,-2.62,z},{a,2.62,z},1.35,1.35,Iron);
            stripe(a-1,a+1,z,.16,2.65,f.mark);
            return;
        }
        const double w=p.sight==3?3.9:2.66;
        const double h=compact?2.45:3.72;
        slab(a-w-.8,a+w+.8,base-.52,base+.84,1.98,Gunmetal,.34);
        if(p.sight==3 && !compact)
        {
            // Angled rangefinder and sunshade, including an optical channel.
            plate({{a-5.31,base+.6},{a+5.73,base+.6},{a+7.82,base+4.49},
                {a+6.85,base+5.58},{a-4.28,base+5.58},{a-6.73,base+2.68}},2.16,f.rail,.41);
            for(int s:{1,-1})
            {
                brace(a-4.62,base+2.25,a+4.62,base+2.25,.84,.13,Seal,s*2.15);
                brace(a-4.1,base+2.23,a+.54,base+2.23,.22,.09,f.glow,s*2.32);
            }
            slab(a-3.98,a+1.23,base+5.22,base+6.03,1.53,f.shell,.37);
            ring(a+5.8,a+8.74,base+3.66,1.88,Gunmetal,1.48);
            ring(a+6.3,a+8.25,base+3.66,1.53,0x19576A);
            bolt(a+4.78,base+4.14,2.18);
            return;
        }
        // Open reflex hood with sloped stanchions and a recessed collimator.
        for(int s:{-1,1})
        {
            plate({{a-w,base+.4},{a+w,base+.4},{a+w-1,base+h+.5},{a-1,base+h+.5}},.38,f.rail,.14,1.88*s);
            brace(a-w+1,base+1.04,a+w-1.1,base+1.04,.21,.08,f.glow,2.27*s);
        }
        slab(a-1.33,a+w-.68,base+h,base+h+.79,2.34,f.shell,.32);
        ring(a-1.58,a+.8,base+1.24,.57,f.glow);
        bolt(a-w+.74,base+.06,1.97,.28);
    }
    void stock()
    {
        const double a=shortArm?-12.5:-19.1;
        const double z=p.stock==3?2.2:-.82;
        const Color cap=grade>3?trim:f.mark;
        if(p.stock==0 || p.stock==3)
        {
            for(int s:{-1,1})ring(a+1.5,0,9.55,.91,Alloy,0,1.55*s,12);
            plate({{a,8.5},{a+4,7.1},{a+7,7.1},{a+9,9.8},{a+8,13.4},{a+2,13.4},{a,12}},3.08,f.shell);
            stripe(a+1,a+6,11.38,.55,3.11,f.mark);
            if(!p.stock)brace(a+2,1,-1,8,.92,1.71,Iron);
        }
        else
        {
            double top=p.stock==2?13.85:12.67;
            plate({{a,7.18},{-6,7.18},{-.6,9.1},{-.6,top-.84},{-3,top},{a+2,top},{a,top-1.6}},3.16,f.shell,.48);
            brace(a+1,0,p.stock==1?a+6:-.9,p.stock==1?0:1.55,1.25,2.23,f.rail);
            if(p.stock==1)brace(a+5,.1,-3,8.34,1.14,2.32,Iron);
            if(p.stock==2)brace(a+4,0,-6,9,1.79,1.92,Gunmetal);
            if(p.stock==4)brace(a+2,1,-2,7.8,.56,1.65,f.mark);
            if(p.stock!=1) slab(a+.77,-4,top-.7,top+1.05,3.25,Gunmetal);
            stripe(a+2,-5,9.05,.44,3.17,f.rail);
            stripe(a+2,-7,11,.16,3.17,trim);
        }
        plate({{a,z},{a+2.15,z},{a+3.94,z+3.42},{a+2.86,11.1},{a,11.67}},3.11,Iron,.32);
        slab(a-.2,a+1.28,z-.37,11.83,3.46,Seal,.47);
        slab(a+1.13,a+2.09,z+.29,10.36,3.24,cap,.28);
        if(high)for(double h=z+.81;h<11;h+=1.13)slab(a-.37,a+.07,h,h+.54,3.24,Gunmetal,.19);
        bolt(a+2.5,z+3.46,3.1);
    }
    void grip(double top=6.5,bool guard=true)
    {
        // Layered backstrap, finger grooves, separate trigger and open guard.
        plate({{-4.53,-5.7},{-2,top},{3.92,top},{.93,-6.84},{-3.4,-6.84}},2.39,Gunmetal,.44);
        plate({{-5.77,-7.3},{-4.05,-5.11},{.98,-5.63},{2.04,-7.07},{1.2,-7.73},{-5,-7.9}},2.7,Iron);
        for(int s:{-1,1})
        {
            plate({{-3.73,-4.55},{-1.81,4.76},{2.25,4.43},{.45,-4.85}},.18,Iron,.09,s*2.39);
            for(int i=0;i<7;++i)brace(-3.17+i*.26,-4.1+i*1.04,.06+i*.26,-3.56+i*1.04,.27,.11,Seal,s*2.61);
            brace(-3.8,-6.8,-.4,-6.8,.2,.1,f.mark,s*2.7);
        }
        bolt(-.15,3.61,2.58);
        if(guard)
        {
            brace(1.59,1.5,7.72,1.5,.51,1.24,Iron);
            brace(7.5,1.32,8.3,top,.51,1.24,Iron);
            brace(5,top,4.25,3.44,.44,.49,f.mark);
            brace(4.23,3.53,4.96,2.54,.38,.48,f.mark);
        }
    }

    void receiver()
    {
        const double a=shortArm?-4.44:-6.66;
        plate({{a,8.4},{-2.27,5.51},{10.79,5.51},{15.59,8.25},{15.59,13.43},{13.6,14.67},
            {a+2.35,14.67},{a,12.41}},3.91,Gunmetal,.71);
        plate({{a+.51,9.34},{-.14,7.65},{10.47,7.65},{14.5,10.45},{13.76,14.19},{a+2.22,14.19}},
            4.12,f.shell,.42);
        slab(6.54,12.86,3.21,8.16,3.14,Iron,.77);
        for(int s:{-1,1})
        {
            double y=s*4.18;
            plate({{a+1,9.47},{a+3,8.35},{4,8.35},{8,12.9},{a+2.1,12.9}},.21,f.rail,.14,y);
            brace(a+2.64,12.5,5.94,12.5,.14,.08,f.mark,s*4.42);
            slab(5.2,12.33,9.87,12.54,.18,Seal,.59,s*4.17);
            if(s==-1)
            {
                slab(5.8,11.67,10.26,12.16,.11,Alloy,.39,-4.41);
                slab(6.3,9.83,10.34,12.1,.13,Iron,.21,-4.52);
                brace(10.47,11.2,11.24,11.2,.72,.07,f.mark,-4.54);
            }
            else
            {
                slab(5.96,9.32,10.45,11.9,.12,f.glow,.18,4.38);
                tube({10.88,4.21,11.2},{10.88,5.32,11.2},.8,.66,Alloy,10);
            }
            slab(.05,3.14,6.35,7.62,.26,Seal,.4,s*3.94);
            brace(.52,6.88,2.38,7.28,.27,.15,f.mark,4.24*s);
            if(high)
            {
                for(int i=0;i<5;++i)brace(6.6+i*.92,8,7.25+i*.92,9.23,.215,.08,Gunmetal,s*4.12);
                for(int i=0;i<3;++i)brace(a+2.68,11.7-i*.58,a+4.16+i*.44,11.7-i*.58,.078,.08,Edge,s*4.4);
            }
        }
        bolt(3.66,9.53,4.4,.51);
        bolt(12.38,13.13,4.15);
        bolt(-1.02,6.83,3.92,.34);
        brand(9.86,3.23,5.11);
        rail(a+1.25,14.4,14.5,1.97);
        optic(shortArm?3.9:4.63,15.46);
    }
    void muzzle(double start)
    {
        const double z=10.7;
        double r=kind==3?2.36:kind==4?1.26:energy?1.89:1.55;
        const double len=std::min(tip-start-1.42,p.brake==2?10.:p.brake==1?3.33:6.42);
        const double b=tip-len, hole=r*.69;
        ring(start-.68,b+.19,z,r,Gunmetal,0,0,20);
        ring(start,start+.85,z,r+.33,Alloy);
        if(b>start+4)
        {
            ring(start+1.1,start+2.88,z,r+.13,Iron);
            ring(b-1.37,b-.53,z,r+.18,Alloy);
        }
        ring(b-.45,b+.26,z,r+.67,grade>1?trim:f.mark,0,0,20);
        if(p.brake==2)
        {
            // Rectangular open cage and a deeply recessed bore.
            ring(b,tip-1.22,z,r+.06,Black,hole);
            for(int s:{-1,1})
                slab(b,tip,z+s*(r+.46)-.54,z+s*(r+.46)+.54,r+1.24,f.shell,.36);
            for(double x:{b+.53,b+len*.49,tip-.61})
                for(int s:{-1,1})slab(x-.53,x+.53,z-r-.43,z+r+.43,.62,f.shell,.31,s*(r+.62));
            ring(tip-1.39,tip-.19,z,r+.22,Iron,hole);
        }
        else if(p.brake==3)
        {
            ring(b,tip,z,r+.65,Iron,hole,0,8);
            for(int i=0;i<3;++i)
            {
                const double x=b+.35+len*.235*i;
                ring(x,x+.54,z,r+.91,i==0?f.mark:Gunmetal,r+.09,0,8);
            }
            ring(tip-.82,tip,z,r+.84,Seal,r+.31,0,8);
        }
        else
        {
            tube({b,0,z},{tip-.63,0,z},r+.48,r+.77,Gunmetal,20,hole);
            ring(tip-.63,tip,z,r+.69,Iron,hole,0,20);
            if(!p.brake)for(int j=0;j<4;++j)
                ring(b+.35+.92*j,b+.78+.92*j,z,r+.81,j==1?f.rail:Seal,r+.03,0,20);
        }
        ring(b+.34,b+.52,z,hole+.04,energy?f.glow:Black);
    }
    void shroud(double b)
    {
        const int shape=p.front;
        const double a=13.,z=10.7;
        const double w=shortArm?3.62:energy?4.7:4.;
        const double d=b-a;
        // A central barrel is visible through the gaps between separate plates.
        ring(11.9,b+.25,z,2.31,Gunmetal,0,0,20);
        slab(12.05,b-.9,6.82,8.8,w-.33,Iron,.7);
        slab(12.54,b-.39,12.47,14.28,w-.36,f.rail,.49);
        if(shape==2 || kind==8)
        {
            ring(a,b-.24,z,w-.19,f.rail,0,0,24);
            const int bands=shortArm?4:8;
            for(int i=0;i<bands;++i)
            {
                double x=a+i*(d-1)/bands;
                ring(x,x+(d-1)*.52/bands,z,w+.14,i%3==0?f.mark:Iron,w-.58,0,24);
            }
            for(int s:{-1,1})
            {
                slab(a+.36,b-.56,z-.97,z+.97,.38,Seal,.45,s*w);
                brace(a+1.29,z,b-1.39,z,.36,.19,f.glow,s*(w+.35));
            }
        }
        else if(shape==4 || shape==3)
        {
            for(int s:{-1,1})
            {
                // Floating side ribs mounted to each end. Open between struts.
                brace(a,13.39,b-.77,13.39,.95,.77,f.shell,s*(w-.61));
                brace(a,7.68,b-1.12,7.68,.94,.77,f.shell,s*(w-.61));
                ring(a-.5,b-.38,z,1.12,f.glow,0,s*2.37,12);
                int vents=int(d/(shape==3?4.34:3.26));
                for(int j=0;j<vents;++j)
                {
                    double x=a+1.2+j*(d-2)/vents;
                    double k=shape==3?((j%2)?-1.:1.):0.;
                    brace(x-k,7.85,x+k,13.47,.45,.44,f.rail,s*w);
                }
            }
        }
        else
        {
            const double lower=shape==1?7.56:6.46;
            plate({{a-1,9.41},{a+2,lower},{b-3.1,lower},{b,8.86},{b,12.68},
                {b-2.15,14.57},{a+.72,14.57},{a-1,13.46}},w,f.shell,.61);
            for(int s:{-1,1})
            {
                double y=w*s;
                plate({{a+.51,10.24},{a+3,7.81},{b-3.62,7.81},{b-1,10.24}},.2,f.rail,.13,y);
                int vents=int((d-4)/2.3);
                for(int j=0;j<vents;++j)
                {
                    double x=a+2.47+j*2.3;
                    brace(x-.51,11.31,x+.53,13.08,.57,.11,Seal,y);
                    if(shape==5 || energy)brace(x-.31,11.54,x+.36,12.86,.27,.08,f.glow,s*(w+.12));
                }
                brace(a+3.19,9.01,b-3.41,9.01,.24,.14,shape==1?f.mark:f.glow,s*(w+.19));
                if(shape==5)
                    for(int i=0;i<int((d-3)/1.21);++i)
                        brace(a+2+i*1.21,6.56,a+2+i*1.21,8.27,.28,.31,Gunmetal,s*w);
            }
            bolt(a+1,12.34,w);
            bolt(b-1.59,11.06,w);
        }
        slab(b-1.05,b+.02,7.48,13.95,w+.08,Iron,.87);
        if(grade>=1)slab(b-1.52,b-1.03,7.37,14.03,w+.21,trim,.74);
        rail(a+.73,b-1.4,14.3,1.72);
        // Support hand rests under the receiver, separate from the feed.
        slab(12.21,shortArm?21.:25.,3.92,7.88,2.88,Gunmetal,.8);
        for(int i=0;i<(shortArm?6:9);++i)
            slab(13.13+i*1.19,13.77+i*1.19,3.56,6.55,3.01,Iron,.22);
        if(grade>=2 || style==3)
        {
            double x=shortArm?16.8:20.;
            brace(x,5.2,x-1.29,-4.84,1.82,1.94,Gunmetal);
            for(int i=0;i<5;++i)slab(x-2.51+.16*i,x+.81+.16*i,-3.14+1.21*i,-2.61+1.21*i,2.12,Iron,.18);
            slab(x-3.42,x+.94,-5.32,-3.74,2.16,f.rail,.38);
        }
        if(grade>=3)
        {
            const double x=b-6.46;
            slab(x-2,x+2,5.37,8.19,1.31,Iron,.51,w);
            ring(x-1.78,x+5.25,5.79,1.28,Gunmetal,0,w+.99);
            ring(x+2.52,x+5.56,5.79,1.56,Alloy,1.17,w+.99);
            ring(x+5.18,x+5.26,5.79,1.24,f.glow,0,w+.99);
        }
        if(kind==2 && (style==3 || grade>=3 || style==4))
        {
            for(int s:{-1,1})
            {
                // Folded bipod, each foot outside the receiver, away from the support palm.
                const Point pivot{b-4,s*2.73,6.7},toe{b+10,s*4.51,4.91};
                tube(pivot,toe,1.18,.68,Iron);
                tube(pivot,pivot+(toe-pivot)*.57,1.25,1.12,f.shell);
                ring(b+9.62,b+10.87,4.91,1.22,Gunmetal,0,s*4.54);
            }
        }
    }
    double foreEnd() const { return tip-(kind==2?22.:shortArm?9.6:kind==3?12.4:10.94)-(p.front==1?2.:0.); }
    void longGun()
    {
        stock();grip();receiver();
        const double x=foreEnd();
        shroud(x);muzzle(x);
        if(kind==1 && (p.stock==4 || style==3))
        {
            for(int s:{-1,1})
            {
                plate({{-7.2,4.61},{-4.4,2.17},{-2.1,2.17},{1.15,7.88},{-6.42,9.87}},
                    .66,f.rail,.23,s*3.48);
                brace(-5.3,4.42,-3.22,7.5,.23,.19,f.mark,s*4.11);
            }
            brace(-4,-5.24,-12,1.81,.71,1.58,Iron);
        }
        if(kind==3)
        {
            ring(16,tip-2,5.96,1.66,Iron);
            ring(tip-5,tip-1.22,5.96,1.86,Gunmetal);
            for(int i=0;i<9;++i)slab(20+i*1.29,20.87+i*1.29,2.84,7.19,3.57,i==0?f.mark:Seal,.39);
        }
        if(grade>=4 || style==1)
        {
            // A reinforced carrying bridge spans the two fore-end brackets.
            const double b=x-2.26;
            const double a=shortArm?14.41:17.2;
            if(b>a+3.2)
            {
                brace(a,14.7,a+1.83,17.92,.68,1.47,Iron);
                brace(a+1.35,17.74,b-1.13,17.74,.65,1.56,f.rail);
                brace(b-1.48,17.86,b,14.39,.71,1.54,Iron);
                stripe(a+1.79,b-1.69,17.74,.15,1.56,trim);
            }
        }
        if(kind==7 || kind==8)
        {
            const double radius=kind==7?2.63:4.39;
            double end=kind==7?tip-4.68:tip-1;
            for(int s:{-1,1})
            {
                double y=s*(radius+1.41);
                brace(x-5,10.7,end,10.7,1.5,.88,f.rail,y);
                brace(x-5,10.7,end-.67,10.7,.32,.16,f.glow,y+s*.92);
                slab(x-5.3,x-3,7.48,13.7,1.36,f.shell,.46,y);
                if(kind==8)ring(13,x-4,9.78,1.46,Iron,0,s*5.13);
            }
            if(kind==8)
            {
                const double b=x-8;
                for(int s:{-1,1})
                {
                    tube({b,3.22*s,10.69},{b,6.54*s,10.69},6.63,6.01,f.shell,22);
                    tube({b,6.11*s,10.69},{b,6.82*s,10.69},5.65,5.61,Iron,22);
                    tube({b,6.72*s,10.69},{b,6.93*s,10.69},4.41,4.41,f.glow,22,3.66);
                    tube({b,6.75*s,10.69},{b,7.55*s,10.69},3.41,2.71,Seal,12);
                    tube({b,7.35*s,10.69},{b,7.65*s,10.69},2.07,1.9,f.glow,16);
                    for(int i=0;i<8;++i)
                    {
                        const double angle=Circle*(i+.5)/8;
                        double cx=b+4.93*std::cos(angle),cz=10.69+4.93*std::sin(angle);
                        tube({cx,s*6.66,cz},{cx,s*6.98,cz},.41,.4,i%2?Edge:Black,6);
                    }
                }
            }
            if(kind==8)for(int i=0;i<3;++i)ring(x+.7+i*2.41,x+1.71+i*2.41,10.7,4.72,i==1?f.glow:f.shell,2.8,0,20);
        }
    }

    void pistol()
    {
        grip(7);
        const double b=tip-5.3;
        slab(-4,b,6.17,10.06,2.4,Gunmetal,.98);
        plate({{-5.58,9.78},{-3.63,8.48},{b,8.48},{b,12.41},{b-2,14},{-3.4,14},{-5.58,12.7}},
            2.71,f.shell,.37);
        stripe(-3.87,b-1.42,11.31,.45,2.77,f.rail);
        if(p.front==2)
        {
            ring(1.7,8.15,10.19,3.98,Gunmetal,0,0,20);
            for(int i=0;i<8;++i)
            {
                double d=Circle*i/8;
                ring(1.91,7.86,10.19+3.46*std::cos(d),.82,i%2?Alloy:f.mark,0,3.46*std::sin(d),10);
            }
            ring(7.6,8.3,10.19,4.28,f.rail,0,0,20);
        }
        else
        {
            for(int s:{-1,1})for(int i=0;i<5;++i)
                brace(-3.8+1.12*i,9.34,-2.61+1.12*i,12.72,.23,.09,Seal,s*2.7);
            stripe(3.12,b-1.75,11.32,.19,2.87,f.glow);
        }
        if(p.front==3 || grade>=2)
        {
            slab(7.2,b,4.33,7.61,1.98,Iron,.73);
            ring(b-.2,b+.49,5.89,1.27,Seal,.85);
            ring(b-.1,b+.14,5.89,.94,f.glow);
        }
        if(p.front==0 || p.front==3)
        {
            for(int s:{-1,1})
            {
                plate({{2.16,9.78},{b-1,9.78},{b-1,13.37},{3.59,13.37}},.16,f.rail,.09,s*2.7);
                brace(3.43,11.31,b-1.37,11.31,.53,.13,Black,s*2.87);
                brace(4.1,11.31,b-2,11.31,.24,.14,f.glow,s*2.97);
            }
            bolt(b-1.96,12.56,2.88,.27);
            slab(-2.11,4.52,13.61,14.23,1.56,Iron,.31);
        }
        if(p.front==1)rail(4,b-.5,13.89,1.2);
        brand(b-3.51,2.45,7.42);
        bolt(-2.51,7.53,2.39);
        optic(-.42,14.14,true);
        slab(b-2,b-.8,13.18,14.84,.49,f.mark,.23);
        muzzle(b);
    }
    void launcher()
    {
        grip(5.5);
        brace(-1,-6,-17,2,1.05,1.46,Iron);
        slab(-18,17,1.14,7.78,4.01,Gunmetal,1.36);
        ring(-19,tip-6,11.2,9.03,Iron,0,0,28);
        for(double x:{-18.,-6.,15.,tip-16.})
        {
            ring(x,x+1.44,11.2,9.68,Seal,8.58,0,24);
            ring(x+1.08,x+1.55,11.2,9.8,x==-6?trim:Alloy,9,0,24);
        }
        tube({-24.,0,11.2},{-18,0,11.2},10.72,9.64,Gunmetal,24,7.61);
        ring(-22.2,-19.77,11.2,10.72,f.mark,9.68,0,24);
        ring(-18.21,-17.8,11.2,8.43,Black);
        ring(-4.77,15,11.2,9.29,f.shell,8.56,0,28);
        ring(16.55,tip-16,11.2,9.39,f.rail,8.68,0,20);
        for(int s:{-1,1})
        {
            slab(-2.66,13.94,7.94,14.97,.59,Gunmetal,1.38,s*9.1);
            slab(-1.3,4.12,8.94,13.85,.29,Black,.58,s*9.66);
            for(int j=0;j<4;++j)
                brace(-.73,9.66+j,1.3+j*.65,9.66+j,.24,.14,j==0?Stop:f.glow,s*9.99);
            for(int i=0;i<6;++i)
                brace(18.64+1.64*i,8.55,19.5+1.64*i,13.7,.45,.32,Seal,s*9.21);
        }
        brand(9.26,9.81,11.25);
        bolt(-2,9.26,9.72,.45);bolt(12.86,13.56,9.71,.42);
        rail(-4,15,20.23,2.55);
        optic(4.5,21.14);
        ring(tip-15.91,tip-6.15,11.2,9.48,f.shell,0,0,24);
        ring(tip-9.2,tip-7.28,11.2,9.82,f.mark,8.85,0,24);
        int n=p.front;
        if(n==1)
        {
            tube({tip-6.3,0,11.2},{tip,0,11.2},9.5,10.97,Gunmetal,28,8.33);
            ring(tip-1,tip,11.2,11.16,Alloy,10.48,0,28);
            ring(tip-6.2,tip-6.05,11.2,8.39,Black);
        }
        else
        {
            ring(tip-6.5,tip-5,11.2,10.03,Gunmetal,0,0,20);
            for(int i=0;i<n;++i)
            {
                double y=5.64*std::sin(i*Circle/n),z=11.2+5.64*std::cos(i*Circle/n);
                double r=n==6?2.71:3.64;
                ring(tip-5.1,tip,z,r,Alloy,r*.71,y,16);
                ring(tip-4.9,tip-1,z,r*.76,Black,0,y);
            }
        }
        if(p.stock==2 || grade>2)
        {
            brace(20,3.91,24,-6,1.99,2.08,Iron);
            for(int i=0;i<6;++i)
                brace(20.3+i*.42,.85-i*1.17,23.33+i*.42,1.42-i*1.17,.29,2.25,i==0?f.mark:Seal);
            slab(21.53,26.99,-6.8,-5.45,2.41,Gunmetal,.29);
        }
        if(p.front==1 || grade>=3)
        {
            for(int s:{-1,1})
            {
                slab(16.13,tip-16.2,12.67,16.92,.74,Iron,.78,8.52*s);
                brace(17.2,15.63,tip-17.24,15.63,.37,.11,Black,9.28*s);
                brace(18.31,15.63,21.98,15.63,.22,.11,f.glow,9.38*s);
            }
            bolt(17.67,13.62,9.21);
            bolt(tip-17.89,13.62,9.21);
        }
        slab(tip-21,tip-9,.56,4.26,3.72,Gunmetal);
        stripe(tip-20,tip-11,1.94,.37,3.76,f.mark);
    }
    void heavy()
    {
        // Yoke follows the actual two hand contact points, including the offset
        // support hand on the left. The housing ends before the rotary joint.
        tube({0,-9,0},{0,9,0},2.52,2.52,Seal);
        for(int s:{-1,1})
        {
            brace(0,1,2,-11,2.33,1.42,Alloy,s*8.46);
            slab(-3,3,-2.83,2.43,1.64,f.rail,.89,s*8.37);
        }
        tube({0,-8,0},{19.4,-30,9},2.49,2.16,Alloy,8);
        tube({19.4,-27,9},{19.4,-43,9},2.46,2.46,Seal);
        tube({19.4,-28.3,9},{17,-10,-10},1.66,1.72,Iron,10);
        for(int i=0;i<9;++i) tube({19.4,-30.-1.4*i,9},{19.4,-30.68-1.4*i,9},2.62,2.62,i==0?trim:Iron);
        ring(-14,28,-18,13.68,Gunmetal,0,0,24);
        tube({-20,0,-18},{-13.6,0,-18},10.24,13.76,Iron,20);
        ring(-20,-18,-18,10.86,f.mark,0,0,20);
        ring(-21,-19.9,-18,8.87,Seal,0,0,20);
        ring(-11,21,-18,14.13,f.shell,13.23,0,20);
        for(int s:{-1,1})
        {
            plate({{-11,-18},{-5,-26},{14,-26},{21,-19},{21,-11},{-4,-11}},2.13,f.rail,.51,12.94*s);
            slab(-4,17,-20,-13,.48,Seal,.68,15.01*s);
            for(int i=0;i<7;++i)
                brace(-3+i*2.69,-19,-1+i*2.69,-14,.61,.27,i==6?trim:f.glow,15.51*s);
        }
        slab(-8,12,-26.2,-14,4.51,Iron,1.47,-14.72);
        brand(6.6,15.10,-22.3);
        slab(-9,21,-9.41,-3.22,7.68,Iron,1.33);
        rail(4,17,-3.45,3.44);
        ring(21,29.3,-18,15.77,Gunmetal,0,0,24);
        ring(21.28,23.1,-18,16.09,f.mark,15.41,0,24);
        ring(27.1,29,-18,16.16,Alloy,15.33,0,24);
        for(int i=0;i<14;++i)
        {
            const double a=i*Circle/14;
            ring(28.45,29.5,-18+13.9*std::cos(a),.73,Seal,0,13.9*std::sin(a),8);
        }
        if(grade>=2 || p.stock==1)
            for(int i=0;i<5;++i)ring(-14.21+.53*i,-13.68+.53*i,-18,13.56+i*.32,i==4?trim:Iron,11.3+i*.24,0,20);
        for(int s:{1,-1})
        {
            slab(-8.66,17.33,-12.67,-9.41,1.18,Iron,.61,s*11.37);
            brace(-7.12,-10.51,15.33,-10.51,.39,.11,Black,s*12.56);
            brace(-5,-10.51,7.77,-10.51,.15,.13,f.mark,s*12.64);
        }
        bolt(13.45,-22.31,15.05,.74);
        bolt(-1.81,-22.52,15.05,.74);
        if(p.stock==2 || p.stock==4)
        {
            for(int s:{-1,1})
            {
                ring(-10,21,-24.19,3.41,Iron,0,13.36*s);
                for(double x:{-9.,2.,18.})ring(x,x+1.23,-24.19,3.83,f.mark,3.3,13.36*s);
            }
        }
    }
    void rotor()
    {
        ring(29.16,tip-5.2,-18,4.92,Iron,0,0,20);
        ring(tip-5.33,tip-2.46,-18,4.41,Seal,0,0,16);
        ring(tip-2.54,tip-2.41,-18,2.68,f.glow);
        const double r=p.front<=4?4.12:3.53;
        for(int j=0;j<p.front;++j)
        {
            const auto port=RotorPort(j,p.front);
            double y=port.y,z=-18+port.z;
            ring(29,tip-3,z,r,Gunmetal,0,y);
            ring(29.3,36,z,r+.49,Iron,0,y);
            ring(36,37.22,z,r+.31,f.mark,0,y);
            ring(tip-8.5,tip,z,r+.29,Alloy,r*.68,y,18);
            ring(tip-6.2,tip-2.6,z,r+.44,Iron,r,y,18);
            ring(tip-3,tip-2.95,z,r*.71,Black,0,y);
            if(grade>=3 || p.stock==3)
                for(double u:{tip-7.41,tip-5.12})ring(u,u+.71,z,r+.58,f.mark,r+.1,y);
        }
        for(double x:{40.,tip-14})
        {
            ring(x,x+3.29,-18,14.27,f.rail,12.21,0,24);
            ring(x+1,x+2.86,-18,14.48,x==40?trim:f.mark,13.77,0,24);
        }
        if(p.brake==2 || p.stock==1)
            ring(38,tip-9,-18,13.21,Iron,12.32,0,24);
    }
    void feed()
    {
        if(kind==5)
        {
            slab(-7.12,11.41,-29.4,-12.55,6.54,Iron,2.2,-23.41);
            slab(-7.58,11.88,-15.08,-12.21,6.8,f.rail,.72,-23.41);
            slab(-6.64,11.04,-29.76,-27.65,6.62,f.mark,.68,-23.41);
            for(int i=0;i<=grade;++i)
                brace(-2.78+i*.85,-14.53,-2.31+i*.85,-12.98,.22,.11,trim,-30.22);
            for(int i=0;i<6;++i)
                brace(-4.41+i*2.53,-26,-4.41+i*2.53,-16.11,.76,.35,i==2?trim:Gunmetal,-29.97);
            for(int i=0;i<6;++i)
            {
                double y=-27.91+i*1.82;
                ring(-5.4,5.7,-12.08,.88,Gold,0,y,10);
                tube({5.7,y,-12.08},{8.9,y,-12.08},.79,.24,Copper,10);
            }
            return;
        }
        if(kind==4 || kind==6)return;
        if(p.clip==2)
        {
            tube({10,-6.69,-1.69},{10,6.69,-1.69},6.51,6.51,Gunmetal,24);
            for(int s:{-1,1})
            {
                tube({10,s*6.4,-1.69},{10,s*7.37,-1.69},6.68,6.48,f.rail,24);
                tube({10,s*7.31,-1.69},{10,s*7.62,-1.69},5.48,5.38,Seal,24,4.46);
                tube({10,s*7.61,-1.69},{10,s*7.91,-1.69},4.75,4.67,trim,24,4.43);
                tube({10,s*7.29,-1.69},{10,s*7.95,-1.69},2.92,2.78,Iron,12);
            }
            bolt(10,-1.69,7.98,1.34);
            slab(7.16,12.73,2,4.51,2.68,Iron);
        }
        else if(energy)
        {
            tube({9.36,0,-8.71},{9.36,0,4.21},3.12,3.12,f.glow,20);
            for(double z:{-8.98,-6.95,-1.44,2.05})
                tube({9.36,0,z},{9.36,0,z+1.62},3.59,3.61,z==-6.95?trim:Iron,16);
            slab(6.11,7.62,-8.33,3.12,2.43,Gunmetal);
            slab(11.44,12.78,-8.33,3.12,2.56,Gunmetal);
        }
        else
        {
            double low=shortArm?-6.34:kind==2?-7.2:-10.44;
            double offset=p.clip==1?3.9:p.clip==3?-1.48:0;
            const double w=shortArm?2.09:2.55;
            plate({{7.1,4.74},{12.55,4.74},{12.55+offset,low},{7.1+offset,low}},w,Gunmetal,.39);
            for(int s:{-1,1})for(int i=0;i<3;++i)
                brace(8.06+i*1.5+offset*.13,2.55,8.06+i*1.5+offset*.91,low+1.16,.41,.19,
                    i==1 && p.clip==3?f.glow:Iron,w*s);
            slab(6.65+offset,13+offset,low-.51,low+1.17,w+.39,f.rail,.41);
            stripe(7.34+offset,12.04+offset,low+.25,.38,w+.41,f.mark);
        }
    }
    void modulePanel(double a,double b,double low,double top,double half,Color col,double cut,double y=0)
    {
        if(high) slab(a,b,low,top,half,col,cut,y);
        else plate({{a,low},{b,low},{b,top},{a,top}},half,col,0.,y);
    }
    // Decorative game attachments. All positions are in the same authored
    // coordinates as the parent mesh. Retain the original effects socket.
    void furniture(const Rack& kit)
    {
        const bool rotary=kind==5;
        const double z=rotary?-18.:10.7;
        const double hub=rotary?10.:4.63;
        const int facets=high?14:8;
        if(const auto& sight=kit[1])
        {
            const double level=rotary?-2.8:15.74;
            const double y=rotary?0.:3.52;
            modulePanel(hub-2.6,hub+2.55,level-.85,level+1.15,rotary?2.16:1.75,Iron,.45,y*.77);
            const double span=3.12+sight.size();
            ring(hub-span,hub+span,level+1.66,1.45,Seal,0,y,facets);
            ring(hub-1.6,hub-.64,level+1.66,1.64,sight.accent(),0,y,facets);
            ring(hub+span-.11,hub+span+.15,level+1.66,1.1,f.glow,0,y,facets);
        }
        if(const auto& gripMod=kit[4])
        {
            if(rotary)
            {
                for(int sign:{-1,1})
                    tube({0,6.7*sign,0},{0,(8.4+gripMod.size())*sign,0},2.79,2.88,gripMod.accent(),facets);
            }
            else
            {
                modulePanel(-5.84,1.98,-8.6-gripMod.size(),-7.5,2.9,Iron,.41);
                modulePanel(-5.17,1.14,-8.47,-7.96,2.98,gripMod.accent(),.16);
            }
        }
        const double fore=rotary?23.:shortArm?19.:tip*.57;
        if(const auto& support=kit[6])
        {
            // Stowed stabilisers stay close to the housing in first person.
            const double rest=rotary?-33.:kind==3?4.:6.;
            const double width=rotary?4.8:2.74;
            modulePanel(fore-1.4,fore+1.28,rest-1.73,rest+3.4,width+.92,Iron,.39);
            for(int s:{-1,1})
            {
                const double x=fore-(rotary?11.:6.)-support.size();
                ring(x,fore,rest-1.1,.82,Alloy,0,s*width,facets);
                ring(x-.25,x+1.18,rest-1.1,1.06,support.accent(),0,s*width,facets);
            }
        }
        for(int slot:{7,9})
        {
            const auto& opticMod=kit[slot];
            if(!opticMod) continue;
            const double sign=slot==7?1.:-1.;
            const double y=(rotary?16.44:5.48)*sign;
            const double level=z+(rotary?2.36:0.);
            const double start=rotary?11.:fore-2.8;
            const double end=start+5.73+opticMod.size();
            const double radius=slot==7?1.12:1.63;
            modulePanel(start,end-.96,level-1.15,level+1.15,1.6,Iron,.44,y-sign*1.63);
            ring(start,end,level,radius,Gunmetal,0,y,facets);
            ring(end-1.4,end-.6,level,radius+.18,opticMod.accent(),0,y,facets);
            ring(end-.04,end+.22,level,radius*.73,slot==7?Stop:0xCEF5FA,0,y,facets);
        }
        if(const auto& stockMod=kit[8])
        {
            if(rotary)
            {
                ring(-22.8-stockMod.size(),-20.5,z,8.4,Iron,0,0,facets);
                ring(-22.3,-21.58,z,8.72,stockMod.accent(),0,0,facets);
            }
            else
            {
                const double butt=shortArm?-12.5:-19.1;
                modulePanel(butt-1.65-stockMod.size(),butt+.1,1.6,12.34,3.8,Seal,.56);
                modulePanel(butt-1.24,butt-.38,3.29,11.3,3.97,stockMod.accent(),.28);
            }
        }
        if(const auto& mount=kit[10])
        {
            const double level=rotary?-8.1:12.96;
            const double y=rotary?11.8:4.02;
            const double centre=rotary?6.2:11.2;
            const int count=3+mount.model%4;
            for(int s:{-1,1})
            {
                modulePanel(centre-3.1,centre+4.,level-1.,level+.9,1.23,Iron,.33,s*y);
                for(int i=0;i<count;++i)
                {
                    const double x=centre-2.66+6.*i/count;
                    modulePanel(x,x+.76,level-.76,level+.7,.35,i==0?mount.accent():Alloy,.21,s*(y+1.39));
                }
            }
        }
    }
    void collars(const Rack& kit)
    {
        const bool rotary=kind==5;
        const double level=rotary?-18.:10.7;
        const int n=high?18:10;
        for(int slot:{2,5})
        {
            const auto& m=kit[slot];
            if(!m) continue;
            const double x=slot==5?tip-.24:tip-5.8;
            const double radius=rotary?14.12:slot==5?4.28:3.88;
            const double length=(slot==5?3.9:2.25)+m.size();
            const double bore=rotary?12.2:1.66;
            ring(x-length,x,level,radius,slot==5?Seal:Alloy,bore,0,n);
            ring(x-length+.18,x-length+.94,level,radius+.26,m.accent(),radius-.5,0,n);
        }
    }
    void baseplate(const Accessory& mag)
    {
        if(kind==5)
        {
            modulePanel(-7.12,11.41,-31.12-mag.size(),-29.44,6.55,Iron,.47,-23.41);
            modulePanel(-6.51,10.8,-30.68,-30.09,6.6,mag.accent(),.19,-23.41);
        }
        else if(p.clip==2)
        {
            for(int s:{-1,1})
                tube({10,s*7.37,-1.69},{10,s*(8.18+mag.size()),-1.69},6.06,5.86,
                    mag.accent(),high?18:10,5.15);
        }
        else
        {
            const double low=energy?-8.98:shortArm?-6.34:kind==2?-7.2:-10.44;
            const double offset=energy?-.44:p.clip==1?3.9:p.clip==3?-1.48:0;
            const double half=energy?3.55:shortArm?2.71:3.22;
            modulePanel(6.32+offset,13.3+offset,low-1.65-mag.size(),low+.12,half,Iron,.42);
            modulePanel(6.65+offset,13.+offset,low-1.41,low-.71,half+.15,mag.accent(),.21);
        }
    }
    #include "FrontierArmsDetail.inl"
    void assemble(const Rack* kit=nullptr)
    {
        switch(kind)
        {
        case 4:pistol();break;
        case 5:heavy();break;
        case 6:launcher();break;
        default:longGun();break;
        }
        housingFinish();
        if(kit)
        {
            furniture(*kit);
            if(kind!=5) collars(*kit);
        }
        out.rotorStart=unsigned(out.indices.size());
        if(kind==5){rotor();rotorFinish();}
        if(kit && kind==5) collars(*kit);
        out.feedStart=unsigned(out.indices.size());
        feed();
        feedFinish();
        if(kit && (*kit)[3]) baseplate((*kit)[3]);
    }
};
inline Mesh Build(const std::string& id,int kind,int rarity,bool detail=true,int livery=0,int stars=0,
    const Rack* kit=nullptr)
{
    const auto* design=FrontierArsenal::Find(id.c_str());
    if(!design || design->Kind!=kind || rarity<0 || rarity>5)return {};
    Sculpt model(kind,design->Style,rarity,detail,livery,std::clamp(stars,0,5));
    model.assemble(kit);
    return std::move(model.out);
}
}
