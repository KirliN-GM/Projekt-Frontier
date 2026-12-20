Shader "Frontier/Skylark"
{
    Properties
    {
        [NoScaleOffset] _Wear("Anodised alloy",2D) = "white" {}
        _Power("Drive",Range(0,1)) = 0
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
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            CBUFFER_START(UnityPerMaterial)
                float _Power;
            CBUFFER_END
            struct Varyings
            {
                float4 pos : SV_POSITION;
                float2 uv : TEXCOORD0;
                half3 normal : TEXCOORD1;
                half3 view : TEXCOORD2;
                half4 paint : COLOR;
            };
            Varyings Vert(float3 localPos:POSITION, float3 n:NORMAL, half4 paint:COLOR)
            {
                Varyings o;
                float3 p=TransformObjectToWorld(localPos);
                o.pos=TransformWorldToHClip(p);
                o.normal=TransformObjectToWorldNormal(n);
                o.view=GetWorldSpaceViewDir(p);
                o.paint=half4(paint.rgb*paint.rgb,paint.a);
                float3 side=abs(n);
                o.uv=(side.y>max(side.x,side.z)?localPos.xz:side.x>side.z?localPos.zy:localPos.xy)*.293;
                return o;
            }

            half4 Frag(Varyings i):SV_Target
            {
                half3 n=normalize(i.normal), v=normalize(i.view);
                half3 sun=half3(-.523h,.766h,.374h);
                half3 baseTone=i.paint.rgb;
                half id=i.paint.a;
                half facing=saturate(dot(n,v));
                half fres=(1-facing)*(1-facing);
                half shine=saturate(dot(n,normalize(sun+v)));
                shine*=shine; shine*=shine; shine*=shine; shine*=shine;
                if(id<.24h)
                {
                    half gain=id<.1h ? .18h+2.32h*_Power : 1.68h;
                    return half4(baseTone*gain,1);
                }
                half3 wear=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,i.uv).rgb;
                if(id<.54h)
                {
                    half3 r=reflect(-v,n);
                    half h=r.y+.12h*r.x;
                    half band=saturate(1-abs(h-.12h)*6);
                    half3 glass=lerp(half3(.01h,.021h,.034h),half3(.034h,.132h,.23h),saturate(.6h+h*.72h));
                    glass+=half3(.17h,.36h,.48h)*(.62h*band+fres);
                    glass+=.62h*shine*shine+(.5h-wear.b)*.015h;
                    return half4(glass,1);
                }
                half seam=saturate(.27h+wear.r*.93h);
                half key=saturate(dot(n,sun));
                half3 sky=lerp(half3(.225h,.21h,.22h),half3(.43h,.53h,.69h),saturate(n.y*.58h+.55h));
                half3 color=baseTone*(sky+key*half3(1.13h,.94h,.71h))*seam;
                color+=half3(.21h,.19h,.17h)*shine*shine*(.4h+wear.b);
                color+=fres*half3(.076h,.119h,.163h)+half3(.028h,.017h,.01h)*saturate(1-n.y);
                return half4(color,1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
