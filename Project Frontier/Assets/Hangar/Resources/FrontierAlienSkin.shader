Shader "Frontier/Hostile colony skin"
{
    Properties { [PerRendererData] _AlienPulse ("Warning, damage, death, clock", Vector) = (0,0,0,0) }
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
            #include "../Fallen.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _AlienPulse;
            CBUFFER_END

            struct Attributes { float4 vertex:POSITION; float3 normal:NORMAL; float3 local:TEXCOORD0; half4 tint:COLOR; };
            struct Interpolators
            {
                float4 pos:SV_POSITION;
                half3 normal:TEXCOORD0;
                half3 view:TEXCOORD1;
                float3 local:TEXCOORD2;
                half2 wave:TEXCOORD3;
                half4 tint:COLOR;
            };

            Interpolators Vert(Attributes v)
            {
                Interpolators o;
                if (_AlienPulse.z>0) v.vertex.y=max(-.988,v.vertex.y);
                float3 world=TransformObjectToWorld(v.vertex.xyz);
                o.pos=TransformWorldToHClip(world);
                o.view=GetWorldSpaceViewDir(world);
                o.normal=TransformObjectToWorldNormal(v.normal);
                o.local=v.local;
                o.tint=v.tint;
                float t=_AlienPulse.w;
                o.wave=.5+.5*sin(float2(t*4+v.local.z*4,t*12+6.283*_AlienPulse.x*_AlienPulse.x));
                return o;
            }

            half mottling(float3 p)
            {
                float3 q=frac(floor(p*float3(96,123,82))*.1031);
                q+=dot(q,q.yzx+33.33);
                return frac((q.x+q.y)*q.z);
            }

            half4 Frag(Interpolators i):SV_Target
            {
                half warn=_AlienPulse.x;
                half damage=_AlienPulse.y;
                half crash=_AlienPulse.z;
                half3 n=normalize(i.normal);
                half3 v=normalize(i.view);
                half3 fallen=fallenFinish(i.tint.rgb,n,v,step(.81h,i.tint.a));
                UNITY_BRANCH if (crash>=1) return half4(fallen,1);
                half3 l=GetMainLight().direction;
                half edge=1-saturate(dot(n,v));
                half3 baseColor=i.tint.rgb*i.tint.rgb;
                half3 rgb;
                if(i.tint.a>.81h)
                {
                    half3 organ=lerp(baseColor,half3(1,.38,.04),saturate(warn*1.78h));
                    rgb=organ*(1.12h+.47h*i.wave.x+warn*1.65h);
                }
                else
                {
                    half organic=step(.4h,i.tint.a);
                    half metal=step(.1h,i.tint.a)-organic;
                    half noise=mottling(i.local);
                    half fade=saturate(1.0-dot(fwidth(i.local),float3(7,7,7)));
                    half rust=saturate((noise-.898h)*9.5h)*fade;
                    baseColor=lerp(baseColor,half3(.09,.042,.023),rust*(1-metal)*(1-organic)*.8h);
                    half highlight=pow(saturate(dot(n,normalize(l+v))),26.0h);
                    half3 key=half3(.83,.71,.58)*saturate(dot(n,l));
                    half3 sky=half3(.46,.51,.63)+.25h*n.y;
                    half3 rim=lerp(half3(.19,.28,.4),half3(.21,.41,.42),organic);
                    rgb=baseColor*(sky+key)+highlight*(.078h+.18h*metal+.22h*organic);
                    rgb+=rim*edge*edge*(.51h+.27h*metal+.32h*organic);
                    rgb+=half3(.94,.081,.013)*warn*(.27h+.46h*i.wave.y+.67h*edge);
                }
                rgb=lerp(rgb,half3(1.69,.51,.18),damage*.8h);
                return half4(lerp(rgb,fallen,crash),1);
            }
            ENDHLSL
        }
    }
}
