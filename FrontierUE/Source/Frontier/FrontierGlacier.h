#pragma once

// Borealis FCO5, centimetres. The field survey splits some objects between
// streaming sectors. Refine only self-contained ice spires, never half a seam.
#include <cmath>

namespace FrontierGlacier
{
    constexpr int Sides=6, Columns=8, Rows=22, Waist=13, SourceIndices=90;
    struct Point
    {
        double x,y,z;
        Point operator+(Point b) const {return {x+b.x,y+b.y,z+b.z};}
        Point operator-(Point b) const {return {x-b.x,y-b.y,z-b.z};}
        Point operator*(double k) const {return {x*k,y*k,z*k};}
        bool operator==(Point b) const {return x==b.x && y==b.y && z==b.z;}
    };
    inline double Dot(Point a,Point b){return a.x*b.x+a.y*b.y+a.z*b.z;}
    inline Point Cross(Point a,Point b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
    inline Point Unit(Point a){return a*(1./std::sqrt(Dot(a,a)));}
    inline Point Mix(Point a,Point b,double t){return a+(b-a)*t;}
    inline double Clamp(double x){return x<0.?0.:(x>1.?1.:x);}
    inline double Ramp(double x){x=Clamp(x);return x*x*(3.-2.*x);}
    inline unsigned Paint(Point c)
    {
        const auto channel=[](double x){return static_cast<unsigned>(255.*Clamp(x/255.)+.5);};
        return (channel(c.x)<<16)|(channel(c.y)<<8)|channel(c.z);
    }
    struct Spire
    {
        Point foot[Sides],belt[Sides],rim[Sides],tip;
        Point low{},mid{};
    };

    // Match all 30 triangles, including the three duplicated rings and six
    // slanted cap triangles. The four foot levels are specific to Colony06.
    template<class Read> bool Identify(const Read& at, Spire& s)
    {
        const double z=at(0).z;
        if(z!=-374. && z!=-300. && z!=-260. && z!=-170.)return false;
        if(at(2).z<200.)return false;
        s.tip=at(12);
        s.low=s.mid=Point{};
        for(int i=0;i<Sides;++i)
        {
            const int j=i*15;
            const int n=((i+1)%Sides)*15;
            const Point a=at(j),b=at(n),l=at(j+2),r=at(n+2),u=at(j+8),v=at(n+8);
            if(a.z!=z || l.z!=at(2).z || u.z<=l.z || s.tip.z<=l.z ||
               !(at(j+1)==r && at(j+3)==a && at(j+4)==b && at(j+5)==r &&
                 at(j+6)==l && at(j+7)==v && at(j+9)==l && at(j+10)==r && at(j+11)==v &&
                 at(j+12)==s.tip && at(j+13)==u && at(j+14)==v))return false;
            if(Dot(l-r,l-r)<150.*150. || Dot(a-b,a-b)<150.*150. || Dot(u-v,u-v)<10.*10.)return false;
            // Snow softens the cap's slope. Keeping the original steep angle
            // folds the last rows on heavily leaning, narrow formations.
            s.foot[i]=a; s.belt[i]=l; s.rim[i]={u.x,u.y,s.tip.z+.65*(u.z-s.tip.z)};
            s.low=s.low+a*(1./Sides); s.mid=s.mid+l*(1./Sides);
        }
        // All three original contours are clockwise convex hexagons in plan.
        // Leave malformed or collapsed caps in the source buffer.
        for(int i=0;i<Sides;++i)
        {
            const int j=(i+1)%Sides;
            if(Cross(s.foot[i]-s.low,s.foot[j]-s.low).z>=-100. ||
               Cross(s.belt[i]-s.mid,s.belt[j]-s.mid).z>=-100. ||
               Cross(s.rim[i]-s.tip,s.rim[j]-s.tip).z>=-100.)return false;
        }
        return true;
    }

    struct Sample {Point pos,tint;};
    inline Sample Erode(const Spire& s,int azimuth,int row,double phase)
    {
        const int col=azimuth%(Columns*Sides);
        const int i=col/Columns, k=(i+1)%Sides;
        const double t=double(col%Columns)/Columns;
        const bool upper=row>Waist;
        const double band=upper?double(row-Waist)/(Rows-Waist):double(row)/Waist;
        const Point waist=Mix(s.belt[i],s.belt[k],t);
        const Point skin=upper?Mix(waist,Mix(s.rim[i],s.rim[k],t),band)
                              :Mix(Mix(s.foot[i],s.foot[k],t),waist,band);
        const Point core=upper?Mix(s.mid,s.tip,band):Mix(s.low,s.mid,band);
        const double h=double(row)/Rows;
        const double theta=6.283185307179586*col/(Columns*Sides);
        // Long shear planes cut through tilted bands of compressed ice. The
        // narrow dark fissure and its frosted lip follow the same displacement.
        const double fold=std::sin(theta*3.+phase+.48*std::sin(h*8.));
        const double joint=std::sin(5.*theta+phase+.62*std::sin(7.*h+phase)+.47*fold);
        const double crack=Ramp((-joint-.56)/.44);
        const double layer=std::sin(.014*skin.z+.0024*skin.x+.0036*skin.y+.63*fold);
        const double ledge=Ramp((-layer-.57)/.43);
        const double grain=std::sin(13.*theta+phase+row*2.7)*std::sin(theta*7.+row*1.12);
        const double taper=Ramp(h*4.)*Ramp((1.-h)*5.);
        const double indent=taper*(.042+.025*fold+.014*grain+.106*crack+.060*ledge);
        // Pull the seam and the face towards the local axis together. Preserve
        // the buried foot and join the snow cap exactly at the rim.
        const Point pos=Mix(skin,{core.x,core.y,skin.z},indent);
        const double frost=Ramp((h-.58+.072*fold+.037*grain-.14*crack)*3.3);
        const double film=Ramp((layer-.59)*2.5)*(.17+.14*h);
        const Point blue=Mix({41,98,143},{98,195,222},Clamp(.25+.55*h+.11*fold+.085*grain));
        const Point snow=Mix({172,221,238},{233,250,255},h);
        const Point tint=Mix(blue,snow,Clamp(frost+film))*(1.-(.37*crack+.14*ledge)*taper);
        return {pos,tint};
    }

    // Vertex callback appends to the existing survey section. Indices below
    // are relative to the first newly emitted vertex of this spire.
    template<class Vertex,class Triangle>
    void Carve(const Spire& s,const Vertex& vertex,const Triangle& triangle)
    {
        const double phase=.00413*s.low.x-.00647*s.low.y;
        int offset=0;
        for(int face=0;face<Sides;++face)
        {
            Sample grid[Rows+1][Columns+1];
            for(int y=0;y<=Rows;++y)
                for(int x=0;x<=Columns;++x)
                    grid[y][x]=Erode(s,face*Columns+x,y,phase);
            const Point width=s.belt[face]-s.belt[(face+1)%Sides];
            const double tiles=std::ceil(std::sqrt(Dot(width,width))/265.);
            const double height=(s.tip.z-s.low.z)/265.;
            for(int y=0;y<=Rows;++y)
            {
                for(int x=0;x<=Columns;++x)
                {
                    const Sample& a=grid[y][x];
                    const Point dx=grid[y][x>0?x-1:x].pos-grid[y][x<Columns?x+1:x].pos;
                    const Point dy=grid[y<Rows?y+1:y][x].pos-grid[y>0?y-1:y][x].pos;
                    const Point normal=Unit(Cross(dx,dy));
                    const double snow=Ramp((normal.z-.25)*2.)*Ramp(y*.17)*.61;
                    const unsigned color=Paint(Mix(a.tint,{225,244,251},snow));
                    vertex(a.pos,normal,Unit(dx),-x*tiles/Columns,y*height/Rows,color);
                    const int j=offset+y*(Columns+1)+x;
                    if(x && y)
                    {
                        triangle(j-Columns-2,j,j-1);
                        triangle(j-Columns-2,j-Columns-1,j);
                    }
                }
            }
            offset+=(Rows+1)*(Columns+1);
            // Per-face cap projection retains a sharp edge at the snow line.
            const Point a=grid[Rows][0].pos, b=grid[Rows][Columns].pos;
            const Point axis=Unit(b-a), normal=Unit(Cross(b-s.tip,a-s.tip));
            const Point up=Cross(normal,axis);
            const auto peak=[&](Point p,unsigned rgb)
            {
                vertex(p,normal,axis,Dot(p,axis)/265.,Dot(p,up)/265.,rgb);
            };
            peak(s.tip,0xF5FCFFu);
            for(int x=0;x<=Columns;++x)
            {
                peak(grid[Rows][x].pos,0xBCE7F4u);
                if(x)triangle(offset,offset+x,offset+x+1);
            }
            offset+=Columns+2;
        }
    }
}
