#pragma once

#include <cmath>
#include <cstdint>
#include <initializer_list>

// Breacher is skinned by 19 individually batched rigid bodies. Coordinates are
// in joint space, cm, +X forward. The same builder emits game and portrait LODs.
namespace FrontierBreacher
{
using Paint=std::uint32_t;
constexpr Paint Seal=0x10161B, Ink=0x172125, Fabric=0x283237, Nylon=0x394244,
    Black=0x202B30, Rail=0x39454C, Edge=0x747B7B, Alloy=0xADB5B4, Petrol=0x29484B,
    Deep=0x203439, Face=0x41565A, Ivory=0xDDCFAB, Gold=0xF5AE21, Ember=0xFF5103,
    Warm=0xFFAC26, Light=0xFFF2A0, Crimson=0xC22919, Brass=0xCA9651;

struct P
{
    double x,y,z;
    P operator+(P b) const {return {x+b.x,y+b.y,z+b.z};}
    P operator-(P b) const {return {x-b.x,y-b.y,z-b.z};}
    P operator*(double k) const {return {x*k,y*k,z*k};}
    double dot(P b) const {return x*b.x+y*b.y+z*b.z;}
    P cross(P b) const {return {y*b.z-z*b.y,z*b.x-x*b.z,x*b.y-y*b.x};}
    P unit() const {return *this*(1./std::sqrt(x*x+y*y+z*z));}
};
constexpr P X{1,0,0}, Y{0,1,0}, Z{0,0,1};

inline Paint tint(Paint p,double k)
{
    auto channel=[&](int shift)
    {
        const auto n=Paint(((p>>shift)&255)*k);
        return (n>255?Paint(255):n)<<shift;
    };
    return channel(16)|channel(8)|channel(0);
}

struct Paints
{
    Paint helmet=Petrol, chest=Petrol, boots=Deep, gloves=Deep, legs=Face, pack=Deep;
    Paint trim[6]={};
};

// Joint-local contact shading is evaluated once at mesh creation. A plate
// blocks the ambient hemisphere in proportion to its rise above the sample
// plane and its distance. Restricting this to the rigid joint keeps shadows
// from remaining on an adjacent limb after it moves away.
struct Shelter
{
    struct Volume { P centre,u,v,w,half; double reach2; };
    static constexpr int Capacity=64;
    Volume boxes[Capacity];
    int count=0;
    void add(P o,P u,P v,P w,P half)
    {
        if(count==Capacity) return;
        const double reach=std::sqrt(half.dot(half))+7.;
        boxes[count++]={o,u,v,w,half,reach*reach};
    }
    double light(P p,P n) const
    {
        auto excess=[](double t,double h){return t>h?t-h:t<-h?t+h:0.;};
        double deepest=0.,secondary=0.;
        for(int i=0;i<count;i++)
        {
            const auto& b=boxes[i];
            const P d=b.centre-p;
            if(d.dot(d)>b.reach2)continue;
            const double x=excess(d.dot(b.u),b.half.x);
            const double y=excess(d.dot(b.v),b.half.y);
            const double z=excess(d.dot(b.w),b.half.z);
            const double d2=x*x+y*y+z*z;
            // Inside the enclosing solid, including its own bevel, or too far.
            if(d2<.009 || d2>=49.)continue;
            const P facing{n.dot(b.u),n.dot(b.v),n.dot(b.w)};
            const double rise=d.dot(n)+b.half.dot({std::abs(facing.x),std::abs(facing.y),std::abs(facing.z)});
            if(rise<=.12)continue;
            const double distance=std::sqrt(d2);
            const double towards=(facing.x*x+facing.y*y+facing.z*z)/distance;
            const double arc=rise/(rise+distance+.36);
            const double value=(.63+.37*towards)*arc*(1.-distance/7.);
            if(value>deepest) {secondary=deepest;deepest=value;}
            else if(value>secondary) secondary=value;
        }
        return 1.-.56*deepest-.18*secondary;
    }
};

// Writer contract: vertex(position,normal,sRGB) -> index, tri(a,b,c), visor(on).
template<typename Writer>
struct Suit
{
    Writer& mesh;
    const Paints& kit;
    bool detail;
    Shelter shade{};
    void quad(P a,P b,P c,P d,Paint p,double top=1.)
    {
        const P n=(b-a).cross(d-a).unit();
        auto i=mesh.vertex(a,n,p), j=mesh.vertex(b,n,p);
        auto k=mesh.vertex(c,n,tint(p,top)), l=mesh.vertex(d,n,tint(p,top));
        mesh.tri(i,j,k);
        mesh.tri(i,k,l);
    }

