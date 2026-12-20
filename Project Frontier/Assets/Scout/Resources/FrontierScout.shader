Shader "Frontier/Scout Gear"
{
    Properties
    {
        _Vitality("Vitality", Range(0,1)) = 1
        _Pulse("Suit pulse", Range(0,1)) = 0
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"

            CBUFFER_START(UnityPerMaterial)
                float _Vitality;
                float _Pulse;
            CBUFFER_END

            struct Attributes { float3 pos:POSITION; float3 n:NORMAL; float4 tint:COLOR; };
            struct Interpolators {
                float4 pos:SV_POSITION;
                half3 normal:TEXCOORD0;
                half3 view:TEXCOORD1;
                float3 local:TEXCOORD2;
                half4 tint:COLOR;
            };

            Interpolators Vert(Attributes v)
            {
                Interpolators o;
                float3 world=TransformObjectToWorld(v.pos);
                o.pos=TransformWorldToHClip(world);
                o.normal=TransformObjectToWorldNormal(v.n);
                o.view=GetWorldSpaceViewDir(world);
                o.local=v.pos;
                o.tint=v.tint;
                return o;
            }

            half4 Frag(Interpolators i):SV_Target
            {
                // Vertex alpha selects the finish: matte / metal / glowing trim / life indicator.
                if (i.tint.a>.92h)
                {
                    half fill=step(saturate(i.local.y/.136+.5), _Vitality)*step(.001,_Vitality);
                    half3 hue=lerp(half3(1,.08,.015),half3(.025,.88,1),smoothstep(.2,.48,_Vitality));
                    return half4(hue*(.045h+fill*1.65h),1);
                }
                if (i.tint.a>.78h)
                {
                    // A travelling highlight dies away as Aurora returns
                    // forward. It needs no additional light or bloom pass.
                    half crest = saturate(1.0h - abs((half)i.local.z * 3.2h - (1.2h - _Pulse)) * 2.8h);
                    return half4(half3(.035h,.93h,1.34h) + _Pulse *
                        half3(.44h + .78h * crest,.67h,.83h),1);
                }
                if (i.tint.a>.7h)
                    return half4(lerp(half3(.81,.32,.045),half3(.24,2.1,3.8),saturate(_Pulse*1.6)),1);
                half3 n=normalize(i.normal);
                half3 v=normalize(i.view);
                Light sun=GetMainLight();
                half metal=step(.4h,i.tint.a);
                half3 base=i.tint.rgb*i.tint.rgb;
                half ndl=saturate(dot(n,sun.direction));
                half3 ambient=half3(.31h,.39h,.52h)+.18h*n.y;
                half gloss=pow(saturate(dot(n,normalize(sun.direction+v))),lerp(12.0h,38.0h,metal));
                half edge=1-saturate(dot(n,v));
                half3 c=base*(ambient+sun.color*(.87h*ndl))+
                    sun.color*gloss*lerp(.038h,.29h,metal)+
                    half3(.12h,.19h,.29h)*edge*edge*(.23h+metal);
                float2 cloth = i.local.xz * float2(290,270);
                float weave = abs(frac(cloth.x + cloth.y) - .5);
                float damp = saturate(1.0 - fwidth(cloth.x + cloth.y));
                if (i.tint.a<.05h) c *= 1 + (weave-.25) * damp * .38;
                float2 p = (i.local.xz - float2(0,.041)) * 27;
                c += half3(.02,.42,.71) * _Pulse * saturate(1-dot(p,p)) * step(.015,i.local.y);
                return half4(c,1);
            }
            ENDHLSL
        }
    }
}
