Shader "Frontier/Sandstone escarpments"
{
    Properties { _Stone ("Rock slope and weathering", 2D) = "gray" {} }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" "Queue"="Geometry+4" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            TEXTURE2D(_Stone); SAMPLER(sampler_Stone);
            float4 _FrontierDeckMarker;

            struct V { float4 pos:POSITION; half4 stone:COLOR; };
            struct F
            {
                float4 pos : SV_POSITION;
                float3 local : TEXCOORD0;
                float3 eye : TEXCOORD1;
                half4 color : COLOR;
            };
            F Vert(V v)
            {
                F o;
                float3 w = TransformObjectToWorld(v.pos.xyz);
                o.pos = TransformWorldToHClip(w);
                o.eye = _WorldSpaceCameraPos.xyz - w;
                o.local = v.pos.xyz;
                o.color = v.stone;
                return o;
            }

            half4 Frag(F i) : SV_Target
            {
                // Screen derivatives keep the arrises of the rock faces sharp
                // without storing a separate vertex normal for every triangle.
                float3 p = i.local;
                float3 g = cross(ddy(p),ddx(p));
                g = normalize(g) * (dot(g,i.eye) >= 0 ? 1 : -1);
                float eyeDist = length(i.eye);
                half nearRock = 1 - smoothstep(25.0,87.0,eyeDist);
                half3 weights = half3(g*g);
                weights *= weights;
                weights /= dot(weights,half3(1,1,1));

                // World-projected, tileable relief. R/G are surface gradients,
                // B stores erosion, iron staining and occlusion inside fractures.
                float3 uv = p * float3(.103,.158,.103);
                uv.y += uv.x * .054 - uv.z * .036;
                half3 x = SAMPLE_TEXTURE2D(_Stone,sampler_Stone,uv.zy).rgb;
                half3 y = SAMPLE_TEXTURE2D(_Stone,sampler_Stone,uv.xz).rgb;
                half3 z = SAMPLE_TEXTURE2D(_Stone,sampler_Stone,uv.xy).rgb;
                half3 strata = SAMPLE_TEXTURE2D(_Stone,sampler_Stone,
                    float2((p.x+p.z*.76)*.033,p.y*.064 - p.x*.0012)).rgb;
                half stain = dot(half3(x.b,y.b,z.b),weights);
                half3 relief = half3(0,x.g-.5,x.r-.5)*weights.x +
                               half3(y.r-.5,0,y.g-.5)*weights.y +
                               half3(z.r-.5,z.g-.5,0)*weights.z;
                half3 n = normalize(half3(g) + (relief-dot(g,relief)*g)*(.95h+1.15h*nearRock));
                half3 light = half3(-.5231h,.7659h,.3736h);
                half direct = saturate(dot(n, light)*1.22h);
                half sky = saturate(.53h+n.y*.47h);
                half3 fill = lerp(half3(.24,.158,.161),half3(.435,.508,.698),sky);
                half3 sunlight = half3(1.02,.91,.76)*direct;
                half pit = saturate(stain*1.53h+.24h);
                half bed = saturate(.65h*strata.b + .35h*stain);
                half3 pigment = i.color.rgb*i.color.rgb;
                half3 band = lerp(half3(.78,.59,.56),half3(1.41,1.58,1.59), bed);
                pigment *= band * lerp(.62h,1.34h,stain);
                half3 rgb = pigment * (fill + sunlight) * lerp(.46h,1.0h,pit) * i.color.a;
                rgb += half3(.058h,.024h,.013h) * direct * sky * bed;

                // Inclined beds of iron-rich stone. Distort both seams with
                // the existing erosion field and fade at subpixel widths.
                float seam = p.y * .273 + dot(p.xz,float2(.011,-.008)) + strata.b*.34;
                half ridge = abs(frac(seam)-.5) * 2;
                half lower = abs(frac(seam * .41 + stain*.18)-.5) * 2;
                half seamStrength = saturate(1.2 - fwidth(seam)*2.7) * (1-saturate(g.y));
                half3 iron = lerp(half3(.66,.48,.43),half3(1.10,1.09,1.01),
                    smoothstep(.02h,.36h,ridge));
                iron += half3(.15,.16,.12)*smoothstep(.76h,.97h,lower);
                rgb *= lerp(half3(1,1,1), iron, seamStrength);

                // Only cut the narrow cone between the scout and the high camera.
                // Open silhouettes remain solid when viewed from the shoulder.
                if (_FrontierDeckMarker.z > .5)
                {
                    float lift = _WorldSpaceCameraPos.y - _FrontierDeckMarker.w;
                    float t = saturate(i.eye.y / max(.1,lift));
                    float2 delta = _WorldSpaceCameraPos.xz - _FrontierDeckMarker.xy;
                    float2 away = i.eye.xz - delta * t;
                    float cut = max(length(away) - (1.86 + .085 * p.y), i.eye.y - lift + .28);
                    clip(cut);
                    rgb *= .48h+.52h*smoothstep(.0,.32,cut);
                }
                // Amber dust hangs low over the basin. Keep the cooler high
                // silhouettes legible even when seen from the far landing pad.
                float depth = max(0, eyeDist - 21);
                half high = smoothstep(2.0,23.0,p.y);
                half mist = min(.855, depth / (depth + 93 + high * 48));
                half3 air = lerp(half3(.77,.52,.34),half3(.43,.438,.52),high);
                return half4(lerp(rgb,air,mist),1);
            }
            ENDHLSL
        }
    }
}
