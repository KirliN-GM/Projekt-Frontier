Shader "Frontier/Nereida Mist"
{
    Properties
    {
        _Current ("Fine mist",2D)="gray"{}
        _Flow ("Seconds, sluice, player X, player Z", Vector)=(0,0,0,0)
        _Detail ("Detail",Float)=1
    }
    SubShader
    {
        Tags { "Queue"="Transparent-35" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Blend One One Cull Off ZWrite Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Current);SAMPLER(sampler_Current);
            CBUFFER_START(UnityPerMaterial)
                float4 _Flow;
                float _Detail;
            CBUFFER_END
            struct V {float4 p:POSITION;float2 uv:TEXCOORD0;half4 c:COLOR;};
            struct F {float4 pos:SV_POSITION;float2 uv:TEXCOORD0;half4 c:COLOR;};
            F Vert(V v)
            {
                F i;
                float3 p=TransformObjectToWorld(v.p.xyz);
                float d=distance(GetCameraPositionWS(),p);
                if(v.c.a>.9)
                {
                    p.y+=.49*sin(_Flow.x*1.1+v.p.z);
                    p.x+=.37*cos(_Flow.x*.6+v.p.z);
                }
                i.pos=TransformWorldToHClip(p);
                i.uv=v.uv;
                i.c=half4(v.c.rgb*smoothstep(.5,4,d)*(1-smoothstep(37,66,d)),v.c.a);
                return i;
            }
            half4 Frag(F i):SV_Target
            {
                float2 uv=i.uv;
                half3 rgb=i.c.rgb;
                half f=1;
                float t=_Flow.x;
                if(i.c.a<.2)
                {
                    f=SAMPLE_TEXTURE2D(_Current,sampler_Current,uv*float2(1.63,.18)+float2(t*.012,-t*.023)).a;
                    f*=smoothstep(0,.35,uv.y)*smoothstep(0,.08,1-uv.y);
                    f*=pow(saturate(1-abs(uv.x-.5)*2),1.6)*.36;
                }
                else if (i.c.a<.5)
                {
                    half cloud=SAMPLE_TEXTURE2D(_Current,sampler_Current,uv*float2(1,.39)+float2(t*.055,-t*.18)).a;
                    f=smoothstep(.23,.89,cloud)*smoothstep(.0,.28,uv.x)*smoothstep(.0,.28,1-uv.x)*pow(1-uv.y,1.8);
                }
                else if (i.c.a<.8)
                {
                    float d=length((uv-float2(.54,-.22))*float2(1,1.14));
                    rgb*=saturate(1-abs(d-float3(.69,.66,.63))*21);
                    f=.35*smoothstep(0,.3,uv.x)*smoothstep(0,.3,1-uv.x)*smoothstep(0,.12,uv.y);
                }
                else
                {
                    float2 xy=uv*2-1;
                    f=pow(saturate(1-dot(xy,xy)),3);
                    if (i.c.a>.90) f*=.35+.32*_Detail;
                }
                return half4(rgb*f,0);
            }
            ENDHLSL
        }
    }
}
