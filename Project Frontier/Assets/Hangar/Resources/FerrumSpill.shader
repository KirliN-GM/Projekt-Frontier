Shader "Frontier/FerrumSpill"
{
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" "Queue"="Transparent-35" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            ZWrite Off
            Blend One OneMinusSrcAlpha
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../IndustrialLight.hlsl"
            struct V { float4 vertex : POSITION; half4 color : COLOR; half2 uv : TEXCOORD0; };
            struct F { float4 pos : SV_POSITION; half4 tint : COLOR; half2 uv : TEXCOORD0; };
            F Vert(V v)
            {
                F o;
                o.pos=TransformObjectToHClip(v.vertex.xyz);
                o.tint=v.color;
                // Door lighting dims, contact shadows stay put and the
                // molten metal in the furnace still radiates when power trips.
                if(v.color.g>v.color.r)o.tint.rgb*=1-.83h*_FrontierCircuit.x;
                else o.tint.rgb*=.7h+.31h*_FrontierCircuit.z;
                o.uv=v.uv;
                return o;
            }
            half4 Frag(F i) : SV_Target
            {
                // Dark penumbrae, plus additive emissions from furnace vents and door lights.
                half2 edge = 1 - smoothstep(.49h,1.0h,abs(i.uv));
                half light=saturate(1-dot(i.uv,i.uv));
                return half4(i.tint.rgb*(light*light),i.tint.a*edge.x*edge.y);
            }
            ENDHLSL
        }
    }
}
