Shader "Frontier/Cinder colony"
{
    Properties
    {
        [PerRendererData] _BeastPulse ("Tell, hit, collapse, anger",Vector)=(0,0,0,0)
        [PerRendererData] _BeastCycle ("Clock, strike, open throat",Vector)=(0,0,0,0)
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../Fallen.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _BeastPulse;
                float4 _BeastCycle;
            CBUFFER_END
            TEXTURE2D(_DuneShadow);
            SAMPLER(sampler_DuneShadow);
            struct Attributes
            {
                float4 vertex : POSITION;
                float3 normal : NORMAL;
                float3 rest : TEXCOORD0;
                half4 paint : COLOR;
            };
            struct Data
            {
                float4 pos : SV_POSITION;
                half3 normal : TEXCOORD0;
                half3 view : TEXCOORD1;
                float3 rest : TEXCOORD2;
                half4 paint : COLOR;
                half4 light : TEXCOORD3;
            };
            Data Vert(Attributes v)
            {
                Data o;
                if (_BeastPulse.z>0) v.vertex.y=max(-.988,v.vertex.y);
                float3 p=TransformObjectToWorld(v.vertex.xyz);
                o.pos=TransformWorldToHClip(p);
                o.normal=TransformObjectToWorldNormal(v.normal);
                float3 view=GetWorldSpaceViewDir(p);
                o.view=view;
                o.rest=v.rest;
                o.paint=v.paint;
                float2 st=float2(p.x/80+.5,(p.z-576)/320);
                float occ=SAMPLE_TEXTURE2D_LOD(_DuneShadow,sampler_DuneShadow,st,0).r;
                float wave=sin(v.rest.z*3+_BeastCycle.x*(6+_BeastPulse.w*7));
                o.light=half4(saturate(1-occ*.76),saturate(p.y*1.6),.5+.5*wave,saturate((length(view)-22)/89));
                return o;
            }

            half chip(float3 p)
            {
                float3 q=frac(floor(p)*float3(.1031,.103,.0973));
                q+=dot(q,q.yzx+33.33);
                return frac((q.x+q.y)*q.z);
            }
            half4 Frag(Data i):SV_Target
            {
                half warn=_BeastPulse.x,hit=_BeastPulse.y,collapse=_BeastPulse.z,stage=_BeastPulse.w;
                half3 n=normalize(i.normal);
                half3 eye=normalize(i.view);
                half3 fallen=fallenFinish(i.paint.rgb,n,eye,step(.8h,i.paint.a))*(.62h+.58h*i.light.x);
                half3 haze=half3(1,.746,.45);
                UNITY_BRANCH if (collapse>=1) return half4(lerp(fallen,haze,i.light.w*.86h),1);
                half3 sun=half3(-.523,.766,.374);
                half3 baseTone=i.paint.rgb*i.paint.rgb;
                half facing=saturate(dot(n,eye));
                half edge=(1-facing)*(1-facing);
                half3 rgb;
                if(i.paint.a>.8h)
                {
                    half3 fire=lerp(baseTone,half3(1,.125,.006),saturate(warn*1.82h));
                    rgb=fire*(1.27h+.79h*i.light.z+.78h*stage+warn*2.7h+_BeastCycle.y);
                    rgb+=half3(.45,.17,.028)*facing*facing*(.25h+stage*.38h+warn);
                    rgb=lerp(rgb,half3(.12h,1.61h,1.15h)*(.92h+.59h*i.light.z),_BeastCycle.z);
                }
                else
                {
                    half metal=step(.16h,i.paint.a)*step(i.paint.a,.36h);
                    half organic=step(.4h,i.paint.a);
                    half mottling=chip(i.rest*float3(96,128,100));
                    half resolve=saturate(1-dot(fwidth(i.rest),float3(13,13,13)));
                    half corrosion=saturate((mottling-.906h)*10.4h)*resolve;
                    baseTone=lerp(baseTone,half3(.14,.052,.017),corrosion*.58h);
                    // Cool reflected sky and warm light bouncing off the sand.
                    half ao=lerp(.44h,1.h,i.light.y);
                    half3 ambient=lerp(half3(.36,.217,.151),half3(.486,.56,.72),saturate(n.y*.68h+.52h));
                    half key=saturate(dot(n,sun))*i.light.x;
                    half3 keyTone=half3(1.19,.982,.736)*key;
                    half spec=saturate(dot(n,normalize(sun+eye)));
                    half lobe=spec*spec;
                    lobe*=lobe;
                    lobe*=lobe;
                    lobe*=lobe;
                    half peak=lobe*lobe;
                    half gleam=(lobe*.056h+peak*(.23h*organic+.47h*metal))*i.light.x;
                    rgb=baseTone*(ambient*ao+keyTone)+half3(1,.89,.77)*gleam;
                    rgb+=edge*(half3(.136,.22,.286)*(.52h+.57h*organic+.43h*metal)+key*.079h)*ao;
                    rgb+=half3(.44,.033,.004)*stage*(.29h*edge+.09h*i.light.z);
                    rgb+=half3(1,.093,.003)*warn*(.114h+.66h*edge+.157h*i.light.z);
                    rgb*=.98h+.06h*mottling*resolve;
                }
                rgb=lerp(rgb,half3(1.75,.65,.26),hit*.8h);
                rgb=lerp(rgb,fallen,collapse);
                rgb=lerp(rgb,haze,i.light.w*.86h);
                return half4(rgb,1);
            }
            ENDHLSL
        }
    }
}
