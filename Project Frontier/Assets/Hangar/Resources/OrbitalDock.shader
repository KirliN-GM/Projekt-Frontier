Shader "Frontier/OrbitalDock"
{
 Properties {
    [NoScaleOffset] _Wear("Hull",2D)="white" {}
    [NoScaleOffset] _Clouds("Clouds",2D)="black" {}
 }
 SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
 Pass {
  Tags { "LightMode"="UniversalForwardOnly" }
  Cull Off
  HLSLPROGRAM
  #pragma target 3.0
  #pragma vertex Vert
  #pragma fragment Frag
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
  #include "../Orbit.hlsl"
  #include "../CoverFade.hlsl"
  TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
  TEXTURE2D(_Clouds); SAMPLER(sampler_Clouds);

  struct V {float4 p:POSITION;float3 n:NORMAL;half4 c:COLOR;};
  struct F {float4 p:SV_POSITION;float3 local:TEXCOORD0;float3 n:TEXCOORD1;
            float3 sight:TEXCOORD2;half4 c:COLOR;float2 uv:TEXCOORD3;};
  F Vert(V v) {
    F o;
    o.local=v.p.xyz;
    o.p=TransformObjectToHClip(o.local);
    o.sight=TransformObjectToWorld(o.local)-GetCameraPositionWS();
    o.n=v.n;
    o.c=half4(v.c.rgb*v.c.rgb,v.c.a);
    float3 a=abs(v.n);
    o.uv=(a.y>.65?v.p.xz:a.x>.65?v.p.zy:v.p.xy)*.35;
    return o;
  }

  // Stereographic charts keep stellar discs circular out to the horizon.
  // Correct the scale per ray and filter the cores at the rendered resolution.
  half pinLights(float2 uv, float scale, float width, float cutoff)
  {
    float2 grid=uv*scale;
    float seed=orbitHash(floor(grid));
    float2 delta=frac(grid)-.19-.62*frac(seed*float2(23.7,51.9));
    float r=width*scale;
    float rr=dot(delta,delta)/(r*r);
    return step(cutoff,seed)*(.21+.79*frac(seed*37.81))*
           (exp2(-rr)+.064*exp2(-.18*rr));
  }

  half3 Horizon(float3 d)
  {
    const float3 axis=normalize(float3(-.212,-.268,1));
    const float3 east=normalize(float3(1,0,.212));
    const float3 north=cross(axis,east);
    float2 p=float2(dot(d,east),dot(d,north))/.565;
    float h=1-dot(p,p);
    float facing=dot(axis,d);
    float pixelWidth=min(length(ddx(d)),length(ddy(d)));
    half3 col=half3(.002,.003,.009);
    if(facing<.76 || h<0)
    {
        float2 q=float2(d.x*2.7+d.y*.8,d.y*3.1-d.z*.6);
        float gas=orbitNoise(q+orbitNoise(q*2.57))*.72+orbitNoise(q*4.8)*.28;
        col+=half3(.064,.096,.31)*gas*gas*gas;
        float invScale=rcp(1+abs(d.z));
        float2 sky=d.xy*invScale+step(0,d.z)*2;
        float width=max(.00076,pixelWidth*.61)*invScale;
        col+=half3(.63,.82,1)*pinLights(sky,77,width,.81);
        col+=half3(1,.92,.79)*pinLights(sky+.48,49,width*1.23,.86);
        float3 moon=normalize(float3(-.25,.182,-1));
        if(dot(d,moon)>.988)
        {
            float2 uv=float2(dot(d,normalize(float3(1,0,-.25))),dot(d,normalize(cross(moon,float3(1,0,-.25)))))/.111;
            half lunar=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,(uv*.5+.5)*float2(.25,1),.6).b;
            col=lerp(col,half3(.006,.009,.031)+lunar*half3(.95,.83,.68),1-smoothstep(.98,1,dot(uv,uv)));
        }
    }
    else
    {
        float z=sqrt(h);
        // Approximate azimuthal equidistant coordinates. Each radius maps
        // monotonically from centre to limb, so no terrain folds into stripes.
        float2 globe=p*(1+(1-z)*(.33+.24*(1-z)));
        float2 land=globe*float2(4.7,4.1)+float2(7.46,3.25);
        float continent=orbitNoise(land);
        float ridge=orbitNoise(land*3.94+continent*1.6);
        float dust=orbitNoise(land*13.8+ridge*2.2);
        half sea=1-smoothstep(.27,.36,.58*continent+.28*ridge+.14*dust);
        half3 ground=lerp(half3(.32,.069,.016),half3(1.28,.65,.22),ridge*.52+dust*.48);
        ground=lerp(ground,half3(.012,.065,.115),sea);
        // Wind-swept cirrus in an independent layer above the ochre plains.
        float2 wind=float2(globe.x-.22*globe.y,globe.y+.22*globe.x)*float2(3.35,12.4);
        float curl=orbitNoise(globe*4.85+1.79);
        wind+=float2(.78,2.1)*curl;
        float cloud=orbitNoise(wind);
        float wisp=orbitNoise(wind*3.75+cloud*1.82);
        half veil=smoothstep(.52,.86,.54*cloud+.31*wisp+.15*dust);
        half3 daylight=lerp(ground,half3(1.10,1.05,1.02),veil*.83);
        float lum=saturate(dot(float3(p,z),float3(-.81,.59,-.34)));
        col=daylight*(.07+lum)+half3(.01,.023,.09)*(1-z);
        col+=half3(.048,.167,.46)*exp2(-z*5);
    }
    float edge=abs(h);
    float sunrise=length(p-float2(-.786,.618));
    half3 glow=half3(.043,.23,.88)*exp2(-edge*13)+half3(.65,.94,1.38)*exp2(-edge*84);
    glow+=half3(1,.39,.11)*(1.38*exp2(-sunrise*7)+4*exp2(-sunrise*39));
    glow+=half3(1,.62,.34)*exp2(-abs(p.y-.618)*215-sunrise*3.9);
    return col + glow*smoothstep(.76,.802,facing);
  }

  half4 Frag(F i):SV_Target
  {
    float3 d=normalize(i.sight);
    if(i.c.a<.02h) return half4(Horizon(d),1);
    FrontierCoverFade(GetCameraPositionWS()+i.sight,i.p.xy,1.0);
    if(i.c.a<.4h)
    {
        half bright=1.36;
        if(i.c.a<.155h) bright=.22h+2.25h*pow(saturate(sin(_Time.y*4.8)),5);
        else if(i.c.a<.23h) bright=.2h+2.25h*pow(saturate(cos(i.local.z*.7+_Time.y*4.7)),5);
        return half4(i.c.rgb*bright,1);
    }
    float3 n=normalize(i.n);
    half3 lamp=normalize(half3(-.64,.52,.56));
    half ndl=saturate(dot(n,lamp));
    half rim=pow(1-saturate(dot(n,-d)),3);
    half spec=pow(saturate(dot(n,normalize(lamp-d))),34);
    half3 marks=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,i.uv).rgb;
    half3 plating=i.c.rgb*(.46+.76*marks.r+.27*marks.b);
    if(i.c.a<.6h)
    {
        float2 g=abs(frac(i.uv*12)-.5);
        plating=half3(.013,.072,.15)*(.51+marks.r+.22*saturate(n.y));
        plating*=.66+.34*smoothstep(0,.09,min(g.x,g.y));
        return half4(plating+rim*half3(.082,.2,.29)+spec*.29,1);
    }
    if(i.c.a<.8h)
    {
        float stripe=frac(dot(i.uv,float2(6.6,4.7)));
        plating*=.12+.88*smoothstep(.40,.46,stripe)*(1-smoothstep(.92,.99,stripe));
    }
    half3 rgb=plating*(half3(.24,.34,.55)+.13*n.y+ndl*half3(1.09,.83,.57));
    rgb+=spec*(.08+.31*marks.b)*half3(1,.73,.41)+rim*half3(.061,.108,.19);
    if(abs(i.local.y)<.055)
    {
        float r=length(i.local.xz);
        float lane=abs(abs(i.local.x)-7.12);
        rgb+=half3(.021,.34,.62)*(.23*exp2(-lane*3)+.19*exp2(-abs(r-6.1)*4));
        rgb*=1-.36*exp2(-abs(abs(i.local.x)-9.52)*1.6);
    }
    return half4(rgb,1);
  }
  ENDHLSL
 }
 }
 FallBack Off
}
