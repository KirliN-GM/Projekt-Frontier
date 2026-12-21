Shader "Frontier/Core Polarity"
{
    Properties
    {
        [NoScaleOffset] _Rock("Rock veins",2D)="gray"{}
        [NoScaleOffset] _Wear("Alloy",2D)="gray"{}
        [NoScaleOffset] _Lake("Surface waves",2D)="gray"{}
        _Mist("Atmosphere",Vector)=(0,0,0,0)
        _Clock("Motion",Vector)=(0,0,0,0)
    }
    SubShader
    {
        Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../CoverFade.hlsl"
            #include "../IndustrialLight.hlsl"
            TEXTURE2D(_Rock); SAMPLER(sampler_Rock);
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Lake); SAMPLER(sampler_Lake);
            CBUFFER_START(UnityPerMaterial)
                float4 _Mist, _Clock;
            CBUFFER_END
            struct V {float4 p:POSITION;float3 n:NORMAL;float2 uv:TEXCOORD0;half4 paint:COLOR;};
            struct F {float4 pos:SV_POSITION;float3 p:TEXCOORD0;half3 n:TEXCOORD1;
                      float2 uv:TEXCOORD2;half4 tint:COLOR;float3 ray:TEXCOORD3;};
            F Vert(V v)
            {
                F i;
                float3 p=TransformObjectToWorld(v.p.xyz);
                if(v.paint.a>.46 && v.paint.a<.51)
                {
                    float t=_Clock.x+p.z*.091;
                    float bell=.49*sin(t*1.32+p.y*.23);
                    p+=float3(2.4*sin(t*.54)+.31*cos(p.y*1.06+t*2),
                              .72*sin(t)+bell,.84*cos(t*.81));
                }
                i.ray=GetCameraPositionWS()-p;
                i.pos=TransformWorldToHClip(p);
                i.p=p-float3(0,0,600);
                i.n=TransformObjectToWorldNormal(v.n);
                i.uv=v.uv;
                i.tint=half4(v.paint.rgb*v.paint.rgb,v.paint.a);
                return i;
            }
            half3 Lake(float2 p,half3 view,float t)
            {
                float2 st=p*.097;
                half4 a=SAMPLE_TEXTURE2D(_Lake,sampler_Lake,st+float2(-t*.012,t*.026));
                half4 b=SAMPLE_TEXTURE2D(_Lake,sampler_Lake,st.yx*1.43+float2(t*.026,-t*.023));
                half2 slope=(a.rg+b.gr-1)*.39;
                half3 n=normalize(half3(slope.x,1,slope.y));
                half3 r=reflect(-view,n);
                half grazing=saturate(1.05-dot(n,view));
                float2 uv=p+.78*slope;
                half3 below=half3(.002,.021,.062)+half3(.004,.099,.176)*a.b*b.b;
                half3 above=lerp(half3(.003,.084,.162),half3(.018,.012,.063),saturate(r.y*1.8));
                float f=abs(frac((p.y+3*r.z+7*slope.y)*.108)-.5);
                float g=abs(frac((p.x+2*r.x+8*slope.x)*.157)-.5);
                above+=half3(.063,.674,1)*smoothstep(.341,.49,f)*(.19+.76*b.a);
                above+=half3(.49,.062,.77)*smoothstep(.396,.49,g)*(.31+.69*a.a);
                half3 foam=half3(.11,.53,.85)*smoothstep(.57,.978,a.b*b.b);
                return lerp(below,above,.27+.57*grazing*grazing)+foam;
            }

            half4 Frag(F i):SV_Target
            {
                FrontierCoverFade(GetCameraPositionWS()-i.ray,i.pos.xy,1.0);
                float3 p=i.p;
                float t=_Clock.x;
                float range=length(i.ray);
                half3 v=i.ray/max(.001,range);
                half3 n=normalize(i.n);
                if(dot(n,v)<0)n=-n;
                half3 paint=i.tint.rgb;
                half mode=i.tint.a;
                half3 c;
                half rim=pow(saturate(1-dot(n,v)),2.6);
                half light=saturate(dot(n,half3(-.523,.766,.374)));
                half gloss=pow(saturate(dot(n,normalize(v+half3(-.523,.766,.374)))),27);
                float2 st=abs(n.y)>.68?p.xz:float2(abs(n.z)>abs(n.x)?p.x:p.z,p.y);
                if(_Clock.w>.5 && p.y>3 && abs(i.ray.x)<9 && abs(i.ray.z)<9)clip(-1);
                UNITY_BRANCH if(mode<.084)
                {
                    c=Lake(p.xz,v,t);
                }
                else if(mode<.20)
                {
                    half wave=.56+.44*sin(p.y*.54+p.z*.48-t*2.6);
                    c=paint*(1.12+.94*wave)+.045;
                }
                else if(mode<.37)
                {
                    // A radial plasma ribbon circulating under the sphere.
                    half noise=SAMPLE_TEXTURE2D(_Lake,sampler_Lake,p.xy*.11+float2(.03*t,.071*t)).b;
                    half bands=pow(saturate(.5+.5*cos(t*2.1-p.y*1.74+noise*5.2)),3);
                    c=paint*(.46+.76*bands+noise*.99)+half3(1,.67,.26)*rim*1.75;
                }
                else if(mode<.69)
                {
                    half4 vein=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,st*.28);
                    half bars=pow(saturate(.5+.5*sin(i.uv.x*181+vein.b*1.6)),4);
                    half pulse=.54+.46*sin(.57*p.x+.47*p.y+.28*p.z-t*2.6);
                    if(mode<.51)
                    {
                        c=paint*(.44+.5*pulse+.66*bars);
                        c+=rim*half3(.29,.77,1);
                    }
                    else if(mode<.61)
                    {
                        c=paint*(.59+.69*bars+.57*pulse);
                        c+=half3(.17,.21,.23)*bars;
                    }
                    else
                    {
                        half pores=smoothstep(.56,.74,vein.g*.69+vein.b*.31);
                        c=paint*(.093+.63*light+.19*vein.r+.35*rim);
                        c+=pores*paint*(.36+.56*pulse);
                        c+=half3(.09,.31,.52)*rim+.17*gloss;
                    }
                }
                else if(mode<.819)
                {
                    half detail=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,st*float2(.44,.082)).r;
                    c=paint*(.19+.41*detail+.34*light)+half3(.073,.251,.38)*rim;
                }
                else if(mode<.933)
                {
                    half3 wear=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,st*.23).rgb;
                    half up=saturate(n.y);
                    half3 reflection=lerp(half3(.23,.18,.36),half3(.84,.72,.54),up);
                    c=paint*(.41+wear.r*.59)*(reflection+half3(1,.81,.62)*light);
                    c+=half3(.19,.109,.04)*rim+half3(1,.86,.54)*gloss*(.31+.3*wear.b);
                    c+=half3(.094,.074,.21)*smoothstep(.923,.99,rim);
                }
                else
                {
                    half3 fault=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,st*.135).rgb;
                    half3 grit=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,st*.47).rgb;
                    half relief=saturate(.21+.53*fault.r+.42*grit.b);
                    half glow=pow(saturate(.5+.5*cos(.61*p.y-.18*t+.35*p.z+fault.b*4)),5);
                    c=paint*(.22+.83*light)*relief;
                    c+=half3(.007,.082,.135)*rim;
                    c+=half3(.006,.114,.144)*glow*smoothstep(.42,.79,fault.b);
                }
                half fog=smoothstep(12,_Clock.z,range);
                half3 mist=_Mist.rgb;
                if(_Mist.w<.5)mist+=half3(.094,.034,.016)*smoothstep(41,144,range);
                c=industrialLight(c,p+float3(0,0,600),mode>=.084 && mode<.2?1:0);
                return half4(lerp(max(c,0),mist,fog),1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
