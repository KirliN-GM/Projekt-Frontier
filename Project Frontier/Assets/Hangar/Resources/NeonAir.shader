Shader "Frontier/NeonAir"
{
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" "Queue"="Transparent-6" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            ZWrite Off
            Cull Off
            Blend One One
            ColorMask RGB
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            struct V { float4 vertex : POSITION; half4 color : COLOR; float2 offset : TEXCOORD0; };
            struct F { float4 pos : SV_POSITION; half3 tint : COLOR; half2 uv : TEXCOORD0; };
            F Vert(V v)
            {
                F o;
                float3 center=v.vertex.xyz-float3(v.offset,0);
                float3 view=TransformWorldToView(TransformObjectToWorld(center));
                float intensity=(1-smoothstep(42,72,-view.z))*smoothstep(.75,3,-view.z);
                o.pos=mul(UNITY_MATRIX_P,float4(view.xy+v.offset,view.z+.045,1));
                o.tint=v.color.rgb*v.color.rgb*intensity*(.82+.09*sin(_Time.y*3.1+center.z*.55));
                o.uv=v.offset/abs(v.offset.y);
                return o;
            }
            half4 Frag(F i):SV_Target
            {
                half r2=dot(i.uv,i.uv);
                half falloff=saturate(1-r2);
                half streak=saturate(1-abs(i.uv.y)*27);
                half corona=.23h*falloff*falloff*falloff/(1+5*r2);
                return half4(i.tint*(corona+.21h*exp2(-r2*42)+.083h*streak*falloff*falloff),0);
            }
            ENDHLSL
        }
    }
}
