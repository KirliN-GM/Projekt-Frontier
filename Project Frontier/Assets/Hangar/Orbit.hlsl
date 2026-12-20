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
// Tangent grids on three fixed world planes. Each fades before it can
// stretch across the sphere, including at the poles of the overhead view.
// Neither the camera rotation nor the clock enters any of the hashes.
float orbitStars(float3 ray, float3 w) {
    float3 offset = step(0,ray) * 137; // The opposite hemisphere has its own seeds.
    return dot(w, float3(stars(ray.zy * 32.5 + float2(14,32) + offset.x, 460),
                         stars(ray.xz * 33.2 + float2(68,17) + offset.y, 460),
                         stars(ray.xy * 32.7 + float2(20,50) + offset.z, 460)));
}

// The colony subtends 57 degrees, centred twenty degrees below the bow.
// Reconstruct the round limb once for all observation ports and the hull.
half3 colonyHorizon(float3 ray, half3 space) {
    const float3 axis = float3(0,-.34202014,.93969262);
    float facing = dot(ray,axis);
    if (facing < .815) return space;
    float2 p = float2(ray.x, dot(ray, float3(0,.93969262,.34202014))) / .48;
    float h = 1 - dot(p,p);
    float dawn = saturate(.48 - .46 * p.x);
    half3 col = space;
    if (h > 0) {
        float2 band = float2(4.5*p.x, 3.2*p.y + 2.4*sqrt(h));
        float land = orbitNoise(band);
        float ridge = orbitNoise(band*3.1 + land*1.6);
        float dust = orbitNoise(band*9.3 + ridge*1.7);
        float coast = smoothstep(.44,.55,.55*land + .3*ridge + .15*dust);
        half3 ocean = half3(.004,.023,.097) + half3(.037,.133,.28) * dawn;
        half3 soil = lerp(half3(.030,.042,.085),half3(.77,.42,.225),dawn*dawn);
        col = lerp(ocean,soil*(.36+1.24*dust),coast);
        float cloud = smoothstep(.54,.79,.43*ridge+.57*dust);
        col = lerp(col,half3(.69,.78,.96), cloud*(.27+.63*dawn));
    }
    float edge = abs(h);
    col += half3(.035,.21,.76)*exp2(-edge*18) + half3(.45,.82,1.3)*exp2(-edge*105);
    col += half3(1,.49,.11) * exp2(-abs(p.x+.68)*11-edge*26);
    return col;
}

half3 orbitalSky(float3 ray) {
    // Smooth spherical gas fields without longitude seams.
    float2 field = float2(ray.x*1.63 + ray.z*.73, ray.y*1.98 - ray.x*.43);
    float gas = orbitNoise(field+orbitNoise(field*2.7))*.68+.32*orbitNoise(field*4);
    half3 col = half3(.002,.003,.014) + half3(.084,.062,.34)*(gas*gas*gas);
    float3 weight = smoothstep(.30,.81,abs(ray));
    col += half3(.58,.73,1) * orbitStars(ray,weight);
    col += half3(.96,.91,1) * orbitStars(-.52 * ray,weight);

    if (ray.z > .60) col = colonyHorizon(ray,col);
    // A single, smaller moon off the stern. Both bodies stay at infinity.
    const float3 moon = normalize(float3(-.25,.182,-1));
    float facing = dot(moon,ray);
    if (facing > .984) {
        const float3 east = normalize(float3(-1,0,.25));
        float2 p = float2(dot(ray,east),dot(ray,cross(moon,east))) / .115;
        float r = length(p);
        half3 tone = half3(.96,.39,.116);
        float3 n = float3(p,sqrt(saturate(1-r*r)));
        float light = saturate(dot(n,float3(-.69,.67,.26)));
        float2 band = float2(n.x+7.86,n.y+n.x*.27);
        float terrain = orbitNoise(band*6)+.36*orbitNoise(band*16);
        float bands = .52+.19*sin(band.y*48+terrain*5)+.22*terrain;
        float rim = pow(1-n.z,3);
        half3 planet = half3(.004,.006,.02)+tone*bands*light+half3(.7,.82,1)*rim*(light+.08);
        col = lerp(planet,col,smoothstep(.991,1.008,r));
        col += tone*exp2(-abs(1-r)*17)*(.1+light*.54);
    }
    return col;
}

// The metal frame stays in atlas space. Only the glass reveals the sky.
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
