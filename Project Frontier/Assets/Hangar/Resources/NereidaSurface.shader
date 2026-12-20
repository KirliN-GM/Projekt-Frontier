Shader "Frontier/Nereida Hydro Works"
{
    Properties
    {
        _Current ("Wave normal, caustic field, noise", 2D) = "gray" {}
        _Plating ("Oxidised paint", 2D) = "white" {}
        _Rock ("Faults", 2D) = "gray" {}
        _Flow ("Seconds, sluice, player X, player Z", Vector)=(0,0,0,0)
        _Detail ("Detail",Float)=1
    }
    SubShader
    {
        Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma target 3.0
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Current); SAMPLER(sampler_Current);
            TEXTURE2D(_Plating); SAMPLER(sampler_Plating);
            TEXTURE2D(_Rock); SAMPLER(sampler_Rock);
            CBUFFER_START(UnityPerMaterial)
                float4 _Flow;
                float _Detail;
            CBUFFER_END
            float4 _FrontierDeckMarker;
            struct V {float4 p:POSITION; float3 n:NORMAL; float2 uv:TEXCOORD0; half4 c:COLOR;};
            struct F {float4 pos:SV_POSITION; float3 p:TEXCOORD0; half3 n:TEXCOORD1; float2 uv:TEXCOORD2; half4 c:COLOR; float3 eye:TEXCOORD3;};
            F Vert(V v)
            {
                F i;
                float3 w=TransformObjectToWorld(v.p.xyz);
                i.pos=TransformWorldToHClip(w);
                i.p=w-float3(0,0,600);
                i.n=TransformObjectToWorldNormal(v.n);
                i.eye=GetCameraPositionWS()-w;
                i.c=half4(v.c.rgb*v.c.rgb,v.c.a);
                i.uv=v.uv;
                return i;
            }
            half3 Pool(float2 p, float2 bank, half3 v, half3 baseTone, half nearView, float t)
            {
                // Advection at two orientations, a projected caustic layer and
                // a distorted reflection of the cool aperture and amber ducts.
                float2 st=p*.114;
                half4 a=SAMPLE_TEXTURE2D(_Current,sampler_Current,st+float2(t*.012,-t*.032));
                half4 b=SAMPLE_TEXTURE2D(_Current,sampler_Current,st.yx*1.72+float2(t*.023,t*.015));
                half2 slope=(a.rg+b.gr-1)*.32;
                half caust=a.b*.63h+b.b*.38h;
                float2 delta=p-_Flow.zw;
                float dist=length(delta);
                float ripple=sin(14*dist-5*t)*saturate(1-dist*.49)*saturate(dist*2.2);
                slope+=ripple*delta*.083;
                half3 wave=normalize(half3(slope.x,1,slope.y));
                half3 r=reflect(-v,wave);
                half grazing=saturate(1.05h-dot(wave,v));
                float2 uv=p+.67*slope;
                half4 dirt=SAMPLE_TEXTURE2D(_Plating,sampler_Plating,uv*.129);
                half shade=saturate((bank.y-abs(bank.x))*.19);
                float2 grid=abs(frac(uv/float2(2.4,2.1))-.5);
                half seam=smoothstep(.467,.493,max(grid.x,grid.y)) * nearView;
                half3 steel=baseTone*(.70h+.36h*dirt.r-.37h*seam);
                half wetness=1;
                // The flooded chamber exposes the salvage bed progressively,
                // leaving shallow pools in its two gutters.
                if (p.y>199.9 && p.y<300)
                    wetness=smoothstep(.05,.46,1.05-_Flow.y*1.39+a.a*.45+.45*smoothstep(8,14,abs(bank.x)));
                half foam=smoothstep(.38,.75,a.a*.67+b.a*.33-shade*.64);
                half3 bottom=steel*.30h+half3(.004,.108,.118)*(shade*.85h+.18h);
                half3 caustic=half3(.105,.44,.39)*caust*(.27h+.73h*nearView);
                half fres=.11h+.76h*grazing*grazing*grazing;
                half aperture=smoothstep(.21h,.92h,r.y);
                half3 reflection=lerp(half3(.009,.058,.081),half3(.22,.62,.64),aperture);
                float streak=abs(frac((p.x+.85*r.x+3.1*slope.x)*.142)-.5);
                reflection+=half3(.67,.25,.055)*smoothstep(.405,.50,streak)*(.18h+.82h*b.a);
                half glint=saturate(dot(r,half3(-.479,.708,.518)));
                half3 bright=half3(1,.95,.73)*(.46*pow(glint,25)+1.55*pow(glint,172));
                half3 water=lerp(bottom+caustic,reflection,fres)+bright+foam*half3(.26,.65,.6);
                half shadow=smoothstep(.19,.35,frac((p.y+.12*p.x)*.08));
                if (p.y>150 && p.y<200)
                {
                    float2 f=float2(bank.x,p.y-175);
                    float2 spin=float2(cos(t*.55),sin(t*.55));
                    shadow=.5+.5*sin(dot(normalize(f+.003),spin)*15.0);
                }
                half3 patina=lerp(half3(.13,.21,.23),half3(.51,.32,.15),smoothstep(.51,.82,dirt.g));
                return lerp(patina*(.47+.45*dirt.r-.32*seam),water,wetness)
                    * (.65h+.27h*shade+.08h*shadow);
            }
            half4 Frag(F i):SV_Target
            {
                float3 p=i.p;
                float t=_Flow.x;
                float len=length(i.eye);
                half3 v=i.eye/max(.001,len);
                half3 n=normalize(i.n);
                if (dot(n,v)<0)n=-n;
                half nearView=1-smoothstep(19,54,len);
                half kind=i.c.a;
                half3 tone=i.c.rgb;
                half3 rgb;
                if (_FrontierDeckMarker.z>.5 && p.y>.6)
                {
                    float lift=GetCameraPositionWS().y-_FrontierDeckMarker.w;
                    float2 eyeDelta=GetCameraPositionWS().xz-_FrontierDeckMarker.xy;
                    float2 away=i.eye.xz-eyeDelta*saturate(i.eye.y/max(.1,lift));
                    clip(max(length(away)-2-.12*p.y,i.eye.y-lift+.24));
                }
                UNITY_BRANCH if (kind<.15h)
                {
                    half signal=sin(p.z*.58-t*2.5);
                    rgb=tone*(1.12h+.65h*signal*signal);
                }
                else if (kind<.25h)
                {
                    half sky=saturate(reflect(-v,n).y+.45h);
                    rgb=tone*(.47h+sky)+half3(.02,.13,.22)*pow(1-saturate(dot(n,v)),3);
                }
                else if (kind<.35h)
                {
                    float2 uv=i.uv*float2(.088,.115);
                    uv.y+=p.x*.006+p.z*.003;
                    half3 r=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,uv).rgb;
                    half3 d=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,uv*2.63).rgb;
                    half2 bump=(r.rg-.5h)+(d.rg-.5h)*.59h;
                    n=normalize(n+half3(bump.x,bump.y,bump.x)*1.12h);
                    half shaft=saturate(.31h+dot(n,half3(-.479,.708,.518)));
                    half light=smoothstep(2,27,p.y);
                    half3 bed=lerp(half3(.24,.51,.58),half3(1.24,.79,.51),light);
                    rgb=tone*bed*(.36h+shaft)*(.36h+r.b*.72h+d.b*.43h);
                    rgb+=half3(.017,.106,.12)*r.b*(1-light);
                }
                else if (kind<.45h)
                {
                    float2 uv=i.uv;
                    half4 c=SAMPLE_TEXTURE2D(_Current,sampler_Current,float2(uv.x*1.73,p.y*.098+t*.82));
                    half4 d=SAMPLE_TEXTURE2D(_Current,sampler_Current,float2(uv.x*3.86+c.r*.07,p.y*.031+t*.345));
                    half streak=c.a*.42+d.a*.57;
                    half edge=saturate(abs(uv.x-.5)*2);
                    clip(.98-edge+(d.a-.5)*.24);
                    half froth=1-smoothstep(.1,2.5,p.y-c.a*1.3);
                    rgb=lerp(half3(.002,.106,.16),half3(.47,.91,1),smoothstep(.24,.77,streak));
                    rgb+=half3(.32,.44,.51)*froth+half3(.24,.31,.36)*pow(edge,3);
                    rgb*=tone;
                }
                else if (kind<.55h)
                {
                    rgb=Pool(p.xz,i.uv,v,tone,nearView,t);
                }
                else
                {
                    half3 grain=SAMPLE_TEXTURE2D(_Plating,sampler_Plating,i.uv*.215).rgb;
                    if (kind<.65h) tone*=lerp(.075h,1.0h,step(.44h,frac(dot(i.uv,float2(1.38,.93)))));
                    half oxide=smoothstep(.56h,.83h,grain.g);
                    half sky=saturate(.58h+.51h*n.y);
                    half direct=saturate(dot(n,half3(-.479,.708,.518)));
                    half rim=1-saturate(dot(n,v));
                    half spec=pow(saturate(dot(normalize(v+half3(-.479,.708,.518)),n)),32);
                    tone=lerp(tone,half3(.31,.123,.039),oxide*.61h);
                    rgb=tone*(.54h+.58h*grain.r)*(half3(.16,.29,.39)+sky*half3(.21,.32,.33)+direct*half3(.91,.73,.55));
                    rgb+=rim*rim*half3(.035,.087,.104)+spec*(.16+.44*grain.b);
                    rgb*=.64h+.36h*saturate(p.y*.77+.34);
                }
                float band=sin(.177*p.z+.053*p.x-.117*p.y);
                half shaft=smoothstep(.44,1,band);
                if(kind>.25h)rgb*=lerp(half3(.77,.85,.96),half3(1.24,1.13,1.02),shaft);
                half high=smoothstep(3,29,p.y);
                half haze=smoothstep(7,119,len);
                half3 air=lerp(half3(.067,.232,.283),half3(.343,.529,.56),high);
                rgb+=half3(.022,.065,.057)*shaft*smoothstep(2,40,len);
                return half4(lerp(max(rgb,0),air,haze),1);
            }
            ENDHLSL
        }
    }
}
