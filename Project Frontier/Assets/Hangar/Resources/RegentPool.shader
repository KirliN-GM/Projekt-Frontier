Shader "Frontier/RegentPool"
{
    Properties { _RegentPool ("Charge, damage, death, shock", Vector)=(0,0,0,1) }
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
                float4 _RegentPool;
            CBUFFER_END
            struct V { float4 pos:SV_POSITION; half2 local:TEXCOORD0; };
            V Vert(float3 p:POSITION)
            {
                V o;
                o.pos=TransformObjectToHClip(p);
                o.local=p.xz*4.2;
                return o;
            }
            half4 Frag(V i):SV_Target
            {
                half2 p=i.local;
                half r=length(p);
                half falloff=saturate(1-r*r*.125h);
                half shadow=.73h*falloff*falloff;
                half2 feet=abs(half2(p.x,p.y+.33h))-half2(1.47,1.31);
                shadow+=.44h*saturate(1-dot(feet,feet)*2.34h);
                half intensity=_RegentPool.x;
                half2 heat=p-half2(0,1.26);
                half flare=exp2(-dot(heat,heat)*1.61);
                half3 light=half3(.98,.131,.017)*flare*(.194h+.53h*intensity+.23h*_RegentPool.y);
                half t=_RegentPool.w;
                if(t<1.0h)
                {
                    half radii=.28h+3.18h*t*(1.67h-.67h*t);
                    half d=length(p-half2(0,.42h))-radii;
                    half trail=saturate(1-abs(d)*1.82h);
                    half edge=saturate(1-abs(d)*11);
                    half2 talon=half2(abs(p.x)-1.49,p.y-1.6);
                    half flash=exp2(-dot(talon,talon)*1.4h)*saturate(1-t*3);
                    light+=half3(1,.17,.018)*(1-t)*(edge*.72+trail*.22+flash*.76);
                }
                return half4(light,saturate(shadow)*(1-.23*intensity))*(1-_RegentPool.z);
            }
            ENDHLSL
        }
    }
}
