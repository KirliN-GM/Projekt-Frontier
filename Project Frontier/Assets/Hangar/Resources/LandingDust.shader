Shader "Frontier/LandingDust"
{
    Properties { [NoScaleOffset] _Field ("Sand deposits",2D) = "gray" {} }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" "Queue"="Transparent-5" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Blend SrcAlpha OneMinusSrcAlpha
            ZWrite Off Cull Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Field); SAMPLER(sampler_Field);
            CBUFFER_START(UnityPerMaterial)
                float4 _Flight;
            CBUFFER_END

            struct V { float4 pos:POSITION; float4 quad:TEXCOORD0; float4 seed:TEXCOORD1; };
            struct F { float4 positionCS:SV_POSITION; half4 data:TEXCOORD0; half4 color:TEXCOORD1; float2 uv:TEXCOORD2; };

            F Vert(V v)
            {
                F o;
                float2 corner=v.quad.xy;
                float kind=v.quad.z;
                float2 dir=v.seed.xy;
                float a=v.seed.z, b=v.seed.w;
                float3 p=TransformObjectToWorld(v.pos.xyz);
                float t=frac(v.quad.w+_Flight.x*(kind==2 ? .72+.56*b : 1.22+.79*b));
                float pulse=smoothstep(0,.09,t)*(1-smoothstep(.55,1,t));
                float push=_Flight.w;
                float3 right=UNITY_MATRIX_V[0].xyz, up=UNITY_MATRIX_V[1].xyz;
                float3 drift=float3(dir.x,0,dir.y);
                half4 c;
                if(kind==0)
                {
                    // Tapered dark cuts form under the fans. The lighter edge
                    // catches the same left-hand sunlight as the sand below.
                    float len=(.9+1.6*b)*(.45+.55*push);
                    p+=drift*(.24+len*(1+corner.x));
                    p.xz+=float2(-dir.y,dir.x)*corner.y*(.09+.22*a);
                    p.y+=.022;
                    c=half4(.22,.077,.022,.28*_Flight.y);
                }
                else if(kind==2)
                {
                    float d=t*(2-t);
                    p+=drift*(.18+(2.6+4.8*a)*d*(.66+.34*push)+_Flight.z*.68);
                    p.xz+=float2(.85,-.35)*t*t;
                    float r=(.39+1.24*t)*(.69+.72*b);
                    p.y+=r*(.43+.4*a)+push*t*t*.63;
                    p+=r*(right*corner.x*1.35+up*corner.y*.79);
                    half sun=saturate(.49+.38*corner.y-.17*dir.x+.14*dir.y);
                    c.rgb=lerp(half3(.50,.225,.083),half3(1,.74,.39),sun);
                    c.a=pulse*(.29+.17*b)*push;
                }
                else
                {
                    // Ballistic gravel and smaller wind-driven grains. Reuse
                    // the very same parabola when projecting each pebble.
                    float size=(.021+.042*b);
                    float radius=t*(1.4-.4*t)*(3.1+3.7*a);
                    float height=(.22+.83*b)*4*t*(1-t)*push;
                    p+=drift*(.32+radius);
                    if(kind==1)
                    {
                        p.xz+=float2(.683,-.488)*height+corner*size*float2(2.0,1.3);
                        p.y+=.026;
                        c=half4(.112,.044,.017,.57*pulse*_Flight.y);
                    }
                    else if(kind==3)
                    {
                        p.y+=.036+height*.48;
                        p+=drift*corner.x*(.082+.22*b)+up*corner.y*.014;
                        c=half4(1,.72,.36,pulse*push*.82);
                    }
                    else
                    {
                        float spin=t*(3.3+6*a)+b*6;
                        float sn,cs;
                        sincos(spin,sn,cs);
                        float2 xy=float2(corner.x*1.21,corner.y*.80);
                        p.y+=.059+height;
                        p+=size*(right*(xy.x*cs-xy.y*sn)+up*(xy.x*sn+xy.y*cs));
                        c.rgb=half3(.32,.147,.061)*(.7+.6*a+.45*cs);
                        c.a=pulse*push;
                    }
                }
                o.positionCS=TransformWorldToHClip(p);
                o.color=c;
                o.data=half4(corner,kind,saturate((p.y-.006)*4));
                o.uv=v.seed.zw+corner*(.042+.05*b)+float2(.031,-.072)*t;
                return o;
            }

            half4 Frag(F i):SV_Target
            {
                half4 c=i.color;
                half2 q=i.data.xy;
                half r=dot(q,q);
                half kind=floor(i.data.z+.5h);
                if(kind==2)
                {
                    // Borrow the colony's tiling erosion field at two scales.
                    half n=SAMPLE_TEXTURE2D(_Field,sampler_Field,i.uv).b;
                    half g=SAMPLE_TEXTURE2D(_Field,sampler_Field,i.uv*3.47).a;
                    half billow=n*.7h+g*.3h;
                    c.a*=smoothstep(0,1,saturate(.69h+billow-r*1.24h))*i.data.w;
                    c.rgb*=.79h+.49h*billow;
                }
                else if(kind==4)
                {
                    c.a*=1-smoothstep(.73h,1.03h,r+.18h*q.x*q.y);
                    c.rgb*=q.y-.28h*q.x>.15h ? 1.54h : .64h;
                }
                else
                {
                    c.a*=saturate(1-r);
                    if(kind==0)
                    {
                        c.a*=saturate(.68h-q.x*.52h);
                        c.rgb=lerp(c.rgb,half3(.98,.68,.32),smoothstep(.05h,.52h,q.y));
                    }
                }
                return c;
            }
            ENDHLSL
        }
    }
}
