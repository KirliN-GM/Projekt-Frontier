Shader "Frontier/Dune Sky"
{
    Properties
    {
        [NoScaleOffset] _Clouds ("Cloud columns and satellite", 2D) = "black" {}
        _CloudMip ("Angular mip level", Float) = 0.6
    }
    SubShader
    {
        Tags { "Queue"="Background" "RenderType"="Background" "PreviewType"="Skybox" "RenderPipeline"="UniversalPipeline" }
        Cull Off ZWrite Off
        Pass
        {
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            TEXTURE2D(_Clouds);
            SAMPLER(sampler_Clouds);
            CBUFFER_START(UnityPerMaterial)
                float _CloudMip;
            CBUFFER_END

            struct Varyings
            {
                float4 position : SV_POSITION;
                float3 ray : TEXCOORD0;
                float drift : TEXCOORD1;
            };

            Varyings Vert(float3 position : POSITION)
            {
                Varyings o;
                o.position = TransformObjectToHClip(position);
                o.ray = position;
                o.drift = .009 * sin(_Time.y * .041);
                return o;
            }

            half4 Frag(Varyings i) : SV_Target
            {
                float3 d = normalize(i.ray);
                float y = saturate(d.y);
                const float3 toSun = normalize(float3(-.56, .82, .40));
                float solar = saturate(dot(d, toSun));

                // The lower atmosphere picks up the bright suspended desert dust.
                half3 sky = lerp(half3(.02, .113, .32), half3(.125, .491, .86), exp2(-4.15 * y));
                sky = lerp(sky, half3(1, .754, .507), exp2(-18.0 * y));
                sky += half3(1, .86, .61) * (.15 * pow(solar, 6) + .28 * pow(solar, 100)
                     + smoothstep(.99985, .99995, solar));

                // A fixed, orthographic lunar relief fills the first quarter of B.
                // Its illumination is baked from toSun, not projected onto the clouds.
                const float3 axis = normalize(float3(.214, .215, .975));
                const float3 east = normalize(float3(.975, 0, -.214));
                const float3 north = cross(axis, east);
                float2 disk = float2(dot(d,east), dot(d,north)) / .127;
                float r2 = dot(disk,disk);
                UNITY_BRANCH if (dot(d,axis) > .98 && r2 < 1.025)
                {
                    float2 uv = (disk * .5 + .5) * float2(.25, 1);
                    half lunar = SAMPLE_TEXTURE2D_LOD(_Clouds, sampler_Clouds, uv, _CloudMip + 1).b;
                    half visibility = smoothstep(0, .15, y) * (1 - smoothstep(.985, 1.015, r2));
                    sky = lerp(sky, half3(.07,.23,.47) + half3(1,.80,.55) * lunar, .77 * visibility);
                    sky += half3(1,.91,.85) * (.12 * pow(r2,5) * visibility);
                }

                // Like the FMX stadium, integrate the turbulent volume and light
                // probes offline. R is opacity, G is premultiplied direct light.
                // Explicit LOD avoids a derivative seam at the rear meridian.
                float azimuth = atan2(d.x, d.z + .000001) * .159154943 + .5;
                half2 cloud = SAMPLE_TEXTURE2D_LOD(_Clouds, sampler_Clouds,
                    float2(azimuth + i.drift, y), _CloudMip).rg;
                half haze = smoothstep(.005, .106, y) * (1 - smoothstep(.945, .998, y));
                half3 base = half3(.335, .449, .61);
                half3 sunlight = half3(.71, .58, .36);
                sky += ((base - sky) * cloud.r + sunlight * min(cloud.r,cloud.g)) * haze;
                return half4(sky, 1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
