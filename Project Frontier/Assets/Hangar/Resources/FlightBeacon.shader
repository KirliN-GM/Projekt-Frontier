Shader "Frontier/Flight beacon"
{
    Properties { _Phase("Pulse",Float)=0 }
    SubShader
    {
        Tags { "Queue"="Transparent+16" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Blend One OneMinusSrcAlpha
            ColorMask RGB
            ZWrite Off
            ZTest LEqual
            Cull Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float _Phase;
            CBUFFER_END

            struct Varyings
            {
                float4 position : SV_POSITION;
                float3 data : TEXCOORD0;
            };

            Varyings Vert(float3 v : POSITION)
            {
                Varyings o;
                if (v.z < .5)
                {
                    float2 p=v.xy*1.18;
                    o.position=TransformObjectToHClip(float3(p.x,.043,p.y));
                    o.data=float3(p,0);
                }
                else
                {
                    // Expand in view space so all three arrows read in overhead and shoulder views.
                    float2 p=v.xy*float2(.52,.84);
                    float3 centre=TransformWorldToView(TransformObjectToWorld(float3(0,.88,0)));
                    o.position=mul(UNITY_MATRIX_P,float4(centre.xy+p,centre.z,1));
                    o.data=float3(p.x,p.y-.096*cos(_Phase),1);
                }
                return o;
            }

            half4 Frag(Varyings i) : SV_Target
            {
                float2 p=i.data.xy;
                float d;
                half glow;
                half pulse;
                if (i.data.z<.5)
                {
                    float r=length(p);
                    d=abs(r-1)-.027;
                    glow=.40*exp2(-abs(r-1)*23)+.09*saturate(1-r);
                    pulse=.9+.1*cos(_Phase);
                }
                else
                {
                    float y=p.y-.54*abs(p.x)+.105;
                    float index=clamp(floor(y/.29+.5),-1,1);
                    d=max(abs(y-.29*index)-.052,abs(p.x)-.354);
                    glow=.46*exp2(-max(d,0)*26)+.092*saturate(1-4*p.x*p.x)*saturate(1-p.y*p.y*2);
                    pulse=.79+.21*cos(_Phase+index*1.8);
                }
                float aa=clamp(fwidth(d)*.62,.001,.038);
                half face=1-smoothstep(-aa,aa,d);
                half border=1-smoothstep(.021-aa,.021+aa,d);
                half3 ink=half3(.002,.047,.084)*border;
                ink+=pulse*(half3(.056,1.12,1.35)*face+half3(.008,.71,1)*glow);
                return half4(ink,saturate(.91*border+.29*glow));
            }
            ENDHLSL
        }
    }
    FallBack Off
}
