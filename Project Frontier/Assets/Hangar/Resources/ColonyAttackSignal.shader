Shader "Frontier/ColonyAttackSignal"
{
    SubShader
    {
        Tags { "Queue"="Transparent+10" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Blend One OneMinusSrcAlpha
            ZWrite Off
            Cull Off
            ColorMask RGB
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            struct Varyings { float4 position : SV_POSITION; half4 color : COLOR; };
            Varyings Vert(float3 position : POSITION, half4 color : COLOR)
            {
                Varyings o;
                o.position=TransformObjectToHClip(position);
                // Attenuate bright paving beneath the warning. The violet
                // silhouette of an approaching manta has its own coverage.
                half peak=max(color.r,max(color.g,color.b));
                o.color=half4(color.rgb,peak < .14h && color.a > .5h ? color.a : saturate(.91h*peak));
                return o;
            }
            half4 Frag(Varyings i) : SV_Target { return i.color; }
            ENDHLSL
        }
    }
}