    // Clipped-corner panel with two independent bevels. U and V are the
    // local face axes. All six surfaces are present, including hidden backs.
    void panel(P o,P size,Paint p,double radius,P u=X,P v=Y)
    {
        const P w=u.cross(v);
        const double a=size.x*.5,b=size.y*.5,h=size.z*.5;
        const double small=a<b?a:b;
        const double r=radius<.86*small?radius:.86*small;
        const double f=.4*r<.72*h?.4*r:.72*h;
        const bool bevel=detail || small>3.;
        if(small>=2.2 && h>=.62) shade.add(o,u,v,w,{a,b,h});
        P rims[4][8];
        for(int i=0;i<4;i++)
        {
            const bool cap=i==0 || i==3;
            const double s=cap&&bevel?f:0;
            const double c=r-s*.52;
            const double x=a-s, y=b-s;
            const P centre=o+w*((i<2?-1.:1.)*(h-(cap?0.:f)));
            P* ring=rims[i];
            ring[0]=centre+u*(x-c)-v*y;
            ring[1]=centre+u*x-v*(y-c);
            ring[2]=centre+u*x+v*(y-c);
            ring[3]=centre+u*(x-c)+v*y;
            ring[4]=centre-u*(x-c)+v*y;
            ring[5]=centre-u*x+v*(y-c);
            ring[6]=centre-u*x-v*(y-c);
            ring[7]=centre-u*(x-c)-v*y;
        }
        for(int i=0;i<8;i++)
        {
            const int j=(i+1)%8;
            if(bevel)
            {
                quad(rims[0][i],rims[0][j],rims[1][j],rims[1][i],tint(p,.76),1.18);
                quad(rims[1][i],rims[1][j],rims[2][j],rims[2][i],tint(p,.87),1.12);
                // Narrow planes facing out into the light wear fastest.
                const double scuff=small>3. ? .087*(u.z*(i-3.5)*.24+v.z*(i>3?.65:-.65))+.038*(i%3):0.;
                quad(rims[2][i],rims[2][j],rims[3][j],rims[3][i],tint(p,1.11+scuff),1.15);
            }
            else quad(rims[0][i],rims[0][j],rims[3][j],rims[3][i],tint(p,.84),1.23);
        }
        // A shared centre on broad plates lets contact shadows fade inward.
        if(small>=4.5)
        {
            for(int sideIndex:{0,3})
            {
                const P n=sideIndex?w:w*(-1.);
                const Paint face=sideIndex?p:tint(p,.86);
                const auto centre=mesh.vertex(o+n*h,n,tint(face,1.04));
                for(int i=0;i<8;i++)
                {
                    const P a0=rims[sideIndex][sideIndex?i:(i+1)%8];
                    const P b0=rims[sideIndex][sideIndex?(i+1)%8:i];
                    const auto a1=mesh.vertex(a0,n,tint(face,.91+.045*(a0.z-o.z)/(a+b)));
                    const auto b1=mesh.vertex(b0,n,tint(face,.91+.045*(b0.z-o.z)/(a+b)));
                    mesh.tri(centre,a1,b1);
                }
            }
        }
        else for(int i=0;i<3;i++)
        {
            const int a1=1+2*i;
            quad(rims[0][0],rims[0][a1+2],rims[0][a1+1],rims[0][a1],tint(p,.82));
            quad(rims[3][0],rims[3][a1],rims[3][a1+1],rims[3][a1+2],p);
        }
        // Paint lost along exposed seams. The thin cuts follow the clipped
        // edge on both sides, so wear stays registered on moving plates.
        if(detail && small>=4.8 && p!=Seal && p!=Fabric && p!=Nylon)
        {
            std::uint32_t seed=std::uint32_t(30000+o.x*17.+o.y*93.+o.z*31.);
            auto noise=[&]() {seed=1664525u*seed+1013904223u;return (seed>>16)*(1./65536.);};
            for(int sideIndex:{0,3})
            {
                const P n=sideIndex?w:w*(-1.);
                for(int i=1;i<8;i+=2)
                {
                    if(noise()<.27) continue;
                    const P left=rims[sideIndex][sideIndex?i:(i+1)%8];
                    const P edge=rims[sideIndex][sideIndex?(i+1)%8:i]-left;
                    const P inset=n.cross(edge).unit();
                    const P start=left+edge*(.08+.54*noise())+n*.066;
                    const P cut=edge*(.10+.24*noise());
                    const double width=.08+.21*noise();
                    quad(start,start+cut,start+cut*.69+inset*width,start+cut*.14+inset*(width*.53),
                         noise()<.58?Edge:Alloy,.82);
                    const P p0=start+cut*.53+inset*(.18+width);
                    quad(p0,p0+cut*.46,p0+cut*.83+inset*.2,p0+cut*.51+inset*.21,Rail);
                }
            }
        }
    }

    void front(P o,double width,double height,double depth,Paint p,double r,double deg=0.)
    {
        const double c=std::cos(deg*.01745329252),s=std::sin(deg*.01745329252);
        panel(o,{width,height,depth},p,r,{0,c,s},{0,-s,c});
    }
    void side(P o,double width,double height,double depth,Paint p,double r,double deg=0.)
    {
        const double c=std::cos(deg*.01745329252),s=std::sin(deg*.01745329252);
        panel(o,{width,height,depth},p,r,{c,0,s},{s,0,-c});
    }

