Shader "Frontier/Dzianis Rescue Armour"
{
    Properties
    {
        _RescueState("Heat and impact", Vector)=(0,0,0,0)
        [NoScaleOffset] _Wear("Plating",2D)="gray" {}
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
                float4 _RescueState;
            CBUFFER_END
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            struct V { float3 pos:POSITION; float3 n:NORMAL; half4 c:COLOR; float2 uv:TEXCOORD0; };
            struct F { float4 pos:SV_POSITION; half3 n:TEXCOORD0; half3 eye:TEXCOORD1; half4 c:COLOR; float2 uv:TEXCOORD2; };
            F Vert(V v)
            {
                F o;
                float3 w=TransformObjectToWorld(v.pos);
                o.pos=TransformWorldToHClip(w);
                o.eye=GetWorldSpaceViewDir(w);
                o.n=TransformObjectToWorldNormal(v.n);
                o.c=v.c;
                o.uv=v.uv;
                return o;
            }

            half4 Frag(F i):SV_Target
            {
                half3 wear=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,i.uv).rgb;
                half heat=_RescueState.x;
                half rush=_RescueState.y;
                half hit=_RescueState.z;
                if(i.c.a>.9h)
                {
                    half pulse=1.0h+heat*.26h*sin(_RescueState.w*19);
                    half3 hue=lerp(half3(.012,1.52,2.38),half3(4.2,.004,.007),heat);
                    return half4(lerp(hue,half3(2.4,.78,.055),rush)*pulse,1);
                }

                half3 n=normalize(i.n);
                half3 eye=normalize(i.eye);
                Light sun=GetMainLight();
                half metal=step(.36h,i.c.a);
                half skin=step(.18h,i.c.a)*(1-step(.28h,i.c.a));
                half3 base=i.c.rgb*i.c.rgb;
                half mottling=.59h+wear.r*.65h+wear.b*.12h;
                base*=lerp(mottling,1.0h,skin*.86h);
                base=lerp(base,half3(.083,.064,.043),metal*smoothstep(.71h,.92h,wear.g)*.79h);
                half facing=saturate(dot(n,eye));
                half rim=(1-facing)*(1-facing);
                half ndl=dot(n,sun.direction);
                half diffuse=saturate(ndl*.86h+.14h);
                half3 bounce=lerp(half3(.26,.205,.168),half3(.53,.60,.705),n.y*.5h+.5h);
                half3 c=base*(bounce+sun.color*(.87h*diffuse));
                half spec=pow(saturate(dot(n,normalize(sun.direction+eye))),lerp(17.0h,49.0h,metal));
                c+=sun.color*spec*(.018h+metal*(.08h+.22h*wear.b)+skin*.047h);
                c+=half3(.17,.232,.314)*rim*(.15h+metal*.51h+skin*.24h);
                c+=skin*half3(.096,.028,.008)*saturate(.38h-abs(ndl));
                c+=rim*half3(1,.163,.019)*(hit*.72h+rush*.91h);
                c+=half3(1.0,.016,.009)*heat*(rim*.54h+.037h*metal);
                return half4(c,1);
            }
            ENDHLSL
        }
        UsePass "Universal Render Pipeline/Lit/ShadowCaster"
    }
}
