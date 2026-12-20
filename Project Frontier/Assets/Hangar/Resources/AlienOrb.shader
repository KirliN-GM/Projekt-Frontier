Shader "Frontier/Alien Orb"
{
    SubShader
    {
        Tags { "Queue"="Transparent+10" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            // Premultiplied response keeps the saturated rim against a sunlit floor.
            Blend One OneMinusSrcAlpha
            ZWrite Off
            Cull Off
            ColorMask RGB
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            struct Varyings
            {
                float4 position : SV_POSITION;
                half3 data : TEXCOORD0;
                half4 tint : COLOR;
            };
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
                half3 rgb;
                half alpha;
                if (i.data.z < .5h)
                {
                    half r = sqrt(r2);
                    // Short, independent tongues of plasma and a rolling hot filament.
                    half2 curl = sin(float2(19*p.x+7*p.y, 23*p.y-6*p.x) + _Time.y*float2(9,-12));
                    half jet = .5h + .5h * curl.x * curl.y;
                    half d = r + .042h * (curl.x + curl.y);
                    half fire = saturate(1-abs(d-.29h)*6);
                    half shell = 1 - smoothstep(.44h,.53h,d);
                    half corona = saturate(1-r2)*exp2(-4*r2)*(.51h+jet);
                    half core = 1 - smoothstep(.12h,.315h,d);
                    half edge = saturate(1-abs(d-.53h)*29);
                    rgb = tint * (.10h*shell+1.6h*fire+corona+.75h*edge) +
                          half3(1,.94,.77) * (1.66h*core+.33h*fire*fire);
                    alpha = saturate(shell+.62h*edge+.25h*corona);
                }
                else if (i.data.z < 1.5h)
                {
                    half travel = .5h+.5h*p.x;
                    half wisp = .12h*sin(11*p.x + _Time.y*18);
                    half side = abs(p.y + (1-travel)*wisp);
                    half d = side / (.095h + travel*.72h);
                    half jet = saturate(1-d);
                    alpha = travel * saturate(1-d*d);
                    rgb = travel*(tint * (jet*jet*1.9h+.095h*alpha) + .58h*exp2(-44*d*d));
                }
                else if (i.data.z < 2.5h)
                {
                    half d = abs(r2-.70h);
                    half hot = saturate(1-16*d);
                    alpha = saturate(1-5*d);
                    rgb = tint*(.17h*alpha+1.52h*hot) + .55h*hot*hot;
                }
                else if (i.data.z < 3.5h)
                {
                    alpha = saturate(1-r2);
                    rgb = tint*alpha*1.43h + alpha*alpha*.78h;
                }
                else
                {
                    half glow = saturate(1-r2)*exp2(-3.2h*r2);
                    rgb = tint*glow;
                    alpha = .47h*glow;
                }
                return half4(rgb,alpha)*i.tint.a;
            }
            ENDHLSL
        }
    }
    FallBack Off
}
