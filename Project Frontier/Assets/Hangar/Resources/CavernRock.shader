Shader "Frontier/Cavern relief"
{
    Properties
    {
        [NoScaleOffset] _Stone("Relief",2D)="gray" {}
        _Mist("Atmosphere",Color)=(.2,.3,.4,1)
        _Cave("Entrance Exit Ice Spores",Vector)=(0,30,0,0)
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            CBUFFER_START(UnityPerMaterial)
                float4 _Mist, _Cave;
            CBUFFER_END
            #include "../CoverFade.hlsl"
            TEXTURE2D(_Stone); SAMPLER(sampler_Stone);
            struct V { float4 pos:POSITION; half4 c:COLOR; float2 uv:TEXCOORD0; };
            struct F { float4 pos:SV_POSITION; float3 local:TEXCOORD0; float3 ray:TEXCOORD1;
                half4 c:COLOR; half2 edge:TEXCOORD2; };

            F Vert(V v)
            {
                F o;
                float3 w=TransformObjectToWorld(v.pos.xyz);
                o.pos=TransformWorldToHClip(w);
                o.local=v.pos.xyz;
                o.ray=GetCameraPositionWS()-w;
                o.c=half4(v.c.rgb*v.c.rgb,v.c.a);
                o.edge=half2(v.uv.x,min(v.uv.y,_Cave.y-_Cave.x-v.uv.y));
                return o;
            }

            half4 Frag(F i):SV_Target
            {
                if(_FrontierDeckMarker.z>.5) clip(2.2h-i.edge.x);
                FrontierCoverFade(GetCameraPositionWS()-i.ray,i.pos.xy,1.1);
                half3 eye=normalize(i.ray);
                float3 normal=normalize(cross(ddy(i.local),ddx(i.local)));
                half3 n=normal*(dot(normal,eye)>0?1:-1);
                float3 u=i.local*float3(.118,.147,.118);
                u.y+=.051*u.x+.036*u.z;
                half3 weights=n*n;
                weights*=weights;
                weights/=max(.01h,dot(weights,half3(1,1,1)));
                half3 g=SAMPLE_TEXTURE2D(_Stone,sampler_Stone,u.zy).rgb*weights.x
                    +SAMPLE_TEXTURE2D(_Stone,sampler_Stone,u.xz).rgb*weights.y
                    +SAMPLE_TEXTURE2D(_Stone,sampler_Stone,u.xy).rgb*weights.z;
                half3 lightDir=half3(-.523,.766,.374);
                half3 lit=normalize(n+half3(g.r-.5,g.g-.5,g.b-.5)*.81h);
                half direct=saturate(dot(lit,lightDir));
                half highlight=pow(saturate(dot(normalize(lightDir+eye),lit)),24.0h);
                half facing=saturate(dot(n,eye));
                half rim=(1-facing)*(1-facing);
                half deep=smoothstep(.0h,7.0h,i.edge.y)*(1-smoothstep(9.5h,12.0h,i.edge.x));
                half seam=frac(i.local.y*.41+i.local.z*.039+g.b*.28);
                half bed=.76h+.43h*smoothstep(.06h,.74h,seam);
                half3 albedo=i.c.rgb*(.43h+g.b*1.14h)*bed;
                half3 tint=lerp(half3(.33,.29,.26),half3(.19,.28,.44),_Cave.z);
                half3 bounce=lerp(tint,half3(.13,.12,.33),_Cave.w);
                half3 c=albedo*(bounce+direct*(1-.76h*deep)+.08h*lit.y);
                c+=half3(.06,.13,.22)*rim*(1+_Cave.z);
                c+=highlight*(.04h+.67h*_Cave.z);
                if(i.c.a<.2h)
                {
                    half glow=.5h+.5h*sin(_Time.y*1.9+i.local.z*.72+i.local.x*.43);
                    c=i.c.rgb*(.91h+.64h*glow+rim);
                }
                half haze=smoothstep(28,114,length(i.ray));
                return half4(lerp(c,_Mist.rgb,haze),1);
            }
            ENDHLSL
        }
    }
}
