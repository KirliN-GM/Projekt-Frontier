Shader "Frontier/Cinder silhouette"
{
    Properties
    {
        [PerRendererData] _BeastPulse ("Tell, hit, collapse, anger",Vector)=(0,0,0,0)
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "Queue"="Transparent-40" "RenderType"="Transparent" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off
            ZWrite Off
            ZTest LEqual
            Blend DstColor Zero
            ColorMask RGB
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _BeastPulse;
            CBUFFER_END
            struct V {float4 pos:SV_POSITION;half4 capsule:TEXCOORD0;};
            V Vert(float3 vertex:POSITION,float4 capsule:TEXCOORD0)
            {
                V o;
                o.pos=TransformObjectToHClip(vertex);
                o.capsule=capsule;
                return o;
            }
            half4 Frag(V i):SV_Target
            {
                // In radius units, z is half the distance between rounded ends.
                half2 d=half2(i.capsule.x,max(abs(i.capsule.y)-i.capsule.z,0.0h));
                half contact=saturate(1.0h-dot(d,d));
                half density=contact*contact*(3.0h-2.0h*contact)*i.capsule.w*(1.0h-_BeastPulse.z);
                return half4(1.0h-half3(.90h,.85h,.77h)*density,1.0h);
            }
            ENDHLSL
        }
    }
}
