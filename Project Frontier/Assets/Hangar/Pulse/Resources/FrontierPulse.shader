Shader "Frontier/Pulse"
{
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            // Sparks keep alpha zero (additive). Chips, dust and droplets
            // attenuate the background as well, including on sunlit decks.
            Blend One OneMinusSrcAlpha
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
                half light = 0;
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
                else if (i.data.z < 3.5h)
                {
                    light = saturate(1-r2);
                    white = light*light;
                }
                else if (i.data.z < 4.5h)
                {
                    half2 q = abs(p);
                    half edge = max(q.y,dot(q,half2(.866h,.5h)));
                    half rim = saturate(1-abs(edge-.78h)*15);
                    half inner = saturate((.79h-edge)*10);
                    light = rim*1.6h + .13h*inner;
                    white = .49h*rim*rim;
                }
                else if (i.data.z < 5.5h)
                {
                    half edge = max(abs(p.y),abs(p.x+.19h*p.y)+.24h*abs(p.y));
                    half coverage = saturate((.95h-edge)*12);
                    half glint = saturate((p.y+.13h*p.x-.24h)*2);
                    return half4(tint*(.32h+glint)+.46h*i.tint.a*glint,.94h*i.tint.a)*coverage;
                }
                else if (i.data.z < 6.5h)
                {
                    half dust = saturate(1-r2);
                    return half4(tint*.41h,i.tint.a*.71h)*dust*dust;
                }
                else
                {
                    half edge = saturate((.89h-r2)*8);
                    half sheen = saturate(1-dot(p-.27h,p-.27h)*6);
                    return half4(tint*(.63h+.34h*p.y)+sheen*i.tint.a,.91h*i.tint.a)*edge;
                }
                return half4(tint*light + i.tint.a*white, 0);
            }
            ENDHLSL
        }
    }
}
