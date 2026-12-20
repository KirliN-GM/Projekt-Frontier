Shader "Frontier/Flight wake"
{
    Properties
    {
        [NoScaleOffset] _Field ("Turbulence",2D) = "gray" {}
        _World ("Destination",Float)=3
        _Tint ("Signal hue",Color)=(1,1,1,1)
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Transparent" "Queue"="Transparent-5" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Blend SrcAlpha OneMinusSrcAlpha
            ColorMask RGB
            ZWrite Off Cull Off
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Field); SAMPLER(sampler_Field);
            CBUFFER_START(UnityPerMaterial)
                float4 _Flight;
                float _World;
                half4 _Tint;
            CBUFFER_END

            struct V { float4 pos:POSITION; float4 quad:TEXCOORD0; float4 seed:TEXCOORD1; };
            struct F { float4 pos:SV_POSITION; half4 data:TEXCOORD0; half4 color:TEXCOORD1; float2 uv:TEXCOORD2; };

            F Vert(V v)
            {
                F o;
                float2 q=v.quad.xy;
                float kind=v.quad.z;
                float3 p=TransformObjectToWorld(v.pos.xyz);
                float3 dir=float3(v.seed.x,0,v.seed.y);
                float a=v.seed.z, b=v.seed.w;
                float3 right=UNITY_MATRIX_V[0].xyz, up=UNITY_MATRIX_V[1].xyz;
                float mist=kind==2 ? 1:0;
                float t=frac(v.quad.w+_Flight.x*lerp(1.09+.83*b,.55+.34*b,mist));
                float pulse=smoothstep(0,.1,t)*(1-smoothstep(.56,1,t));
                float push=_Flight.w;
                float wash=t*(2-t)*(.66+.34*push);
                // A cold reflected shaft, sunset over the upper decks or warm
                // pollen on the jungle floor. All motion uses the shuttle clock.
                half3 tint=_World<3.5 ? half3(.28,.92,1) :
                    _World<4.5 ? half3(1,.63,.39) :
                    _World<5.5 ? half3(.93,1,.48) : _Tint.rgb;
                half4 c;
                if(kind<1.5)
                {
                    // Thin arcs spreading from the four lift fans.
                    p+=dir*(.3+wash*(1.9+2.6*a)+.15*q.y-.19*q.x*q.x);
                    p.xz+=float2(-dir.z,dir.x)*q.x*(.47+.47*b);
                    p.y+=.065;
                    c=half4(tint,pulse*_Flight.y*.35);
                }
                else if(kind==2)
                {
                    // The Stratos cloud bank shears sideways in the crosswind.
                    p+=dir*(.26+wash*(2.5+3.75*a));
                    p.x+=t*t*(_World>3.5 && _World<4.5 ? 2.64:_World==6 ? -2.95:.59);
                    float r=(.35+1.54*t)*(.68+.55*b);
                    p.y+=r*(.46+.33*a)+push*t*t*.64;
                    p+=r*(right*q.x*1.49+up*q.y*.67);
                    c=half4(lerp(tint*.24,half3(1,.99,.97),saturate(.58+.42*q.y)),pulse*push*(.21+.11*b));
                    if(_World==7) c.rgb*=half3(.68,.35,.22);
                    if(_World==8) c.a*=.07;  // almost no vapour in the wreckyard
                    if(_World>=9) c.rgb*=tint;
                }
                else
                {
                    float lift=(.38+1.58*b)*4*t*(1-t)*push;
                    p+=dir*(.2+wash*(2.3+4.4*a));
                    p.y+=.08+lift;
                    if(kind==4 && _World==5)
                    {
                        // Windblown leaves twist and show their lighter backs.
                        float sn,cs;
                        sincos(t*11+a*6.28,sn,cs);
                        float2 xy=float2(q.x,q.y*.46*cs);
                        p+=(.089+.085*b)*(right*(xy.x*cs-xy.y*sn)+up*(xy.x*sn+xy.y*cs));
                        c=half4(lerp(half3(.053,.21,.03),half3(.83,.71,.12),.5+.5*cs),pulse*push);
                    }
                    else if(_World>=6)
                    {
                        // Ice crystals, cinders, foil, spores and hard-edged
                        // prisms. Supply the actual particle size in world units.
                        float sn,cs;
                        sincos(a*13+t*(2+5*b),sn,cs);
                        float2 xy=q*float2(.024+.042*a,.017+.024*b);
                        float opacity=pulse*push;
                        if(_World==6)
                        {
                            p.x-=2.2*t*t;
                            p.y+=t*b*.91;
                            tint=lerp(tint,half3(1,1,1),.64);
                        }
                        else if(_World==7)
                        {
                            p.y+=t*t*(.7+1.9*b);
                            xy*=float2(.61,1.77);
                            tint=lerp(half3(1.7,.76,.14),half3(.96,.042,.006),t);
                        }
                        else if(_World==8)
                        {
                            p.y+=t*1.6;
                            xy*=float2(1.34,.66);
                            tint=lerp(half3(.19,.28,.45),tint*2.0,saturate(cs*cs*cs*cs));
                        }
                        else if(_World==9)
                        {
                            p.y+=t*1.6;
                            p.x+=sn*.41;
                            xy*=1.46;
                            tint=lerp(tint*2,half3(.23,1.45,1.23),b);
                        }
                        else
                        {
                            p.y=round(p.y*9)*.111111;
                            tint*=1.43+.5*cs;
                            sn=0;cs=1;
                        }
                        p+=right*(xy.x*cs-xy.y*sn)+up*(xy.x*sn+xy.y*cs);
                        c=half4(tint,opacity);
                        kind=3;
                    }
                    else
                    {
                        // Streaks follow the derivative of the individual arcs.
                        float3 slope=dir*(1.1-t)+float3(0,(.58-t)*b,0);
                        p+=slope*q.x*(.11+.19*a)+up*q.y*.021;
                        c=half4(tint*1.15+.09,pulse*push*.82);
                        kind=3;
                    }
                }
                o.pos=TransformWorldToHClip(p);
                o.data=half4(q,kind,saturate(p.y*3));
                o.color=c;
                o.uv=v.seed.zw+q*(.052+.04*b)+float2(.055,-.097)*t;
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
                    half n=SAMPLE_TEXTURE2D(_Field,sampler_Field,i.uv).b;
                    c.a*=smoothstep(0,1,.65h+n-r*1.33h)*i.data.w;
                }
                else if(kind==4)
                {
                    c.a*=1-smoothstep(.79h,1.0h,q.x*q.x+abs(q.y));
                    c.rgb*=q.y>0 ? 1.18h:.73h;
                }
                else c.a*=saturate(1-r);
                return c;
            }
            ENDHLSL
        }
    }
    FallBack Off
}
