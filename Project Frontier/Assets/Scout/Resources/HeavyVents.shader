Shader "Frontier/Dzianis Cooling Vents"
{
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" "Queue"="Transparent" }
        Pass
        {
            Blend SrcAlpha OneMinusSrcAlpha
            ZWrite Off Cull Off
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _Jets;
                float4 _Arm;
            CBUFFER_END
            struct V { float3 pos:POSITION; float4 data:TEXCOORD0; };
            struct F { float4 pos:SV_POSITION; half2 uv:TEXCOORD0; half4 col:COLOR; };
            F Vert(V v)
            {
                F o;
                float seed=v.data.z;
                float u=frac(seed+.19);
                float t=frac(seed+_Arm.w*(1.39+.74*u));
                float outlet=v.data.w;
                float3 p=lerp(_Jets.xyz,_Arm.xyz,outlet);
                float r=.032+t*(.108+.087*u);
                p+=float3((outlet-.43)*.49+(u-.5)*.24,.31*t+.16*u,-.24-.24*u)*t;
                float3 w=TransformObjectToWorld(p);
                w+=(UNITY_MATRIX_V[0].xyz*v.data.x+UNITY_MATRIX_V[1].xyz*v.data.y)*r;
                o.pos=TransformWorldToHClip(w);
                o.uv=v.data.xy;
                o.col=half4(lerp(half3(1,.41,.19),half3(.81,.904,1),saturate(t*2.7)),
                    .51*_Jets.w*(1-t)*smoothstep(0,.14,t));
                return o;
            }
            half4 Frag(F i):SV_Target
            {
                half q=saturate(1-dot(i.uv,i.uv));
                return half4(i.col.rgb,i.col.a*q*q);
            }
            ENDHLSL
        }
    }
}
