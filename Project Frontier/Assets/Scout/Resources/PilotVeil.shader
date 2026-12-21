Shader "Frontier/Portrait Veil"
{
    Properties
    {
        _Carrier("Origin, scale, time, strength",Vector)=(0,1,0,1)
    }
    SubShader
    {
        Tags { "Queue"="Transparent-10" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Blend SrcAlpha OneMinusSrcAlpha
            ZWrite On
            Cull Back
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _Carrier;
            CBUFFER_END

            struct V { float3 p:POSITION; float3 n:NORMAL; };
            struct F { float4 pos:SV_POSITION; half3 n:TEXCOORD0; half3 eye:TEXCOORD1; float h:TEXCOORD2; };

            F Vert(V v)
            {
                F o;
                float3 w=TransformObjectToWorld(v.p);
                o.pos=TransformWorldToHClip(w);
                o.eye=GetWorldSpaceViewDir(w);
                o.n=TransformObjectToWorldNormal(v.n);
                o.h=(w.y-_Carrier.x)*_Carrier.y;
                return o;
            }

            half4 Frag(F i):SV_Target
            {
                half rim=1-saturate(dot(normalize(i.n),normalize(i.eye)));
                half contour=rim*rim;
                half sweep=1-saturate(abs(frac(i.h*.78+_Carrier.z*.69)-.5)*22);
                half lines=.5+.5*sin(i.h*448-_Carrier.z*6);
                half power=(1-_Carrier.w)*1.4;
                half intensity=.15+.22*lines+.7*contour+.6*sweep+power;
                return half4(half3(.055,.81,1)*intensity,saturate(.07+.76*contour+.37*sweep+power));
            }
            ENDHLSL
        }
    }
}
