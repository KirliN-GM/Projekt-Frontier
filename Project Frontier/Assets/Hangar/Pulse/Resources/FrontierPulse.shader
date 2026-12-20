Shader "Frontier/Pulse"
{
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Blend One One
            ZWrite Off
            Cull Off
            ColorMask RGB
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            struct Varyings { float4 position : SV_POSITION; half3 data : TEXCOORD0; half4 tint : COLOR; };
            Varyings Vert(float3 position : POSITION, float3 data : TEXCOORD0, half4 color : COLOR)
            {
                Varyings o;
                o.position = TransformObjectToHClip(position);
                o.data = data;
                o.tint = color;
                return o;
            }

            half4 Frag(Varyings i) : SV_Target
            {
                half2 p = i.data.xy;
                half r2 = dot(p,p);
                half3 tint = i.tint.rgb;
                half white = 0;
                half light;
                if (i.data.z < .5h)
                {
                    // White-hot center inside a soft coloured corona.
                    white = 1.8h * (1 - smoothstep(.013h,.059h,r2));
                    light = exp2(-5.3h*r2)*saturate(1-r2) + .75h*exp2(-20*r2);
                }
                else if (i.data.z < 1.5h)
                {
                    half k = saturate(.5h + .5h*p.x);
                    half core = saturate(1 - abs(p.y)*3.3h);
                    light = k*k*(exp2(-5*p.y*p.y)+core);
                    white = k*k*core*core;
                }
                else if (i.data.z < 2.5h)
                {
                    half d = abs(r2-.73h);
                    light = saturate(1-10*d)+.23h*saturate(1-3.75h*d);
                }
                else
                {
                    light = saturate(1-r2);
                    white = light*light;
                }
                return half4(tint*light + i.tint.a*white, 1);
            }
            ENDHLSL
        }
    }
}
