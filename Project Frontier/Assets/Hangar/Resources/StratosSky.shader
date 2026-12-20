Shader "Frontier/StratosSky"
{
    Properties {
        [NoScaleOffset] _Clouds("Cloud columns",2D) = "black" {}
        _Mip("Cloud LOD",Float)=0
        _Storm("Flash",Float)=0
    }
    SubShader {
        Tags { "Queue"="Background" "RenderType"="Background" "PreviewType"="Skybox" "RenderPipeline"="UniversalPipeline" }
        Cull Off ZWrite Off
        Pass {
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Clouds); SAMPLER(sampler_Clouds);
            CBUFFER_START(UnityPerMaterial)
                float _Mip, _Storm;
            CBUFFER_END
            struct V { float4 p : SV_POSITION; float3 ray : TEXCOORD0; };
            V Vert(float3 p:POSITION)
            {
                V o;
                o.p=TransformObjectToHClip(p);
                o.ray=p;
                return o;
            }
            half4 Frag(V i):SV_Target
            {
                float3 d=normalize(i.ray);
                float y=d.y;
                float u=atan2(d.x,d.z+.00001)*.15915494+.5;
                const float3 sun=normalize(float3(-.48,.21,.9));
                float a=saturate(dot(d,sun));
                float light=pow(a,9);
                half3 horizon=lerp(half3(.565,.328,.408),half3(1,.553,.235),light);
                half3 dusk=lerp(half3(.042,.083,.194),horizon,exp2(-4.2*max(0,y)));
                dusk+=half3(1,.479,.106)*(.68*light+.67*pow(a,85));
                float2 top=float2(u-_Time.y*.00062,saturate(y*.94+.06));
                half2 vapour=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,top,_Mip).rg;
                half3 cloud=half3(.083,.091,.204)+light*half3(.42,.135,.041);
                half3 gold=half3(1,.44,.17)*(1.12+1.68*light);
                half fade=smoothstep(-.05,.14,y)*(1-smoothstep(.86,.99,y));
                dusk+=((cloud-dusk)*vapour.r+gold*vapour.g)*fade;
                dusk+=half3(1,.86,.54)*(2.2*smoothstep(.99868,.99896,a)+.71*pow(a,350))*(1-.83*vapour.r);
                // Seen from above the front, the broken undercast rolls over a second,
                // slower moving cloud shelf. The storm glows behind the signal mast.
                float2 low=float2(u+.376+_Time.y*.0017,saturate(.31-y*1.41));
                half2 bank=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,low,_Mip+.28).rg;
                half2 ridge=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,float2(.81-u-_Time.y*.00072,.21-y*.56),_Mip+.71).rg;
                half3 rain=half3(.093,.071,.156)+half3(.145,.115,.131)*saturate(1+y);
                half3 nearBank=rain+half3(.34,.26,.27)*ridge.g+half3(.31,.1,.049)*light;
                nearBank=lerp(nearBank,horizon,smoothstep(-.38,.006,y));
                nearBank+=((cloud-nearBank)*bank.r+gold*bank.g)*(1-smoothstep(.12,.22,y));
                dusk=lerp(dusk,nearBank,1-smoothstep(-.067,.14,y));
                half bolt=pow(saturate(dot(d,normalize(float3(.29,.105,1)))),10);
                dusk+=half3(.53,.69,1)*_Storm*bolt*(.31+vapour.r+bank.r*.37);
                return half4(dusk,1);
            }
            ENDHLSL
        }
    }
}