    // Elliptical sections with independent centres, radii and ring colours.
    struct Ring { P origin; double rx,ry; Paint c; };
    void skin(std::initializer_list<Ring> path,int segments=16,P u=X,P v=Y)
    {
        const int steps=detail ? segments:(segments>10?segments*2/3:segments);
        const Ring* first=path.begin();
        const Ring* last=path.end()-1;
        const P axis=u.cross(v);
        // Inscribe smaller volumes in large cloth folds, hoses and joints.
        // Avoid counting the tiny fasteners as separate occluders.
        for(auto ring=first;ring!=last;++ring)
        {
            const auto next=ring+1;
            const double half=.5*(next->origin-ring->origin).dot(axis);
            if(half>.54 && ring->rx>=3.3 && ring->ry>=3.3)
                shade.add((ring->origin+next->origin)*.5,u,v,axis,
                    {.32*(ring->rx+next->rx),.32*(ring->ry+next->ry),half});
        }
        auto sample=[&](const Ring& r,double c,double s){return r.origin+u*(r.rx*c)+v*(r.ry*s);};
        auto lo=mesh.vertex(first->origin,axis*(-1.),first->c);
        auto hi=mesh.vertex(last->origin,axis,last->c);
        for(int i=0;i<steps;i++)
        {
            constexpr double circle=6.28318530718;
            const double c=std::cos(circle*i/steps),s=std::sin(circle*i/steps);
            const double d=std::cos(circle*(i+1)/steps),t=std::sin(circle*(i+1)/steps);
            auto i0=mesh.vertex(sample(*first,c,s),axis*(-1.),first->c);
            auto i1=mesh.vertex(sample(*first,d,t),axis*(-1.),first->c);
            auto i2=mesh.vertex(sample(*last,c,s),axis,last->c);
            auto i3=mesh.vertex(sample(*last,d,t),axis,last->c);
            mesh.tri(lo,i1,i0);
            mesh.tri(hi,i2,i3);
            for(auto a=first; a!=last;++a)
            {
                const auto b=a+1;
                const P left=sample(*a,c,s), right=sample(*a,d,t);
                const P topLeft=sample(*b,c,s), topRight=sample(*b,d,t);
                const P ln=(v*(a->ry*c)-u*(a->rx*s)).cross(topLeft-left).unit();
                const P rn=(v*(a->ry*d)-u*(a->rx*t)).cross(topRight-right).unit();
                auto p0=mesh.vertex(left,ln,a->c), p1=mesh.vertex(right,rn,a->c);
                auto p2=mesh.vertex(topRight,rn,b->c),p3=mesh.vertex(topLeft,ln,b->c);
                mesh.tri(p0,p1,p2);
                mesh.tri(p0,p2,p3);
            }
        }
    }
    void tube(P a,P b,double r,Paint p,int n=10)
    {
        const P w=(b-a).unit();
        const P u=w.cross(std::abs(w.z)>.88?Y:Z).unit();
        skin({{a,r,r,tint(p,.84)},{b,r,r,p}},n,u,w.cross(u));
    }
    void bolt(P q,P n,double r=.48)
    {
        if(!detail) return;
        tube(q-n*.18,q+n*.1,r*1.35,Seal,8);
        tube(q+n*.08,q+n*.23,r,Edge,6);
        tube(q+n*.22,q+n*.24,r*.54,Black,6);
    }
    void rivet(P q,P n,Paint p)
    {
        tube(q-n*.42,q+n*.25,1.59,Black,12);
        tube(q+n*.24,q+n*.52,1.26,p,10);
        bolt(q+n*.54,n,.59);
    }

