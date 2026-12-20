Shader "Frontier/Core Scatter"
{
    Properties { _Clock("Motion",Vector)=(0,0,0,0) }
    SubShader
    {
        Tags { "Queue"="Transparent-40" "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Blend One One Cull Off ZWrite Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _Clock;
            CBUFFER_END
            struct V {float4 pos:POSITION;float2 size:TEXCOORD0;half4 paint:COLOR;};
            struct F {float4 pos:SV_POSITION;float2 uv:TEXCOORD0;half4 tint:COLOR;};
            F Vert(V v)
            {
                F i;
                float3 p=TransformObjectToWorld(v.pos.xyz)-float3(v.size.xy,0);
                float alpha=v.paint.a;
                float t=_Clock.x+p.z;
                float k=.13*alpha+.017;
                if(alpha>.78)
                {
                    p+=float3(sin(t),sin(t*1.56),cos(t*.53))*.46;
                    k=.65+.35*sin(t*3);
                }
                else if(alpha>.43)
                {
                    p.x+=v.size.y*.32;
                    k=.044+.009*_Clock.y;
                }
                float range=length(GetCameraPositionWS()-p);
                float3 view=TransformWorldToView(p);
                view.xy+=v.size;
                i.pos=mul(UNITY_MATRIX_P,float4(view,1));
                i.uv=sign(v.size);
                k*=smoothstep(.88,3.8,range)*(1-smoothstep(44,68+21*_Clock.y,range));
                k*=1-_Clock.w*.83;
                i.tint=half4(v.paint.rgb*k,alpha);
                return i;
            }
            half4 Frag(F i):SV_Target
            {
                half f=saturate(1-dot(i.uv,i.uv));
                if(i.tint.a>.43 && i.tint.a<.78) f*=.47+.53*saturate(i.uv.y+1);
                return half4(i.tint.rgb*f*f,0);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
