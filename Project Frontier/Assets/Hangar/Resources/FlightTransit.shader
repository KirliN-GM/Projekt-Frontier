Shader "Frontier/Transit"
{
    Properties
    {
        [PerRendererData] _MainTex ("Terrain noise",2D) = "gray" {}
        _Accent ("Atmosphere",Color)=(1,1,1,1)
        _World ("Destination",Float)=6
        _Clock ("Flight time",Float)=0
    }
    SubShader
    {
        Tags { "Queue"="Transparent" "RenderType"="Transparent" "IgnoreProjector"="True" }
        Pass
        {
            Cull Off ZWrite Off ZTest [unity_GUIZTestMode]
            Blend SrcAlpha OneMinusSrcAlpha
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_MainTex); SAMPLER(sampler_MainTex);
            CBUFFER_START(UnityPerMaterial)
                half4 _Accent;
                float _World;
                float _Clock;
            CBUFFER_END
            struct V { float4 pos:POSITION; float2 uv:TEXCOORD0; half4 tint:COLOR; };
            struct F { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; half opacity:TEXCOORD1; };
            F Vert(V v)
            {
                F o;
                o.pos=TransformObjectToHClip(v.pos.xyz);
                o.uv=v.uv;
                o.opacity=v.tint.a;
                return o;
            }

            half4 Frag(F i):SV_Target
            {
                // This background is a single UI draw under the location card.
                // Unscaled transit time advances even while the level is frozen.
                float aspect=_ScreenParams.x/_ScreenParams.y;
                float2 screen=(i.uv-.5)*float2(aspect,1);
                float2 grid=(screen+float2(_Clock*.019,0))*116;
                float3 seed=frac(floor(grid).xyx*float3(.1031,.1030,.0973));
                seed+=dot(seed,seed.yzx+33.33);
                half h=frac((seed.x+seed.y)*seed.z);
                float2 star=frac(grid)-.5;
                half spark=saturate(1-dot(star,star)*24)*smoothstep(.962,.999,h);
                half3 tint=_Accent.rgb;
                half3 space=half3(.003,.008,.021)+tint*.012+spark*.53;

                float2 p=(screen-float2(.395*aspect,-.32+_Clock*.014))*1.91;
                float r=length(p);
                float3 normal=float3(p,sqrt(saturate(1-dot(p,p))));
                float2 st=p*.59+float2(_Clock*.012,.16)+normal.z*.17;
                half4 n=SAMPLE_TEXTURE2D(_MainTex,sampler_MainTex,st);
                half4 m=SAMPLE_TEXTURE2D(_MainTex,sampler_MainTex,st.yx*2.35+n.r*.09);
                float strata=n.b*.64+m.a*.36;
                float ice=saturate(dot(normal,float3(-.82,.52,-.30)));
                half3 surface=half3(.006,.009,.023);
                float glow=exp2(-abs(1-r)*9);
                float ring=abs(length(float2(p.x*.934-p.y*.357,(p.x*.357+p.y*.934)*3.9))-1.43);
                if(_World==6)
                {
                    // Arctic ice sheets and auroral belts.
                    float ribbon=abs(p.y+.21*sin(p.x*4+_Clock*.62)-n.r*.17-.48);
                    surface+=lerp(half3(.045,.15,.35),half3(.91,.97,1),smoothstep(.32,.68,strata))*ice;
                    surface+=tint*exp2(-ribbon*14)*.76;
                }
                else if(_World==7)
                {
                    float fault=abs(strata-.49+sin(p.y*10+p.x*4)*.06);
                    surface+=half3(.45,.16,.09)*strata*ice+half3(1,.17,.011)*exp2(-fault*97);
                }
                else if(_World==8)
                {
                    // Oblique debris ring beyond the night side of the planet.
                    float band=sin(27*p.y+9*p.x+n.a*2.4);
                    surface+=tint*ice*(.40+.41*strata+.12*band);
                    space+=tint*exp2(-ring*18)*(.24+.72*m.b);
                }
                else if(_World==9)
                {
                    float light=smoothstep(.54,.79,strata);
                    surface+=tint*ice*.71+light*half3(.04,.87,.61);
                }
                else
                {
                    float2 cell=abs(frac(st*float2(9,11))-.5);
                    float channels=smoothstep(.451,.494,max(cell.x,cell.y));
                    surface+=half3(.28,.29,.39)*ice*(.31+strata);
                    surface+=tint*channels*(.42+.37*sin(17*p.y+_Clock*4));
                }
                half3 rgb=lerp(surface,space,smoothstep(.997,1.003,r));
                rgb+=tint*(glow*.31+exp2(-abs(1-r)*105)*.82);
                // A dark central lane protects both language variants.
                float margin=smoothstep(.13,.36,abs(i.uv.x-.5));
                float height=smoothstep(.09,.31,abs(i.uv.y-.5));
                return half4(lerp(half3(.003,.008,.021),rgb,.067+.933*max(margin,height)),i.opacity);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