    // Three faceted strips arc round the face, so the amber visor keeps its
    // wrap and casts a narrow silhouette even in the overhead camera.
    void head()
    {
        skin({{{0,0,-8},12,12,Seal},{{0,0,3},13.9,13.8,Fabric},{{-1,0,8},15,14,Black},
              {{-.8,0,20},16,15,Black},{{-2,0,27},14,13,kit.helmet},{{-2,0,31},8,9,kit.helmet}},20);
        for(double z:{-1.,1.,3.}) tube({0,0,z},{0,0,z+1.15},14.3,Black,16);
        // Raked brow and impact rib.
        panel({.5,0,23.2},{35,30,7},Black,5.1,{.963,0,-.269},Y);
        panel({0,0,25},{37,31,8.2},kit.helmet,5.7,{.963,0,-.269},Y);
        panel({-1.6,0,29.3},{25,23,5.5},kit.helmet,5.2,{.99,0,-.14},Y);
        panel({.4,0,31.4},{21,7.6,3},Seal,1.3,{.989,0,-.148},Y);
        panel({.8,0,32.1},{19,6.6,2.7},Rail,1.5,{.989,0,-.148},Y);
        panel({12.5,0,26.8},{9,6.5,3.8},Rail,1.5,{.77,0,-.638},Y);
        panel({15.3,0,24.1},{3.6,4.2,2.4},Black,.8,{.77,0,-.638},Y);
        panel({-7.5,0,34},{3.7,5.1,1.3},Black,.6);
        for(double s:{-1.,1.})
        {
            // Centre to temple continuous eye slit, with dark lip and
            // separate specular edge. The hue darkens towards the earpiece.
            for(int i=0;i<2;++i)
            {
                const P base=i?P{16.9,s*7.7,16.3}:P{18.1,0,16.3};
                const P stop=i?P{9.3,s*13.8,17.4}:P{16.9,s*7.7,16.3};
                const P a=s<0?stop:base, b=s<0?base:stop;
                const P n=(b-a).cross(Z).unit();
                quad(a-Z*4.2,b-Z*4.2,b+Z*3.1,a+Z*3.1,Seal);
                quad(a+n*.21-Z*1.73,b+n*.21-Z*1.73,b+n*.21+Z*1.41,a+n*.21+Z*1.41,
                     i?0xBF4F09:0xFF850C,.68);
                mesh.visor(true);
                quad(a+n*.255-Z*1.31,b+n*.255-Z*1.31,b+n*.255+Z*.45,a+n*.255+Z*.45,i?Ember:Warm);
                mesh.visor(false);
            }
            side({-1,14.4*s,15},13,16,5.5,Seal,3.8,-14);
            side({-.7,16.4*s,15},10,13,4.5,kit.helmet,2.8,-14);
            side({-.7,18.55*s,15},6.6,9,1.1,Rail,1.7,-14);
            side({-3,15.2*s,22.9},14,3.2,2,Edge,.8,-14);
            rivet({4.,15.4*s,23.55},Y*s,Black);
            // Carbon breathing seals, ceramic cheek and hinged mandible.
            const P tangent={-.57*s,.822,0};
            panel({12.7,s*10.4,9.3},{12.7,8.,6.2},Seal,2.,tangent,Z);
            panel({14.6,s*10.4,10.4},{13.6,5.6,4.3},Ivory,1.5,tangent,Z);
            front({17.6,s*6.86,6.7},4.75,10.9,4.1,Ivory,1.27,-21*s);
            bolt({19.68,s*5.96,4.3},X,.67);
            bolt({16.2,s*12.23,11},X,.54);
            tube({6.2,9.6*s,5.5},{.7,12.9*s,12.2},1.66,Seal);
            tube({6.3,9.8*s,5.1},{5.4,10.5*s,6.2},1.82,Rail);
            if(detail) for(int i=0;i<3;i++)
                side({-11.4,s*12.6,13.+i*2.7},7.6,1.44,.9,Rail,.37,-14);
        }
        front({16.2,0,6.4},13.4,14.5,9,Black,3.1);
        front({20.6,0,6.2},9.9,10.9,1.5,Rail,1.5);
        front({21.3,0,6.3},8.9,9.9,1.1,Seal,1.4);
        for(int i=-2;i<=2;++i)
            front({22.,i*1.55,6.3},.84,8.3,.99,i?Rail:Black,.22);
        // Recessed rear head cradle and two exterior locking bolts.
        front({-15.56,0,13.4},18.5,10.5,4.2,Black,2.64);
        front({-17.,0,14.4},13.8,7.8,3.2,kit.helmet,1.3);
        front({-18.76,0,14.5},7.5,2.15,.84,Seal,.54);
        for(double s:{-1.,1.}) bolt({-18.7,5.21*s,14.3},X*(-1.),.56);
        if(detail)
        {
            for(double s:{-1.,1.})
            {
                for(int j=0;j<4;++j)
                    panel({-7.5+2.55*j,s*7.6,33.05-.36*j},{1.59,3.8,.7},Seal,.28,{.99,0,-.14},Y);
                side({-9.16,15.92*s,17.1},5.7,7.3,1.9,Black,1.1,-13.);
                bolt({-9.16,16.9*s,17.1},Y*s,.91);
            }
        }
        if(kit.trim[0]) panel({1.8,0,33.6},{2.5,5.,.53},kit.trim[0],.28);
    }
    void pack()
    {
        // Counterweight and a segmented spine, readable from the top camera.
        front({-18.5,0,20},37,46,16,Seal,4.8);
        front({-23.4,0,22.2},35,42,11,kit.pack,5.3);
        front({-28.6,0,23},21,32,4,Black,3.1);
        front({-30.5,0,23},15.3,27,3,Seal,2.4);
        for(int i=0;i<7;i++)
            front({-32.1,0,16.+2.68*i},13.,1.4,1.1,i==6?Warm:Rail,.44);
        for(double s:{-1.,1.})
        {
            front({-28.4,13.8*s,22.1},5.7,38,5.6,kit.pack,1.54);
            for(double z:{10.6,33.7}) front({-31.4,13.8*s,z},5.8,2,1.2,Edge,.38);
            tube({-20,18*s,5},{-20,18*s,33},4.4,Black,12);
            for(double z:{7.,26.})tube({-20,18*s,z},{-20,18*s,z+3.1},4.7,Rail);
            panel({-22.3,s*10.2,43.8},{7.,6.1,2.4},kit.trim[5]?kit.trim[5]:Gold,.7);
            rivet({-31.28,13.8*s,20},X*(-1.),Rail);
        }
        front({-31.3,0,6.32},18.7,3.5,2.5,Black,.65);
        front({-32.7,0,6.32},14.,1.33,.75,kit.trim[5]?kit.trim[5]:Ember,.25);
        tube({-22.,16.8,37},{-23.9,17.2,52.},.7,Seal);
        tube({-23.86,17.2,51.},{-23.95,17.2,52.6},.84,Gold);
        if(detail)
        {
            // External shoulder harness and loops of shielded cable.
            for(double s:{-1.,1.})
            {
                const P h{-31.5,s*9.5,31.8};
                const P b{-34.,s*10.4,15.2};
                const P c{-30.7,s*8.,9.2};
                tube(h,b,.87,Ink);
                tube(b,c,.87,Ink);
                tube(h,h+(b-h)*.16,1.34,Rail);
                tube(c,c+(b-c)*.39,1.27,Rail);
                for(double z:{8.4,35.6}) bolt({-31.72,s*14.,z},X*(-1.),.6);
                for(int i=0;i<4;i++)
                    front({-32.5,s*13.8,13.2+i*1.25},3.4,.74,.46,i==3?Gold:Rail,.24);
            }
            panel({-21.1,0,44.1},{6.7,11.,3.8},Black,1.32);
            panel({-21.1,0,45.9},{3.1,9.3,.96},Rail,.53);
        }
    }

