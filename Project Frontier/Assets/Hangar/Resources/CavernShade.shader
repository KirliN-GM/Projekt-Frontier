Shader "Frontier/Cavern shade"
{
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" "Queue"="Transparent-20" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Blend SrcAlpha OneMinusSrcAlpha
            ZWrite Off Cull Off
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            struct V { float4 pos:POSITION; half4 tint:COLOR; };
            struct F { float4 pos:SV_POSITION; half4 c:COLOR; };
            F Vert(V v)
            {
                F o;
                o.pos=TransformObjectToHClip(v.pos.xyz);
                o.c=half4(v.tint.rgb*v.tint.rgb,v.tint.a);
                return o;
            }
            half4 Frag(F i):SV_Target {return i.c;}
            ENDHLSL
        }
    }
}
