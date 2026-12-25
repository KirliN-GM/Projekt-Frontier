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

    // Loft through rounded rectangular sections. The sections are expressed
    // on the joint axes so they can lean and taper independently. Bias the
    // cross section towards an ellipse for the softer inner garments.
    struct Section { P o; double a,b; Paint paint; double pitch=0.; };
    void mould(std::initializer_list<Section> sections,bool cloth=false,double phase=0.,bool caution=false)
    {
        const auto first=sections.begin(),last=sections.end()-1;
        const int steps=detail ? (cloth ? 16:20):12;
        auto curve=[cloth](double t)
        {
            const double arc=std::sqrt(std::abs(t));
            const double k=cloth?.30:.86;
            return t*(1.-k)+std::copysign(arc,t)*k;
        };
        auto point=[&](const Section& r,double t)
        {
            const double c=curve(std::cos(t)),s=curve(std::sin(t));
            P p=r.o+P{r.a*c,r.b*s,r.pitch*c};
            if(cloth && &r!=first && &r!=last)
            {
                // Folds wrap at a slight angle; the phase changes between layers.
                const double i=double(&r-first);
                const double ripple=.4*std::cos(3.*t+phase+.53*i)+.22*std::sin(5.*t-.78*i);
                p=p+P{c*ripple,s*ripple,.86*std::sin(t+phase+.57*i)+.33*std::cos(2.*t-.4*i)};
            }
            return p;
        };
        for(auto a=first;a<last;++a)
        {
            const auto& b=a[1];
            const double h=(b.o.z-a->o.z)*.5;
            if(h>.65 && a->a>=3.3 && a->b>=3.3)
                shade.add((a->o+b.o)*.5,X,Y,Z,{.34*(a->a+b.a),.34*(a->b+b.b),h});
        }
        const P bottom=P{first->pitch,0,-first->a}.unit();
        const P top=P{-last->pitch,0,last->a}.unit();
        const auto base=mesh.vertex(first->o,bottom,first->paint);
        const auto crown=mesh.vertex(last->o,top,last->paint);
        const double turn=6.283185307179586/steps;
        for(int i=0;i<steps;++i)
        {
            const double t=turn*i,d=i+1==steps?0.:turn*(i+1);
            mesh.tri(base,mesh.vertex(point(*first,d),bottom,first->paint),
                          mesh.vertex(point(*first,t),bottom,first->paint));
            mesh.tri(crown,mesh.vertex(point(*last,t),top,last->paint),
                           mesh.vertex(point(*last,d),top,last->paint));
            for(auto a=first;a<last;++a)
            {
                const auto& b=a[1];
                const P left=point(*a,t),right=point(*a,d),up=point(b,t),end=point(b,d);
                const P along=right-left;
                const P tangent=along.unit();
                const double blend=cloth?.92:.41;
                const P leftEdge=(left-point(*a,t-turn)).unit();
                const P rightEdge=(point(*a,d+turn)-right).unit();
                const P ln=(tangent+leftEdge*blend).cross(up-left).unit();
                const P rn=(tangent+rightEdge*blend).cross(end-right).unit();
                const double k=cloth?.92+.09*std::cos(3.*t+.43*a->o.z):.965+.035*std::sin(t*3.);
                // Warning stripes are integral to the shoulder. A separate
                // floating decal would cut through the curved side on turns.
                const double angle=t+.5*turn;
                const bool marked=caution && std::cos(angle)>.02 && std::sin(angle)<.32;
                const Paint from=caution && a->paint==Gold ? (marked?Gold:kit.chest):a->paint;
                const Paint to=caution && (a->paint==Gold || b.paint==Gold) ? from:b.paint;
                const auto p0=mesh.vertex(left,ln,tint(from,k)),p1=mesh.vertex(right,rn,tint(from,k));
                const auto p2=mesh.vertex(end,rn,tint(to,k)),p3=mesh.vertex(up,ln,tint(to,k));
                mesh.tri(p0,p1,p2);
                mesh.tri(p0,p2,p3);
            }
        }
    }

    // Faceted front plate with a raised ridge, narrower bottom and recessed
    // gasket. Each row wraps around the wearer instead of standing flat.
    struct PlateRow { double x,z,width,wrap; Paint p; };
    void carapace(std::initializer_list<PlateRow> rows,double y=0.)
    {
        constexpr double span[]={-1.,-.74,-.39,.39,.74,1.};
        auto pt=[y](const PlateRow& a,double u)
        {
            return P{a.x-a.wrap*u*u,y+u*a.width,a.z};
        };
        for(auto row=rows.begin();row+1!=rows.end();++row)
        {
            const auto& next=row[1];
            for(int i=0;i<5;++i)
            {
                const P a=pt(*row,span[i]),b=pt(*row,span[i+1]);
                const P c=pt(next,span[i+1]),d=pt(next,span[i]);
                quad(a,b,c,d,tint(row->p,i==0||i==4?.78:i==2?1.06:.93),1.08);
                const P in=X*(-2.6);
                if(i==0) quad(a,d,d+in,a+in,Black);
                if(i==4) quad(b,b+in,c+in,c,Black);
                if(row==rows.begin()) quad(a,a+in,b+in,b,Ink);
                if(row+2==rows.end()) quad(d,c,c+in,d+in,Edge,.63);
                quad(a+in,d+in,c+in,b+in,Ink);
            }
        }
    }

    // Three faceted strips arc round the face, so the amber visor keeps its
    // wrap and casts a narrow silhouette even in the overhead camera.
    void head()
    {
        skin({{{0,0,-8},12,12,Seal},{{0,0,3},13.9,13.8,Fabric},{{-1,0,8},15,14,Black},
              {{-.8,0,20},16,15,Black},{{-2,0,27},14,13,kit.helmet},{{-2,0,31},8,9,kit.helmet}},20);
        for(double z:{-1.,1.,3.}) tube({0,0,z},{0,0,z+1.15},14.3,Black,16);
        // The back sweeps over the crown. The forward cantilever shades
        // the eye slit and tapers into the oblique temple plates.
        mould({{{.4,0,19.5},17.7,14.4,Ink,-1.7},
               {{1.1,0,20.2},18.8,15.2,Black,-1.7},
               {{1.4,0,21.8},19.3,15.8,Edge,-1.8},
               {{1.2,0,22.35},19.35,15.8,kit.helmet,-1.75},
               {{-.9,0,26.8},16.6,14.9,kit.helmet,-1.2},
               {{-2.2,0,30.5},13.7,12.95,kit.helmet,-.48},
               {{-2.45,0,33.15},9.8,10.05,kit.helmet},
               {{-2.4,0,34.35},5.65,7.8,Rail}});
        panel({.5,0,34.65},{16.,9.1,2.6},Black,1.25,{.998,0,-.063},Y);
        panel({1.8,0,35.42},{14.,8.4,1.85},Rail,1.3,{.998,0,-.063},Y);
        panel({11.45,0,30.8},{12.,8.45,2.54},Seal,1.2,{.719,0,-.695},Y);
        panel({12.28,0,31.13},{11.97,7.6,1.95},Rail,.95,{.719,0,-.695},Y);
        panel({17.8,0,24.56},{2.18,7.12,.8},Ink,.41,{.707,0,-.707},Y);
        panel({18.24,0,24.79},{1.6,5.94,.76},Deep,.26,{.707,0,-.707},Y);
        for(double s:{-1.,1.})
        {
            // Centre to temple continuous eye slit, with dark lip and
            // separate specular edge. The hue darkens towards the earpiece.
            for(int i=0;i<2;++i)
            {
                const P base=i?P{17.2,s*7.7,16.05}:P{18.4,0,16.66};
                const P stop=i?P{9.3,s*13.8,17.4}:P{17.2,s*7.7,16.05};
                const P a=s<0?stop:base, b=s<0?base:stop;
                const P n=(b-a).cross(Z).unit();
                quad(a-Z*4.2,b-Z*4.2,b+Z*3.1,a+Z*3.1,Seal);
                // Smoked amber laminate. The central line emits light. The
                // backing, gasket and bevel respond to the studio lights.
                quad(a+n*.21-Z*1.92,b+n*.21-Z*1.92,b+n*.21+Z*1.81,a+n*.21+Z*1.81,
                     i?0x692307:0xAA3B05,.18);
                quad(a+n*.24-Z*1.55,b+n*.24-Z*1.55,b+n*.24-Z*.41,a+n*.24-Z*.41,
                     i?0x622709:0x9E420E,1.96);
                const P h=(b-a)*(i?.048:.007);
                mesh.visor(true);
                quad(a+h+n*.29-Z*.67,b-h+n*.29-Z*.67,b-h+n*.29+Z*.12,a+h+n*.29+Z*.12,i?Ember:Warm);
                mesh.visor(false);
                quad(a+n*.3+Z*.13,b+n*.3+Z*.13,b+n*.27+Z*.85,a+n*.27+Z*.85,i?0x91360C:0xDC720C,.32);
                if(detail)
                {
                    for(int j=0;j<3;++j)
                    {
                        const P k=a+(b-a)*(.1+j*.31)+n*.32+Z*.88;
                        const P bar=(b-a)*(.24-j*.053);
                        quad(k,k+bar,k+bar+Z*.2,k+Z*.2,j?Edge:Ivory,.49);
                    }
                    for(int j=0;j<4;++j)
                    {
                        const P k=a+(b-a)*(.08+j*.23)+n*.31-Z*1.68;
                        const P bar=(b-a)*.027;
                        quad(k,k+bar,k+bar+Z*.49,k+Z*.49,Black);
                    }
                }
                quad(a+n*.26-Z*2.35,b+n*.26-Z*2.35,b+n*.35-Z*1.83,a+n*.35-Z*1.83,Ink);
                quad(a+n*.25+Z*1.24,b+n*.25+Z*1.24,b+n*.28+Z*1.46,a+n*.28+Z*1.46,Brass);
                if(detail && !i) bolt({10.3,3.03*s,34.44},{.695,0,.719},.44);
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
        mould({{{14.9,0,-1.4},3.8,4.7,Seal},{{14.97,0,.15},5.9,5.42,Black},
               {{15.7,0,10.1},5.6,7.05,Black},{{15.6,0,12.3},5.4,6.75,Rail},
               {{15.,0,14.1},3.89,5.12,Ink}});
        front({20.6,0,6.2},10.8,11.9,1.5,Rail,1.5);
        front({21.3,0,6.3},9.4,10.6,1.1,Seal,1.4);
        for(int i=-2;i<=2;++i)
            front({22.,i*1.55,6.3},.64,8.9,.99,i?Rail:Black,.22,-i*1.5);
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
                    panel({-8.1+2.55*j,s*8.14,33.85},{1.4,3.8,.66},Seal,.28,X,{0,.93,-.368*s});
                side({-9.16,15.92*s,17.1},5.7,7.3,1.9,Black,1.1,-13.);
                bolt({-9.16,16.9*s,17.1},Y*s,.91);
            }
        }
        if(kit.trim[0]) panel({1.8,0,36.37},{2.5,5.,.53},kit.trim[0],.28);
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
        mould({{{0,0,-16},14.,19.,Black},{{0,0,-6},15.15,21.,Fabric},
               {{0,0,-4},15.9,22.64,Nylon},{{0,0,-2},14.96,21.5,Seal},
               {{0,0,3},16.4,22.8,Fabric},{{0,0,6},15.2,22.,Black},
               {{0,0,17},16.8,25.6,Nylon},{{0,0,22},17.1,27.7,Fabric},
               {{0,0,33},16.,28.2,Fabric},{{-1,0,39},15.,21.,Seal},
               {{0,0,42},12.,13.,Seal}},true);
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
        // The individual overlapping lames spread over the ribs. A thinner,
        // flexible section separates each pair of coloured ceramic inserts.
        front({15.,0,10.2},33.4,38.2,6.,Black,5.1);
        front({15.3,0,28.4},39.,20.,7.,Black,4.6);
        carapace({{17.8,-11.,6.,2.,Black},{19.4,-9.6,8.5,2.2,Deep},
                  {20.1,-3.,12.,3.,Rail},{19.2,-1.,12.8,3.2,Black}});
        carapace({{19.4,-2.,8.,1.,Black},{21.3,-.4,10.4,2.,kit.chest},
                  {22.,6.3,14.2,4.1,kit.chest},{21.25,8.,14.7,4.2,Black}});
        carapace({{20.9,7.4,10.7,1.9,Black},{22.6,8.7,12.,1.78,kit.chest},
                  {23.55,15.7,16.9,4.6,kit.chest},{22.9,17.,16.8,4.7,Black}});
        carapace({{20.,18.2,12.,2.,Black},{22.8,20.2,14.,2.8,kit.chest},
                  {23.4,21.3,15.,3.1,kit.chest},{23.8,32.8,19.65,5.,kit.chest},
                  {21.66,37.9,16.,4.8,Face},{20.5,39.6,14.,4.1,Black}});
        front({22.78,0,36.9},14.,2.2,2.,Seal,.54);
        front({23.6,0,36.9},10.8,1.46,1.12,kit.trim[1]?kit.trim[1]:Rail,.4);
        // Flush plate carrying the squad number. Follow the wrapped breast
        // plate with tangent-aligned strokes so it remains legible from above.
        const P plate{22.99,6.35,25.9}, sideAxis{-.14,.99015,0};
        const P outward=sideAxis.cross(Z);
        panel(plate,{11.4,6.36,1.68},Seal,.68,sideAxis,Z);
        panel(plate+outward*.82,{10.84,5.75,.48},Rail,.5,sideAxis,Z);
        auto mark=[&](double x,double y,double w,double h,Paint color)
        {
            const P k=plate+outward*1.138-sideAxis*(x+w*.5)+Z*(y-h*.5);
            quad(k,k+sideAxis*w,k+sideAxis*w+Z*h,k+Z*h,color,.9);
        };
        for(double x:{-1.6,1.6})
        {
            for(double z:{-1.83,1.83}) mark(x,z,2.38,.66,Ivory);
            mark(x-.86,0,.66,3.,Ivory);
            if(x<0) mark(x+.86,0,.66,3.,Ivory);
            else
            {
                mark(x+.86,-.87,.66,1.26,Ivory);
                mark(x+.33,.09,1.72,.66,Ivory);
            }
        }
        for(double x:{-4.1,4.1})
        {
            for(int j=0;j<3;++j) mark(x,1.22-1.22*j,.67,.8,j?Black:Gold);
        }
        for(double s:{-1.,1.})
        {
            front({16.2,20.55*s,25},6.2,35.7,6.9,Fabric,1.4,-12*s);
            panel({-.6,22.*s,39.6},{32.,7.1,4.6},Fabric,1.9);
            front({19.53,22.7*s,35.},7.6,5.,2.8,Edge,.83,-12*s);
            front({20.77,22.7*s,35.},5.84,2.1,1.38,Seal,.56,-12*s);
            const P bias={0,s*.2079,.97815};
            const P brace={20.,20.55*s,25.};
            for(double edge:{-2.45,2.45})
            {
                const P h=brace+P{0,.97815*edge,-s*.2079*edge};
                tube(h-bias*15.,h+bias*15.,.26,Nylon,6);
            }
            for(int i=0;i<3;i++)
                side({-1.,s*22.,3.+i*6.3},25,4.8,5.8,i==1?Black:Fabric,1.1);
            front({11.3,s*19.7,1.9},9.6,12.7,11.5,Nylon,1.85);
            front({16.7,s*19.7,3},4.3,10.,2.7,Fabric,.78);
            front({17.7,s*19.7,2},3.7,3.92,1.7,Black,.65);
            bolt({23.1,7.9*s,30.5},X,.62);
            bolt({20.52,15.2*s,31.6},X,.56);
            bolt({21.7,9.7*s,10.6},X,.48);
            bolt({20.31,7.8*s,3.7},X,.46);
        }
        // Five slanted scarlet shotshells in a stitched loop, brass heads up.
        front({21.1,-11.5,23.5},23.6,13.2,5.8,Seal,1.37,16.);
        front({23.67,-11.5,23.5},23.3,11.7,1.2,Fabric,1.1,16.);
        const P up{0,-.276,.961};
        for(int i=-2;i<=2;i++)
        {
            const P q={25.54,-11.5+4.05*i,23.5+1.16*i};
            tube(q-up*6.34,q+up*4.12,1.9,Crimson,12);
            tube(q+up*3.8,q+up*6.27,1.93,Brass,12);
            tube(q+up*6.23,q+up*6.68,2.06,0xFBD584,12);
            tube(q-up*1.49,q+up*1.47,2.06,Fabric,12);
            if(detail)
            {
                tube(q+up*6.68,q+up*6.81,.61,Edge,8);
                tube(q-up*6.46,q-up*6.07,1.94,0x971F11,12);
                for(double z:{-1.42,1.44})tube(q+up*z,q+up*(z+.15),2.13,Rail,12);
            }
        }
        pack();
    }

    void belt()
    {
        mould({{{1.,0,-18.},12.,15.,Seal},{{-1.,0,-13},15,20.,Black},
               {{-1.,0,-9},17.,23.8,Fabric},{{0,0,-6},16.,23.,Black},{{0,0,-2.},16.8,24.5,Fabric},
               {{0,0,5},17.,24.6,Black},{{0,0,17},14.8,21.,Fabric}},true);
        skin({{{0,0,1.3},17.,24.6,Black},{{0,0,4.9},18.3,25.8,Nylon},{{0,0,9.8},17.7,25.5,Fabric}},20);
        front({17.2,0,-4.76},19.8,23.9,8.,Seal,5.);
        carapace({{19.6,-17.,4.6,1.,Seal},{21.6,-15.7,5.5,1.16,kit.legs},
                  {23.96,-8.,7.5,2.3,kit.legs},{23.85,1.8,11.,3.2,Face},{22.1,3.6,9.2,2.9,Rail}});
        front({20.6,0,6.5},12.,6.2,5.4,Rail,1.25);
        front({23.6,0,6.5},7.9,3.8,1.1,Black,.73);
        for(double s:{-1.,1.})
        {
            front({15.,s*15.3,3.7},9.4,13.5,11.,Fabric,1.26);
            front({19.6,s*15.3,5.5},9.6,7.8,4.3,Nylon,1.1);
            front({21.7,s*15.3,4.6},3.7,10.,1.53,Black,.49);
            front({22.45,s*15.3,.52},5.8,3.91,1.1,Rail,.5);
            front({23.,s*15.3,.52},3.56,1.65,.72,Ink,.4);
            front({16.53,s*11.3,-10.51},4.52,16.9,3.2,Fabric,.95,6.*s);
            front({18.1,s*11.55,-13.1},4.91,4.49,1.24,Rail,.65,6.*s);
            front({18.72,s*11.55,-13.1},3.81,2.38,.6,Ink,.44,6.*s);
            front({-15.,s*8.4,4.},14.6,14.,8.,Nylon,1.55);
            front({-19.,s*8.4,3.8},4.1,13.,1.54,Black,.61);
        }
    }

    void pauldron(double s)
    {
        const double r=s<0?16.:13.;
        mould({{{0,s*7,-35.8},8.1,8.2,Black},{{0,s*6.2,-32.1},9.3,9.,Nylon},
               {{0,s*5.7,-30.},8.7,8.9,Fabric},{{0,s*5.1,-28.},10.8,10.48,Nylon},
               {{.6,s*5.,-25.4},9.7,9.3,Ink},{{.8,s*4.62,-23.4},10.9,10.92,Fabric},
               {{.45,s*4.6,-20.3},10.2,10.4,Black},{{0,s*4,-17.5},11.7,11.3,Nylon},
               {{0,s*3,-12},12.,12.,Fabric},{{0,s,-7},12.,11.7,Fabric},{{0,0,5},10,10,Black}},true,s);
        if(detail)
        {
            // Flexible coupling is visible when the support arm rises.
            tube({0,s*4.7,-21.},{0,s*4.7,-17.3},11.37,Ink,16);
            tube({0,s*4.7,-18.2},{0,s*4.7,-17.72},11.43,Fabric,16);
            side({-2.,s*14.1,-23.},10.8,11.3,3.4,Black,1.73);
            side({-2.,s*15.95,-22.3},8.,6.2,1.5,Rail,1.5);
            bolt({-2.,s*16.8,-22.3},Y*s,.82);
            front({-9.1,s*5.2,-22.7},9.5,13.8,3.8,kit.chest,2.4,-5.*s);
            for(double z:{-25.,-22.,-19.}) front({-11.24,s*5.2,z},6.9,1.54,.77,Black,.3,-5.*s);
        }
        // Under the shell the floating lower lame overlaps the upper arm.
        mould({{{.4,s*7.,-16.7},r-3.,10.4,Seal,1.3},
               {{.5,s*7.,-15.5},r-.7,12.5,Rail,1.5},
               {{.45,s*6.3,-13.6},r-.35,12.53,kit.chest,1.64},
               {{.2,s*5.5,-7.2},r,12.91,kit.chest,2.05},
               {{.15,s*5.,-6.},r-1.,12.,Seal,2.05}});
        // Cast mantle follows the deltoid, stepping inward as it clears
        // the collar. The two bands sit on pitched rows of the actual mesh.
        mould({{{.2,s*6.1,-11.2},r-.22,12.95,Seal,1.55},
               {{.55,s*6.5,-9.6},r+1.65,14.4,Rail,1.65},
               {{.55,s*6.5,-8.93},r+1.68,14.44,kit.chest,1.72},
               {{.74,s*6.13,-4.4},r+1.93,14.8,s<0?Gold:kit.chest,4.36},
               {{.74,s*5.93,-.7},r+1.87,14.87,kit.chest,4.36},
               {{.73,s*5.51,2.5},r+1.46,14.58,s<0?Gold:kit.chest,4.36},
               {{.45,s*4.65,6.2},r+.59,13.94,kit.chest,4.36},
               {{.2,s*3.1,10.9},r-1.,13.61,kit.chest,2.45},
               {{.1,s*2.1,14.65},r-3.54,11.7,kit.chest,.4},
               {{0,s*1.9,16.},r-5.22,8.7,Rail}},false,0.,s<0);
        panel({1.2,s*6.9,15.3},{16.5,13.,3.4},Black,2.8,X,{0,.934,-s*.357});
        panel({1.2,s*7.45,16.6},{14.,10.,2.24},kit.chest,2.,X,{0,.934,-s*.357});
        if(s<0)
        {
            for(double x:{-3.54,3.21})
                panel({x,-7.92,17.72},{2.92,8.7,.52},Gold,.39,X,{0,.934,.357});
            bolt({r+.89,-6.5,11.},X,.71);
            bolt({r+2.44,-6.,-3.7},X,.51);
        }
        else
        {
            // Hammer-shaped rescue unit marking on the right.
            panel({1.,19.91,3.6},{12.,2.41,.84},Ivory,.69,X,{0,.293,-.956});
            panel({1.,20.92,-1.34},{2.76,8.64,.7},Ivory,.57,X,{0,.135,-.991});
            front({r+2.1,6.6,1.2},10.8,11.,1.2,Black,2.);
            for(double z:{-1.6,1.2,4.}) front({r+2.8,6.6,z},8.,1.32,.6,Rail,.33,-6.);
        }
        for(double x:{-1.,1.})
        {
            bolt({x*4.53,s*8.,17.72},{0,s*.357,.934},.63);
            bolt({x*(r-6.),s*18.6,-13.+x*1.},Y*s,.7);
        }
    }

    void arm(double s)
    {
        mould({{{0,s*1.6,-32.},7.,6.9,Black},{{0,s*1.6,-29.4},7.5,7.45,Fabric},
               {{0,s*1.3,-21.1},8.3,8.2,Nylon},{{0,s*1.2,-12.1},9.6,9.6,Fabric},
               {{0,s*.68,-9.2},9.9,9.8,Nylon},{{0,0,-6.3},8.3,8.2,Black},
               {{0,0,-2.},9.,9.,Fabric},{{0,0,4.6},8.2,8.2,Black}},true,2.*s);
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

    void hand(double s,bool first,bool moving=false)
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
            if(moving && (s<0. || i==0)) continue;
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
        if(!moving || s>0.) side({-2.,-s*4.55,-4.8},7.63,3.4,4.,Black,.79,-31.);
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
        // The leg stays full through the hip and under the hanging pouches.
        // Soft folds tuck into the back of the knee as the shin bends.
        mould({{{0,s*2.18,-49},8.9,8.5,Black},{{-.8,s*2.1,-43.1},10.8,10.5,Nylon},
               {{-.9,s*2.25,-40.3},10.2,10.,Black},{{-.6,s*2.11,-37.4},11.15,10.8,Fabric},
               {{-.5,s*2.,-35.},10.5,10.,Ink},{{.5,s*2.05,-30.},12.4,11.86,Fabric},
               {{-.6,s*1.8,-19.},13.85,13.3,Nylon},{{-.45,s*1.4,-15.1},13.5,12.77,Black},
               {{-.85,s*1.31,-12.1},14.6,13.64,Nylon},{{-1.6,s*.4,-8.6},14.24,13.03,Fabric},
               {{-1.9,0,-5.7},15.,13.4,Nylon},{{-1.1,0,5.},12.6,11.6,Black}},true,2.1*s);
        for(double z:{-32.5,-17.5})
        {
            const double radius=z<-25?12.96:14.42;
            tube({0,s*1.6,z},{0,s*1.6,z+4.1},radius,Black,16);
            if(detail)for(double dz:{.35,3.54})
                tube({0,s*1.6,z+dz},{0,s*1.6,z+dz+.23},radius+.1,Nylon,16);
        }
        front({10.3,s*1.4,-23.9},18.6,28.6,7.8,Black,4.3,5*s);
        carapace({{13.9,-36.61,5.48,2.1,Seal},{15.7,-34.9,8.44,2.85,kit.legs},
                  {16.2,-26.4,9.43,3.49,kit.legs},{16.6,-17.6,9.6,3.51,kit.legs},
                  {15.31,-13.6,7.87,2.92,Rail},{14.65,-13.15,7.13,2.7,Ink}},1.4*s);
        front({16.2,s*1.,-29.},6.,1.76,.7,kit.trim[4]?kit.trim[4]:Edge,.45,5*s);
        side({-1.,s*12.7,-31.4},17.9,21.6,6.5,kit.legs,3.8,-7.);
        for(double z:{-25.3,-36.7}) bolt({-1.,s*16.,z},Y*s);
        if(detail)
        {
            for(int i=0;i<3;i++) front({16.38,1.36*s,-18.62-2.27*i},6.14,1.06,.64,Black,.34,5*s);
            for(double y:{-1.,1.}) bolt({14.97,s*1.4+5.23*y,-31.9},X,.47);
            side({-.64,s*15.98,-30.8},10.1,7.3,1.28,Black,1.36);
            side({-.64,s*16.76,-30.8},7.95,4.32,.93,Rail,.7);
        }
    }

    void shin(double s)
    {
        mould({{{0,.24*s,-48},7.74,7.5,Black},{{-.5,0,-38},8.9,8.42,Fabric},
               {{-1.5,0,-28},10.31,9.4,Fabric},{{-2.4,0,-18.},11.55,10.72,Nylon},
               {{-1.7,0,-12},10.9,10.33,Fabric},{{-.3,0,-8},10.,9.9,Black},
               {{-.3,0,-4.7},10.44,10.3,Nylon},{{0,0,2},8.7,8.3,Seal}},true,1.3*s);
        tube({0,-9.,0},{0,9.,0},9.54,Black,16);
        tube({0,s*8,0},{0,s*10.6,0},7.,kit.legs,14);
        rivet({0,s*10.59,0},Y*s,Edge);
        front({7.43,0,-23.6},16.81,33.,6.4,Black,3.6);
        carapace({{10.7,-41.,4.26,1.69,Seal},{12.21,-39.8,6.9,3.2,kit.boots},
                  {13.82,-25.5,9.14,5.1,kit.boots},{14.45,-13.6,10.4,5.37,kit.boots},
                  {13.5,-9.6,9.66,4.8,Ink}});
        panel({13.32,0,-25.35},{4.2,21.14,1.19},Rail,.56,Y,{.09,0,.996});
        panel({13.92,0,-25.3},{2.1,19.1,.61},kit.trim[2]?kit.trim[2]:Ink,.49,Y,{.09,0,.996});
        // The convex knee shield covers the upper end of the greave and
        // wraps around both side hinges, including at a ninety-degree bend.
        front({8.3,0,-.6},21.8,20.2,9.14,Black,4.91);
        carapace({{12.,-11.4,5.25,2.73,Seal},{14.75,-9.51,8.12,3.7,kit.legs},
                  {17.16,-3.,11.1,5.64,kit.legs},{17.3,3.,11.32,5.68,kit.legs},
                  {14.36,8.6,9.03,4.13,Rail},{12.83,10.4,5.69,2.81,Ink}});
        for(double z:{-1.85,1.85})front({17.04,0,z},9.09,1.28,.8,Deep,.43);
        for(double y:{-1.,1.})bolt({14.7,7.22*y,.6},{.89,.456*y,0},.55);
        for(double z:{-35.,-15.})
            tube({-7.8,s*6.8,z},{-7.8,s*6.8,z+11.},2.16,Rail,10);
        tube({-7.8,s*6.8,-26.},{-7.8,s*6.8,-14.},1.59,Alloy,10);
        tube({0,0,-44.},{0,0,-37.4},9.4,Black,14);
        for(double z:{-43.4,-39.2})tube({0,0,z},{0,0,z+1.6},10.17,Fabric,16);
    }

    void boot(double s)
    {
        // Curved toe, raised instep and round ankle share the same sole
        // reference as the foot placement solver. Keep a flat contact patch
        // beneath heel and ball with a clear notch between them.
        mould({{{6.22,0,-15.02},16.75,8.91,Seal},{{6.34,0,-14.32},17.59,9.53,Ink},
               {{6.33,0,-13.19},17.96,9.94,Black,.64},{{6.33,0,-12.32},17.84,10.1,Seal,.93},
               {{6.28,0,-10.51},17.49,9.81,Ink,1.14}});
        for(int i=0;i<7;++i)
        {
            if(i==2)continue;
            const double width=i==0 || i==6?13.52:18.36;
            panel({-8.3+i*4.77,0,-15.04},{4.04,width,2.32},Black,.86);
        }
        mould({{{6.28,0,-11.2},17.35,9.64,Fabric,.73},{{6.1,0,-8.7},16.82,9.47,Black},
               {{5.31,0,-6.1},16.2,9.22,kit.boots,-1.34},{{2.56,0,-3.3},13.46,8.94,Fabric,-2.16},
               {{.61,0,.2},10.12,8.81,Nylon,-1.42},{{0,0,4.4},9.32,8.71,Fabric,-.9},
               {{0,0,6.4},9.4,8.97,Black}});
        mould({{{15.22,0,-10.91},8.87,9.4,Seal,1.08},
               {{15.23,0,-9.75},9.12,9.78,Rail,1.05},
               {{15.03,0,-7.11},8.91,9.63,kit.boots,.4},
               {{14.53,0,-4.41},7.31,8.91,kit.boots,-1.07},
               {{13.51,0,-3.46},6.03,6.41,Deep,-1.43}});
        mould({{{-4.1,0,-10.84},7.26,9.22,Ink},{{-4.24,0,-8.7},7.4,9.84,kit.boots},
               {{-4.26,0,-2.8},7.28,9.65,kit.boots},{{-4.,0,1.5},6.42,8.83,Rail}});
        tube({0,0,.8},{0,0,5.28},9.42,Black,16);
        for(int i=0;i<3;i++)
            panel({8.6+2.1*i,0,1.08-i*1.67},{2.08,14.3,2.49},Nylon,.69,{.8,0,-.6},Y);
        side({.5,s*9.37,-5.7},13.91,6.2,2.01,kit.boots,1.4,-9.);
        bolt({1.,s*10.51,-5.7},Y*s);
        front({-11.47,0,-5.5},10.,1.63,.48,Ember,.32);
        if(detail)
        {
            for(int i=0;i<5;++i)
            {
                const double x=11.2+1.98*i;
                side({x,s*(9.84-.18*std::abs(i-2)),-9.75},1.14,3.32,1.08,Ink,.32,16.);
            }
            side({-1.,s*9.42,1.72},6.32,4.91,1.19,Rail,.5);
            side({-1.,s*10.08,1.72},4.51,2.31,.57,Ink,.44);
        }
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