    void chest()
    {
        skin({{{0,0,-15},13.,17.,Black},{{0,0,-2},14.,20.,Fabric},
              {{0,0,22},17.,27.,Nylon},{{0,0,33},16.,28.,Fabric},
              {{-1,0,39},15.,21.,Seal},{{0,0,42},12.,13.,Seal}},20);
        // Reinforced collar and shock-absorbing abdominal bands.
        skin({{{-3,0,35},17.,24.,Seal},{{-3,0,39},19.,23.4,kit.chest},
              {{-3,0,43.4},19.,22.,kit.chest},{{-3,0,44.9},17.,20.,Rail}},20);
        // A high fixed gorget leaves the visor free to turn. Each shoulder
        // floats over a sloped bridge on the torso, masking the rotary joint.
        front({-14.2,0,43.3},39.,15.4,8.5,Black,3.8);
        front({-15.5,0,44.2},37.4,14.4,8.,kit.chest,3.3);
        for(double s:{-1.,1.})
        {
            const P slope=P{0,.9444,-.329*s}.unit();
            panel({-1.,24.5*s,37.9},{29.4,22.6,14.},Black,4.2,X,slope);
            panel({-.6,24.*s,42.4},{30.8,20.1,7.4},kit.chest,3.4,X,slope);
            panel({-1.6,20.2*s,45.1},{26.8,7.6,7.4},Rail,2.4,X,slope);
            side({-4.1,s*18.6,46.3},24.8,11.,6.4,kit.chest,2.42,-11.);
            front({11.4,s*20.8,41.8},10.8,7.6,5.6,Black,1.4,-20.*s);
            front({14.2,s*20.8,41.8},7.8,5.3,1.9,Rail,1.1,-20.*s);
            bolt({15.3,s*20.8,41.8},X,.89);
        }
        for(int i=0;i<3;i++)
        {
            const double x=14.1+i*1.47;
            front({x,0,-7.+i*8.6},24.+4*i,11.8,7.7,Black,3.95);
            front({x+2.6,0,-6.+i*8.6},20.2+4*i,10.,4.7,i?kit.chest:Rail,2.55);
        }
        front({13.8,0,27.2},40.4,22,10.,Black,5.1);
        front({16.,0,27.7},39.,18.1,9.4,kit.chest,5.5);
        front({19.5,0,25.9},22.8,14.9,6.2,kit.chest,3.9);
        front({21.6,0,35.6},14.,2.,2.,Seal,.54);
        if(kit.trim[1]) front({22.7,0,25.1},11.7,1.56,1.12,kit.trim[1],.4);
        for(double s:{-1.,1.})
        {
            front({14.1,20.55*s,25},6.2,35.7,6.9,Fabric,1.4,-12*s);
            panel({-.6,22.*s,39.6},{32.,7.1,4.6},Fabric,1.9);
            front({17.5,21.2*s,30},7.6,5.,2.8,Edge,.83,-12*s);
            front({18.4,21.2*s,30},5.84,2.1,1.38,Seal,.56,-12*s);
            for(int i=0;i<3;i++)
                side({-1.,s*22.,3.+i*6.3},25,4.8,5.8,i==1?Black:Fabric,1.1);
            front({11.3,s*19.7,1.9},9.6,12.7,11.5,Nylon,1.85);
            front({16.7,s*19.7,3},4.3,10.,2.7,Fabric,.78);
            front({17.7,s*19.7,2},3.7,3.92,1.7,Black,.65);
            bolt({22.62,7.9*s,29.5},X,.62);
            bolt({20.6,15.*s,31.6},X,.56);
        }
        // Five slanted scarlet shotshells in a stitched loop, brass heads up.
        front({19.2,-11.8,16.},21.7,11.9,7.6,Seal,1.37,16.);
        const P up{0,-.276,.961};
        for(int i=-2;i<=2;i++)
        {
            const P q={23.94,-11.8+3.57*i,16.+1.03*i};
            tube(q-up*5.5,q+up*4.12,1.59,Crimson,12);
            tube(q+up*3.8,q+up*5.47,1.61,Brass,12);
            tube(q+up*5.4,q+up*5.76,1.77,Brass,12);
            tube(q-up*1.59,q+up*1.46,1.81,Fabric,12);
            if(detail)
            {
                tube(q+up*5.76,q+up*5.92,.52,Edge,8);
                tube(q-up*5.55,q-up*5.25,1.63,0x971F11,12);
            }
        }
        pack();
    }

