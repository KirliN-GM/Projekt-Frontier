#pragma once
// Offline source for tiled, linear, RGBA detail maps. RG stores signed tangent
// slopes, B stores diffuse micro-occlusion / mineral variation, A surface wear.
// Both derivatives wrap, including at the four corners. All pattern frequencies
// are integral cycles per tile, so no repainting or seam fading is necessary.
#include <cstdint>
#include <cmath>
#include <vector>

namespace FrontierFinishAtlas
{
    enum class Finish { Machined, Woven, Shale, Carapace, Deck, Ice, Count };
    constexpr int Resolution=2048;
    constexpr double Circle=6.283185307179586;
    inline double Clip(double x){return x<0.?0.:x>1.?1.:x;}
    inline double Ease(double x){return x*x*(3.-2.*x);}
    inline double Ramp(double a,double b,double x){return Ease(Clip((x-a)/(b-a)));}
    inline double Mix(double a,double b,double k){return a+(b-a)*k;}
    inline double Fraction(double x){return x-std::floor(x);}
    inline double Seam(double t){return .5-std::abs(Fraction(t)-.5);}
    inline double Random(int x,int y,int n,std::uint32_t seed)
    {
        const auto wrap=[n](int q){return std::uint32_t((q%n+n)%n);};
        std::uint32_t v=wrap(x)*0x6da8435du ^ wrap(y)*0xb5297a4du ^ seed;
        v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;v^=v>>16;
        return double(v>>8)*(1./16777216.);
    }
    inline double Noise(double u,double v,int n,std::uint32_t seed)
    {
        const double x=u*n,y=v*n;
        const int i=int(std::floor(x)),j=int(std::floor(y));
        const double k=Ease(x-i),l=Ease(y-j);
        return Mix(Mix(Random(i,j,n,seed),Random(i+1,j,n,seed),k),
                   Mix(Random(i,j+1,n,seed),Random(i+1,j+1,n,seed),k),l);
    }
    struct Cell {double radius,edge,tone;};
    inline Cell Crack(double u,double v,int n)
    {
        // Distance to a pair of neighbouring nuclei. Keep the two nearest
        // samples to distinguish broken interfaces from the centres of cells.
        const double x=u*n,y=v*n;
        const int i=int(std::floor(x)),j=int(std::floor(y));
        double p=20.,q=20.,tone=.5;
        for(int a=i-1;a<=i+1;++a)for(int b=j-1;b<=j+1;++b)
        {
            const double dx=x-a-.19-.62*Random(a,b,n,201),dy=y-b-.19-.62*Random(a,b,n,311);
            const double r=dx*dx+dy*dy;
            if(r<p){q=p;p=r;tone=Random(a,b,n,101);}
            else if(r<q) q=r;
        }
        return {std::sqrt(p),std::sqrt(q)-std::sqrt(p),tone};
    }
    struct Sample {double height,albedo,wear;};
    inline Sample Relief(Finish type,double u,double v)
    {
        const double cloud=Noise(u,v,6,13),dust=Noise(u,v,29,53),grit=Noise(u,v,113,91);
        const double flake=Noise(u,v,419,3),grain=Noise(u,v,874,73)-.5;
        const double pit=Ramp(.68,.89,flake*.56+grit*.44);
        const double x=u+.021*cloud+.002*dust,y=v+.013*dust+.0015*grit;
        if(type==Finish::Woven)
        {
            // Alternating over-under twill, with raised selvedge cord and broken fibres.
            const double a=Circle*(94.*u-18.*v+.08*grit),b=Circle*(18.*u+94.*v+.06*dust);
            const double cross=.5+.5*std::cos(a*.5)*std::cos(b*.5);
            const double yarn=Mix(std::sin(a),std::sin(b),cross);
            const double thread=std::sin(3.*a+2.*flake)*std::sin(3.*b);
            const double seam=1.-Ramp(.005,.047,Seam(4.*u+v));
            return {.91*yarn+.15*thread+1.6*seam+.24*grain,
                    .46+.14*yarn+.05*thread+.08*seam+.11*grain,.57+.2*dust+.15*seam-.25*pit};
        }
        if(type==Finish::Shale || type==Finish::Ice)
        {
            const auto c=Crack(x,y,9);
            const double broken=1.-Ramp(.003,.039,c.edge);
            const double ledge=Ramp(.04,.31,c.edge);
            if(type==Finish::Ice)
            {
                const double white=1.-Ramp(.21,.57,cloud*.55+dust*.45+.17*grain);
                const double line=(1.-Ramp(.001,.024,Crack(u+.005*grit,v,23).edge))*dust;
                return {3.8*white+.49*grit+grain*(.25+white)-1.5*broken-.63*line,
                        .54+.21*white-.20*broken+.11*line+.06*grain,.18+.61*white+.16*broken+.03*flake};
            }
            const double vein=std::sin(Circle*(5.*x+19.*y+1.23*cloud+.23*grit));
            const double mineral=(c.tone-.5)*ledge;
            return {9.*cloud+4.5*dust+1.5*grit+flake*.8+.46*grain+.49*vein+4.*mineral-1.6*broken-.7*pit,
                    .42+.21*mineral+.13*grit+.035*vein-.19*broken+.12*grain-.13*pit,.39+.33*dust+.17*flake+.10*broken};
        }
        if(type==Finish::Carapace)
        {
            const auto c=Crack(x,y,22);
            const double ridge=Ramp(.009,.17,c.edge);
            const double skin=1.-Ramp(.18,.75,c.radius);
            const double stria=std::cos(Circle*(c.radius*8.+.58*grit));
            return {1.8*ridge+2.3*skin+.12*stria*ridge+.19*grain-.55*pit,
                    .32+.16*ridge+.11*skin+.024*stria+.06*grain+.08*c.tone,.21+.55*(1.-ridge)+.16*dust+.16*pit};
        }
        // Irregular grinding tracks cross a finer, directional brushing field.
        const double scratch=(1.-Ramp(.001,.016,Seam(7.*u+23.*v+.025*cloud+.004*grit)))*Ramp(.26,.65,dust);
        const double brush=Noise(v*16.,u,47,37)-.5;
        const double score=(1.-Ramp(.001,.031,Seam(14.*u-17.*v+.12*cloud+.021*grit)))*Ramp(.38,.67,cloud)*grit;
        const double chip=Clip(scratch+score+pit);
        if(type==Finish::Deck)
        {
            // Recessed modular plates with rounded gasket, countersunk heads and worn lips.
            const double sx=Seam(u*2.),sy=Seam(v*4.);
            const double joint=(sx*2.<sy?sx*2.:sy);
            const double groove=1.-Ramp(.006,.026,joint);
            const double lip=Ramp(.018,.035,joint)*(1.-Ramp(.036,.054,joint));
            const double dx=sx*2.-.082,dy=sy-.085;
            const double radius=std::sqrt(dx*dx+dy*dy);
            const double bolt=1.-Ramp(.026,.034,radius);
            const double ring=Ramp(.025,.034,radius)*(1.-Ramp(.035,.044,radius));
            const double slot=bolt*(1.-Ramp(.004,.009,std::abs(dx+dy*.46)));
            return {-.30*chip+.16*grain+.07*brush+1.45*cloud-3.8*groove+.42*lip-.67*bolt-1.65*ring-.9*slot,
                    .43+.12*dust+.08*brush+.13*lip-.33*groove+.12*bolt-.26*(ring+slot)+.07*chip,
                    .32+.22*dust+.16*cloud+.18*groove-.23*lip-.18*chip};
        }
        return {-.73*chip+.26*brush+.21*grain+.31*grit+.11*dust,
                .46+.17*brush+.08*grain+.12*scratch-.17*pit+.073*cloud,
                .35+.18*cloud+.14*dust-.27*chip+.12*brush};
    }

    struct Pixel {std::uint8_t b,g,r,a;};
    static_assert(sizeof(Pixel)==4);
    inline std::uint8_t Pack(double x){return std::uint8_t(255.*Clip(x)+.5);}
    inline void Bake(Finish type,int n,Pixel* output)
    {
        std::vector<float> h(std::size_t(n)*n);
        for(int j=0;j<n;++j) for(int i=0;i<n;++i)
        {
            const Sample p=Relief(type,(i+.5)/n,(j+.5)/n);
            const int k=j*n+i;
            h[k]=float(p.height);
            output[k]={Pack(p.albedo),128,128,Pack(p.wear)};
        }
        const double d=.25*double(n)/Resolution;
        for(int j=0;j<n;++j)for(int i=0;i<n;++i)
        {
            const int k=j*n+i;
            const double x=(h[j*n+(i+n-1)%n]-h[j*n+(i+1)%n])*d;
            const double y=(h[((j+n-1)%n)*n+i]-h[((j+1)%n)*n+i])*d;
            const double scale=.5/std::sqrt(1.+x*x+y*y);
            output[k].r=Pack(.5+x*scale);
            output[k].g=Pack(.5+y*scale);
        }
    }
}
