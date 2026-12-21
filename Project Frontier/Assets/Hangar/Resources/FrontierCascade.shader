Shader "Frontier/Phase cascade"
{
    SubShader
    {
        Tags { "Queue"="Transparent+15" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            // Premultiply the coloured fronts so they read against sunlit sand too.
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

            struct Varyings
            {
                float4 position : SV_POSITION;
                half4 data : TEXCOORD0;
                half4 tint : COLOR;
            };
            Varyings Vert(float3 position : POSITION, float4 data : TEXCOORD0, half4 color : COLOR)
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
                half kind = i.data.z;
                half t = i.data.w;  // Local simulation time, including pause.
                half3 tint = i.tint.rgb;
                half3 rgb;
                half alpha;
                if (kind < .5h)
                {
                    half q = dot(p,p);
                    half glow = exp2(-4.4h*q)*saturate(1-q);
                    rgb = tint*glow;
                    alpha = glow*.32h;
                }
                else if (kind < 2.5h)
                {
                    // Tapered streak or continuous strip, with a hot axial thread.
                    half beam = saturate(1-abs(p.y));
                    half taper = kind < 1.5h ? saturate(1-p.x*p.x) : 1;
                    beam = beam*beam*taper;
                    rgb = tint*beam*1.52h + half3(.88h,.91h,1)*beam*beam*beam*.84h;
                    alpha = beam*.79h;
                }
                else if (kind < 3.5h)
                {
                    // A radial ramp, narrow leading edge and fainter interference line.
                    half d = abs(p.y-.38h);
                    half core = saturate(1-d*11);
                    half edge = saturate(1-d*2.35h);
                    half echo = saturate(1-abs(p.y+.47h)*23);
                    half skirt = saturate(1-abs(p.y));
                    rgb = tint*(core+.72h*edge*edge+.23h*echo+.18h*skirt*skirt) + core*core*.82h;
                    alpha = .77h*edge+.21h*echo+.08h*skirt;
                }
                else if (kind < 4.5h)
                {
                    // Travelling striae rise from the contact line. The front is
                    // geometry, so there is no full-screen distortion pass.
                    half y = p.y;
                    half2 f = sin(half2(p.x*19+t*15-y*3,p.x*37-t*11+y*2));
                    half arc = .5h+.5h*f.x*f.y;
                    half chop = saturate(1-abs(y-.44h-.16h*f.x-.12h*f.y)*16);
                    half veil = (1-y)*(1-y);
                    rgb = tint*veil*(.22h+.44h*arc+.61h*chop) + .4h*chop*veil;
                    alpha = veil*(.24h+.18h*arc+.24h*chop);
                }
                else if (kind > 6.5h)
                {
                    // Soft rolling ink. No second texture, light or screen pass.
                    half2 drift = sin(half2(7*p.x+3*p.y+t*6, 8*p.y-5*p.x-t*4));
                    half2 curl = sin(half2(p.x*19+t*7,p.y*23-t*9)+drift*2);
                    half noise = dot(drift,half2(.10h,.12h))+dot(curl,half2(.055h,.045h));
                    half r2 = dot(p,p);
                    half gas = saturate(1-r2)*saturate((.71h+noise-r2)*2.8h);
                    rgb = tint*gas*(.95h+noise+.32h*p.y);
                    alpha = .83h*gas;
                }
                else
                {
                    // The star's filaments flow around the bright inner kernel.
                    // During rupture the kernel erodes from the inside out.
                    half q = dot(p,p);
                    half r = sqrt(q);
                    half burst = step(5.5h,kind);
                    half phase = t*(1.0h+burst*1.5h);
                    half2 f = sin(half2(12*p.x+7*p.y+phase*9,13*p.y-9*p.x-phase*11)+r*8);
                    half2 g = sin(half2(p.x*33+p.y*11-phase*16,p.y*27-p.x*23+phase*8)+f*1.9h);
                    half cloud = .30h*(f.x+f.y)+.20h*(g.x+g.y);
                    half edge = r+cloud*(.061h+.17h*burst);
                    half shell = 1-smoothstep(.45h,.56h,edge);
                    half rim = saturate(1-abs(edge-.48h)*30);
                    half hot = 1-smoothstep(.15h,.39h,edge);
                    half gas = saturate(1-q)*exp2(-3.7h*q);
                    half filaments = saturate(1-abs(f.x+f.y+g.x*.44h)*4.3h);
                    half burn = burst*smoothstep(.04h,.38h,t);
                    half inner = saturate(1-burn*(1.85h-r*2));
                    half3 ember = half3(1,.32h,.03h);
                    half3 warm = lerp(half3(.98h,.81h,1),ember,burst*saturate(.6h+cloud));
                    rgb = tint*(.16h*shell+.83h*gas+.79h*rim+.31h*filaments*shell)
                        + warm*(hot*hot*1.2h+rim*rim*.83h+.42h*hot*filaments)
                        + half3(1,.95h,.8h)*hot*hot*hot;
                    rgb *= inner*saturate(1-q);
                    alpha = saturate(shell*.84h+rim+.36h*gas)*inner;
                }
                return half4(rgb,alpha)*i.tint.a;
            }
            ENDHLSL
        }
    }
    FallBack Off
}