    void belt()
    {
        skin({{{0,0,-15},12,16,Seal},{{0,0,-7},15,21.,Fabric},{{0,0,7},17,24.,Black},
             {{0,0,17},13.,20.,Fabric}},18);
        skin({{{0,0,1.3},17.,24.6,Black},{{0,0,4.9},18.3,25.8,Nylon},{{0,0,9.8},17.7,25.5,Fabric}},20);
        front({17.2,0,-3.96},20.5,23.,8.,Seal,5.);
        front({20.,0,-3.26},18.9,18.5,5.,kit.legs,4.5);
        front({20.6,0,6.5},12.,6.2,5.4,Rail,1.25);
        front({23.6,0,6.5},7.9,3.8,1.1,Black,.73);
        for(double s:{-1.,1.})
        {
            front({15.,s*15.3,3.7},9.4,13.5,11.,Fabric,1.26);
            front({19.6,s*15.3,5.5},9.6,7.8,4.3,Nylon,1.1);
            front({21.7,s*15.3,4.6},3.7,10.,1.53,Black,.49);
            front({-15.,s*8.4,4.},14.6,14.,8.,Nylon,1.55);
            front({-19.,s*8.4,3.8},4.1,13.,1.54,Black,.61);
        }
    }

    void pauldron(double s)
    {
        const double r=s<0?16.:13.;
        skin({{{0,s*7,-35},7.8,7.8,Black},{{0,s*5.2,-28},8.9,8.7,Fabric},
              {{0,s*4,-18},10,10,Nylon},{{0,s,-7},11,11,Fabric},{{0,0,5},10,10,Black}},14);
        for(int i=0;i<4;i++) tube({0,s*4.6,-29.+i*2.7},{0,s*4.32,-27.9+i*2.7},9.17,Fabric,12);
        if(detail)
        {
            // Flexible coupling is visible when the support arm rises.
            for(int i=0;i<4;i++)
            {
                const double z=-30.+3.88*i;
                tube({0,s*5.2,z},{0,s*5.2,z+1.07},9.36+i*.29,Ink,16);
            }
            side({-2.,s*14.1,-23.},10.8,11.3,3.4,Black,1.73);
            side({-2.,s*15.95,-22.3},8.,6.2,1.5,Rail,1.5);
            bolt({-2.,s*16.8,-22.3},Y*s,.82);
            front({-9.1,s*5.2,-22.7},9.5,13.8,3.8,kit.chest,2.4,-5.*s);
            for(double z:{-25.,-22.,-19.}) front({-11.24,s*5.2,z},6.9,1.54,.77,Black,.3,-5.*s);
        }
        // Under the shell the floating lower lame overlaps the upper arm.
        panel({.7,s*7.,-11.},{26,19,12},Black,4.2);
        side({1.,s*14.5,-11.},22,13,6.1,Rail,3.,-4.);
        side({1.,s*17.27,-11.5},18,9,2.4,Deep,2.1,-4.);
        panel({.9,s*2.7,0},{2*r+1.,26.5,23.},Rail,5.7);
        panel({.9,s*2.9,4.7},{2*r+1.6,27.8,18.5},Face,6.);
        side({1.,s*15.3,1.9},r*1.95,23.7,8.,Black,4.3);
        side({1.,s*18.,2.7},r*1.93,22.4,5.1,kit.chest,4.2);
        front({r-.45,s*7.7,2.2},19.,21.3,6.2,kit.chest,4.4,s*5);
        panel({1.2,s*8.6,13.4},{16.5,13.,4.1},Black,2.8);
        panel({1.2,s*9.4,15.}, {14.,10.,2.8},kit.chest,2.);
        if(s<0)
        {
            // The broad left shield carries a paired slash around the corner.
            for(double z:{-1.6,5.73})
            {
                side({1.,-20.65,z},21.8,3.54,.48,Gold,.49,23.);
                front({r+2.7,-8.8,z+.87},13.2,3.48,.61,Gold,.45,23.);
            }
            for(double x:{-3.54,3.21})
                panel({x,-10.1,16.46},{2.92,8.7,.52},Gold,.39);
            if(detail) for(int i=0;i<9;++i)
            {
                const double x=std::fmod(13.71*i,17.)-7.5;
                const double z=((i&1)?-1.6:5.73)+.423*(x-1.)+.71*std::sin(i*4.51);
                const P h={x,-20.935,z};
                quad(h,h+P{.68,0,.2},h+P{.81,0,-.19},h+P{.46,0,-.12},i%3?Deep:Edge);
            }
        }
        else
        {
            // Hammer-shaped rescue unit marking on the right.
            side({2.,20.61,4.7},13.,2.97,.45,Ivory,.69);
            side({2.,20.61,-.77},2.91,8.54,.45,Ivory,.57);
            front({r+2.67,7.7,1.2},10.8,11.,1.2,Black,2.);
            for(double z:{-1.6,1.2,4.}) front({r+3.4,7.7,z},8.,1.32,.6,Rail,.33,-6.);
        }
        for(double x:{-1.,1.})
        {
            rivet({x*(r-5.8),s*20.52,x>0?-4.1:9.66},Y*s,Rail);
            bolt({r+2.69,s*8+x*5,9.3},X);
        }
    }

