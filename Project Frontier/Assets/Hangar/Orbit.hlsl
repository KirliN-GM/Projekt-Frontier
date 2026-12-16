#ifndef FRONTIER_ORBIT
#define FRONTIER_ORBIT
float orbitHash(float2 p) {
    float3 a=frac(p.xyx*float3(.1031,.1030,.0973));
    a+=dot(a,a.yzx+33.33);
    return frac((a.x+a.y)*a.z);
}
float orbitNoise(float2 p) {
    float2 f=frac(p), b=floor(p);
    f=f*f*(3-2*f);
    return lerp(lerp(orbitHash(b),orbitHash(b+float2(1,0)),f.x),
                lerp(orbitHash(b+float2(0,1)),orbitHash(b+1),f.x),f.y);
}
float stars(float2 uv,float size) {
    float2 id=floor(uv);
    float h=orbitHash(id);
    float2 p=frac(uv)-.2-.6*frac(h*float2(43.2,17.1));
    float d=dot(p,p);
    return step(.78,h)*(.22+.78*frac(h*37))*(exp2(-size*d)+.13*exp2(-65*d));
}
half3 orbitalSky(float2 uv,float time) {
    float2 drift=float2(1,.32)*time;
    float2 space=(uv+drift*.25)*.065;
    float gas=orbitNoise(space+orbitNoise(space*2.7))*.68+.32*orbitNoise(space*4);
    half3 col=half3(.002,.003,.014)+half3(.084,.062,.34)*pow(gas,3);
    col+=half3(.58,.73,1)*stars((uv+drift*.8)*1.45,620);
    col+=half3(.96,.91,1)*stars((uv+drift*2.6)*.73,440);
    float lane=(uv.x+time*.89+7)/35;
    float seed=orbitHash(float2(floor(lane),13.1));
    float2 p=float2((frac(lane)-.5)*35,uv.y-10.6-1.6*sin(time*.086+seed*9));
    p/=3.1+2.1*seed;
    float r=length(p);
    if(r<1.38) {
        half3 tone=lerp(half3(.1,.45,1),half3(.96,.39,.116),smoothstep(.42,.58,seed));
        float3 n=float3(p,sqrt(saturate(1-r*r)));
        float light=saturate(dot(n,float3(-.69,.67,.26)));
        float2 band=float2(n.x+time*.023+seed*31,n.y+n.x*.27);
        float terrain=orbitNoise(band*6)+.36*orbitNoise(band*16);
        float bands=.52+.19*sin(band.y*48+terrain*5)+.22*terrain;
        float rim=pow(1-n.z,3);
        half3 planet=half3(.004,.006,.02)+tone*bands*light+half3(.7,.82,1)*rim*(light+.08);
        col=lerp(planet,col,smoothstep(.991,1.008,r));
        col+=tone*exp2(-abs(1-r)*17)*(.1+light*.54);
    }
    return col;
}
// Screen the moving view to the three glazed openings in the existing bulkhead artwork.
float glassMask(float2 uv) {
    float x=abs(uv.x*1024-512);
    float y=(1-uv.y)*1536;
    float centre=min(min(124-x,120-y),min(y-30,163-x-y));
    float outer=min(min(x-155,329-x),min(y-44,125-y));
    outer=min(outer,min(x+y-281,425-x-y));
    outer=min(outer,min(y+247-x,x-y-34));
    return smoothstep(-1,1,max(centre,outer));
}
#endif
