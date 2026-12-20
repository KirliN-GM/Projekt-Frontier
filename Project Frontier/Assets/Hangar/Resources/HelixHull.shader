Shader "Frontier/Helix Salvage Alloy"
{
    Properties
    {
        _Wear ("Panel detail",2D)="gray"{}
        _Rock ("Asteroid relief",2D)="gray"{}
        _State ("Clock and detail",Vector)=(0,1,0,0)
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
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Rock); SAMPLER(sampler_Rock);
            CBUFFER_START(UnityPerMaterial)
                float4 _State;
            CBUFFER_END
            float4 _FrontierDeckMarker;
            struct V {float4 p:POSITION; float3 n:NORMAL; float2 uv:TEXCOORD0; half4 c:COLOR;};
            struct F {float4 pos:SV_POSITION; float3 p:TEXCOORD0; half3 n:TEXCOORD1; float2 uv:TEXCOORD2; half4 c:COLOR; float3 eye:TEXCOORD3;};
            F Vert(V v)
            {
                F i;
                float3 w=TransformObjectToWorld(v.p.xyz);
                i.pos=TransformWorldToHClip(w);
                i.p=w;
                i.n=TransformObjectToWorldNormal(v.n);
                i.eye=GetCameraPositionWS()-w;
                i.c=half4(v.c.rgb*v.c.rgb,v.c.a);
                i.uv=v.uv;
                return i;
            }
            half4 Frag(F i):SV_Target
            {
                float t=_State.x;
                float range=length(i.eye);
                if (_FrontierDeckMarker.z>.5 && i.p.y>.72 && range<28)
                {
                    float lift=GetCameraPositionWS().y-_FrontierDeckMarker.w;
                    float2 eyeDelta=GetCameraPositionWS().xz-_FrontierDeckMarker.xy;
                    float2 diff=i.eye.xz-eyeDelta*saturate(i.eye.y/max(.1,lift));
                    clip(max(length(diff)-1.9-.11*i.p.y,i.eye.y-lift+.26));
                }
                half3 v=i.eye/max(.001,range);
                half3 n=normalize(i.n);
                if(dot(n,v)<0)n=-n;
                const half3 sun=half3(-.727,.501,-.462);
                half3 tint=i.c.rgb;
                half type=i.c.a;
                half3 rgb;
                UNITY_BRANCH if (type<.3h)
                {
                    half pulse=sin(floor(i.p.z*.25)-t*3)*.5h+.5h;
                    if(type<.10h) rgb=tint*(1.15h+.6h*pulse);
                    else if(type<.2h)
                    {
                        // The service arc and fragments strobe only inside
                        // the hull repair bay, outside the traversable deck.
                        float phase=frac(t*.51+floor(i.p.z*.022)*.125);
                        clip(.31-phase);
                        rgb=tint*(1.39+.65*sin(54*t));
                    }
                    else rgb=tint*(.38h+2.7h*pow(pulse,7));
                }
                else
                {
                    float2 uv=i.uv;
                    half smoothMetal=1;
                    if (type>.44h && type<.55h)
                    {
                        float2 st=abs(n.x)>.64?i.p.zy:(abs(n.y)>.62?i.p.xz:i.p.xy);
                        half3 ridges=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,st*.101).rgb;
                        n=normalize(n+half3(ridges.x-.5h,ridges.y-.5h,.5h-ridges.r)*.83h);
                        tint*=.39h+.99h*ridges.b;
                        smoothMetal=.125h;
                    }
                    else
                    {
                        half3 grain=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.219).rgb;
                        half stain=smoothstep(.53h,.91h,grain.g);
                        if(type<.365h)
                        {
                            half hot=saturate(dot(reflect(-v,n),half3(.28,.147,.941))+.18);
                            tint=lerp(tint,half3(.26,.43,.65),hot*hot*.63);
                        }
                        else if(type<.44h)
                        {
                            float2 grid=abs(frac(uv*float2(1.7,.98))-.5);
                            half edge=smoothstep(.435,.491,max(grid.x,grid.y))*(1-saturate(range*.008));
                            tint=lerp(tint,half3(.38,.47,.54),edge);
                            tint*=.72+.24*frac(uv.y*11.6);
                        }
                        else
                        {
                            if(type<.68h)tint*=lerp(.071,1,step(.44,frac(dot(uv,float2(.86,1.34)))));
                            tint=lerp(tint,half3(.125,.057,.032),.54h*stain);
                            tint*=.48h+.72h*grain.r;
                            smoothMetal=grain.b;
                        }
                    }
                    half key=saturate(dot(n,sun));
                    half planet=saturate(dot(n,half3(.28,.147,.941)));
                    half rim=1-saturate(dot(n,v));
                    half gloss=pow(saturate(dot(reflect(-v,n),sun)),28);
                    half3 lit=half3(.127,.178,.319)+key*half3(1.13,1.10,1.03)+planet*half3(.36,.19,.09);
                    rgb=tint*lit+half3(.056,.097,.215)*rim*rim+.57h*gloss*smoothMetal;
                }
                half mist=smoothstep(18,166,range);
                return half4(lerp(rgb,half3(.018,.035,.071),mist*.69),1);
            }
            ENDHLSL
        }
    }
}