    void arm(double s)
    {
        skin({{{0,s*1.6,-31.2},6.6,6.6,Fabric},{{0,s*1.2,-12.1},9.4,8.8,Nylon},
              {{0,0,-2.},8.,8.,Seal},{{0,0,4.6},7.3,7.3,Black}},14);
        tube({0,-7.8,0},{0,7.8,0},8.72,Black,16);
        tube({0,s*7.6,0},{0,s*9.6,0},6.4,Rail,12);
        tube({0,s*9.5,0},{0,s*10.,0},4.52,Deep,12);
        rivet({0,s*10.,0},Y*s,Black);
        side({0,s*7.,-16.2},15.3,24.,7.,Black,3.4);
        side({0,s*9.,-16.7},13.9,22.6,5.7,kit.gloves,3.7);
        side({0,s*11.74,-16.9},8.8,16.,1.6,Rail,1.68);
        front({7.1,s*2.7,-16.8},13.,22.,5.,kit.gloves,3.1,-2.*s);
        front({9.6,s*2.5,-17.5},8.4,12.,1.22,Black,1.35);
        for(double z:{-21.,-18.,-15.}) front({10.3,s*2.5,z},6.,1.6,.68,Rail,.4,-5.*s);
        for(double z:{-27.9,-8.1})
        {
            tube({0,s*1.6,z},{0,s*1.6,z+2.2},z<-20?8.21:9.14,Black,14);
            bolt({9.68,s*2.7,z+(z<-20?3.7:-1.6)},X);
        }
        if(s<0)
        {
            side({0,-12.7,-16.6},7.4,13.6,2.,Seal,1.42);
            for(int i=0;i<4;i++)side({0,-13.7,-20.2+i*2.4},4.9,1.25,.78,
                i>2?Ember:kit.trim[3]?kit.trim[3]:Warm,.43);
        }
        else side({0,12.5,-16.2},3.28,12.,.81,kit.trim[3]?kit.trim[3]:Deep,.62);
    }

    void hand(double s,bool first)
    {
        // Glove and cuff share the wrist pivot. Individual phalanges wrap
        // around the grip and support handguard.
        tube({0,0,-3.6},{0,0,3.8},5.65,Seal,14);
        tube({0,0,-1.7},{0,0,1.6},6.32,Black,14);
        panel({0,0,-7.5},{10.7,9.2,13.7},Fabric,2.45);
        side({-.35,s*4.1,-7.1},10.4,10.3,3.4,kit.gloves,1.74);
        side({-.4,s*5.54,-6.8},8.1,6.9,1.4,Rail,1.34);
        for(int i=0;i<4;i++)
        {
            const double z=-3.85-i*2.67;
            panel({4.31,0,z},{4.7,10.,2.59},Black,.86);
            panel({2.85,-s*4.31,z},{5.4,3.57,2.51},Fabric,.76);
            side({4.48,s*4.39,z},3.47,2.16,1.68,Rail,.82);
            if(first)
            {
                panel({6.54,1.01*s,z},{1.31,6.1,2.2},kit.gloves,.44);
                for(double y:{-1.,2.}) panel({7.16,s*y,z},{.41,.84,1.46},Black,.13);
            }
        }
        side({-2.,-s*4.55,-4.8},7.63,3.4,4.,Black,.79,-31.);
        if(first)
        {
            skin({{{0,0,1.},6.9,6.9,Black},{{0,0,9},8.2,8.2,kit.gloves},
                {{0,0,28},10.,10.,Fabric},{{0,0,51},12.,12.,Fabric}},18);
            side({0,s*7.2,18.3},15.7,28.,7.,kit.gloves,2.97);
            side({0,s*10.51,16.6},8.4,17.6,2.42,Black,1.72);
            for(double z:{13.,16.,19.}) side({0,s*11.78,z},5.,1.4,.84,Warm,.31);
            for(double z:{5.,24.}) tube({0,0,z},{0,0,z+2.2},z<10?8.54:10.34,Black,16);
            front({8.1,0,15.4},14.6,19.5,5.,kit.gloves,2.6);
            front({10.3,0,15.4},11.,13.1,2.2,Ink,1.6);
            for(int i=0;i<4;++i)
                front({11.5,0,11.9+2.39*i},7.7,1.55,.8,i==1?Gold:Rail,.42,11.);
            for(double y:{-5.,5.})bolt({10.65,y,8.6},X,.63);
        }
    }

