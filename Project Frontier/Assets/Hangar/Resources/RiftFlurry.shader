Shader "Frontier/RiftFlurry" {
 Properties { _Hot("Foundry",Float)=0 }
 SubShader {
    Tags { "Queue"="Transparent" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
    Blend One One
    Cull Off ZWrite Off
    Pass {
        Tags { "LightMode"="UniversalForwardOnly" }
        HLSLPROGRAM
        #pragma target 3.0
        #pragma vertex Vert
        #pragma fragment Frag
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
        CBUFFER_START(UnityPerMaterial)
          float _Hot;
        CBUFFER_END
        struct V { float4 p:SV_POSITION; float2 uv:TEXCOORD0; half3 c:COLOR; };
        V Vert(float3 seed:POSITION,float2 uv:TEXCOORD0){
            V o;
            float t=_Time.y;
            float3 eye=GetCameraPositionWS();
            float k=frac(dot(seed,float3(.48,.73,.11)));
            float fall=lerp(-1.91,2.52,_Hot);
            float3 delta=float3(1.48*t+sin(t*.72+seed.x),fall*t*(.49+k),.43*t);
            float3 span=float3(39,23,39);
            float3 rel=(frac((seed+delta-eye)/span+.5)-.5)*span;
            float4 view=mul(UNITY_MATRIX_V,float4(eye+rel,1));
            float2 shape=float2(1,1+_Hot*1.52);
            view.xy+=uv*shape*(.008+.021*k);
            o.p=mul(UNITY_MATRIX_P,view);
            float r=length(rel);
            half fade=smoothstep(1.2,3,r)*(1-smoothstep(12,19,r))*smoothstep(-2,1,rel.y+eye.y);
            o.c=lerp(half3(.511,.761,.971),half3(1,.231,.018),_Hot)*fade*(.51+.65*k);
            o.uv=uv;
            return o;
        }
        half4 Frag(V i):SV_Target {return half4(i.c*saturate(1-dot(i.uv,i.uv)),1);}
        ENDHLSL
    }
 }
}
