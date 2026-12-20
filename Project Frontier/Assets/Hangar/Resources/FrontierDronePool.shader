Shader "Frontier/Lift reflection"
{
    Properties { [PerRendererData] _DroneSignal ("Lift", Vector) = (0,0,0,0) }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "Queue"="Transparent-20" "RenderType"="Transparent" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            ZWrite Off
            Blend One OneMinusSrcAlpha
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _DroneSignal;
            CBUFFER_END
            struct V {float4 pos:SV_POSITION; half2 local:TEXCOORD0;};
            V Vert(float3 p:POSITION)
            {
                V o;
                o.pos=TransformObjectToHClip(p);
                o.local=p.xz;
                return o;
            }
            half4 Frag(V i):SV_Target
            {
                half2 p = i.local;
                half r2 = dot(p,p);
                half2 jet = half2(abs(p.x)-.48h,(p.y+.06h)*.82h);
                half j = saturate(1-dot(jet,jet)*4);
                half fade = saturate(1-r2);
                half shadow = .66h*fade*fade*fade;
                half3 light = half3(.018,.19,.3)*j*j*j;
                half warn = saturate(1-abs(r2-.64h)*18);
                light+=half3(.94,.092,.014)*(_DroneSignal.x*(.47h*warn+.48h*fade)+.4h*_DroneSignal.y*fade);
                return half4(light*(1-_DroneSignal.z),shadow);
            }
            ENDHLSL
        }
    }
}
