Shader "Frontier/Colony scrub"
{
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" "Queue"="Geometry+8" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_DuneShadow); SAMPLER(sampler_DuneShadow);
            struct V { float4 pos:POSITION; half4 pigment:COLOR; };
            struct F
            {
                float4 pos : SV_POSITION;
                float3 local : TEXCOORD0;
                half4 pigment : COLOR;
                half mist : TEXCOORD1;
            };
            F Vert(V v)
            {
                F o;
                float3 p = v.pos.xyz;
                float phase = dot(p.xz,float2(.78,.32)) - _Time.y*2.35;
                float wave = sin(phase) + .47*sin(2.62*phase+1.93);
                p.xz += float2(.046,.014)*wave*v.pigment.a;
                float3 w = TransformObjectToWorld(p);
                o.pos = TransformWorldToHClip(w);
                o.local = p;
                o.pigment = v.pigment;
                o.mist = smoothstep(25.0,204.0,distance(_WorldSpaceCameraPos.xyz,w));
                return o;
            }
            half4 Frag(F i) : SV_Target
            {
                float2 uv = float2(i.local.x/80+.5,(i.local.z+24)/320);
                half shade = SAMPLE_TEXTURE2D(_DuneShadow,sampler_DuneShadow,uv).r;
                half softness = saturate(i.pigment.a*11);
                float3 normal = normalize(cross(ddy(i.local),ddx(i.local)));
                // Sun shines through blades. Flakes of sandstone instead
                // have a dark underside and retain their faceted highlights.
                float3 eye = GetCameraPositionWS() - TransformObjectToWorld(i.local);
                normal *= dot(normal,eye)<0 ? -1 : 1;
                half sun = dot(normal,half3(-.523,.766,.374));
                half light = lerp(saturate(sun),abs(sun)*.6h+.4h,softness);
                half occlusion = shade*(1-.62h*saturate(i.local.y*5.2));
                half3 ambient = lerp(half3(.33,.31,.36),half3(.55,.54,.49),softness);
                half3 direct = half3(1,.933,.77)*light*(1-occlusion);
                half3 rgb = i.pigment.rgb*i.pigment.rgb*(ambient+direct);
                return half4(lerp(rgb,half3(1,.73,.456),i.mist),1);
            }
            ENDHLSL
        }
    }
}