    void thigh(double s)
    {
        skin({{{0,s*2.18,-48},8.,8.,Black},{{0,s*2.05,-33},10.,9.9,Fabric},
              {{0,s*1.4,-12},13.,12.,Nylon},{{0,0,3.8},11.4,10.,Black}},16);
        for(double z:{-32.5,-17.5})
            tube({0,s*2.,z},{0,s*2.,z+4.4},z<-25?11.2:12.85,Black,14);
        front({10.3,s*1.4,-23.9},18.6,28.6,8.2,Black,4.3,5*s);
        front({12.2,s*1.3,-23.9},16.6,25.9,6.,kit.legs,3.6,5*s);
        front({14.8,s*1.3,-23.8},10.5,17.9,2.,Deep,2.1,5*s);
        front({15.84,s*1.,-29.},6.,1.76,.7,kit.trim[4]?kit.trim[4]:Edge,.45,5*s);
        side({-1.,s*12.7,-31.4},17.9,21.6,6.5,kit.legs,3.8,-7.);
        for(double z:{-25.3,-36.7}) bolt({-1.,s*16.,z},Y*s);
        if(detail)
        {
            for(int i=0;i<3;i++) front({15.96,1.36*s,-18.62-2.27*i},6.14,1.06,.64,Black,.34,5*s);
            for(double y:{-1.,1.}) bolt({15.3,s*1.4+5.23*y,-31.9},X,.47);
            side({-.64,s*15.98,-30.8},10.1,7.3,1.28,Black,1.36);
            side({-.64,s*16.76,-30.8},7.95,4.32,.93,Rail,.7);
        }
    }

    void shin(double s)
    {
        skin({{{0,.24*s,-47},7.,6.6,Black},{{-.5,0,-36},7.9,7.8,Fabric},
              {{-1.7,0,-12},10.6,10.1,Nylon},{{0,0,2},8.7,8.3,Seal}},16);
        tube({0,-9.,0},{0,9.,0},9.54,Black,16);
        tube({0,s*8,0},{0,s*10.6,0},7.,kit.legs,14);
        rivet({0,s*10.59,0},Y*s,Edge);
        front({8.1,0,-23.6},17.1,33.,7.1,Black,3.6);
        front({10.,0,-23.4},15.6,30.,6.38,kit.boots,3.9);
        front({12.6,0,-22.},10.2,20.,2.58,Rail,2.37);
        front({14.,0,-22.},3.7,16.,.64,kit.trim[2]?kit.trim[2]:Black,.65);
        front({9.8,0,-.6},22.8,21.,10.,Black,4.9);
        front({11.8,0,-.9},21.,18.7,9.,kit.legs,5.);
        for(int i=0;i<3;i++)front({16.36,0,-3.9+3.45*i},12.4,1.28,.8,i==1?Edge:Deep,.45);
        for(double z:{-35.,-15.})
            tube({-7.8,s*6.8,z},{-7.8,s*6.8,z+11.},2.16,Rail,10);
        tube({-7.8,s*6.8,-26.},{-7.8,s*6.8,-14.},1.59,Alloy,10);
        tube({0,0,-44.},{0,0,-37.4},9.4,Black,14);
    }

    void boot(double s)
    {
        panel({6.35,0,-12.5},{36.,20.95,5.9},Seal,3.73);
        for(int i=0;i<7;i++)
            panel({-8.3+i*4.88,0,-15.1},{4.16,18.2,2.22},Black,.84);
        panel({5.2,0,-6.7},{33.2,19.5,12.1},Fabric,3.36);
        panel({17.,0,-7.1},{14.,20.,9.2},kit.boots,2.53);
        panel({-5.3,0,-3.4},{12.7,20.2,14.4},kit.boots,2.35);
        tube({0,0,-4},{0,0,5},9.3,Black,14);
        for(int i=0;i<3;i++)
            panel({6.6+2.2*i,0,2.-i*1.81},{2.4,14.3,2.5},Nylon,.69,{.8,0,-.6},Y);
        side({.5,s*9.4,-5.7},14.6,7.2,2.6,Rail,1.4);
        bolt({2.,s*10.7,-5.7},Y*s);
        front({-11.47,0,-5.5},10.,1.63,.48,Ember,.32);
    }

    // Articulated belt pockets hang independently of the thighs. The lower
    // flap can lag the hinge during pivots without stretching its fastener.
    void satchel(double s,bool lower)
    {
        if(lower)
        {
            side({0,0,-2.8},16.7,10.5,8.4,Fabric,1.7);
            side({0,s*4.,-2.8},15.9,6.1,2.4,Nylon,1.44);
            side({0,s*5.4,-1.7},3.72,8.,1.,Black,.72);
            return;
        }
        side({0,0,-8.1},17.7,18.55,9.3,Fabric,2.);
        side({0,s*4.2,-3.8},18.1,10.3,3.5,Nylon,1.58);
        side({0,s*5.64,-8.7},4.6,14.7,1.8,Black,.65);
        side({0,s*6.7,-10.7},5.2,3.6,1.67,Rail,.74);
    }
    void joint(int id)
    {
        shade.count=0;
        const double s=id<11?-1.:1.;
        switch(id<11?id:id-8)
        {
            case 0:belt();break;
            case 1:chest();break;
            case 2:head();break;
            case 3:thigh(s);break;
            case 4:shin(s);break;
            case 5:boot(s);break;
            case 6:pauldron(s);break;
            case 7:arm(s);break;
            case 8:hand(s,false);break;
            case 9:satchel(s,false);break;
            case 10:satchel(s,true);break;
        }
    }
};
}
