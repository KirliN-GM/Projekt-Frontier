Shader "Frontier/AresBasin"
{
    Properties
    {
        [NoScaleOffset] _Wear("Sand and stone",2D) = "gray" {}
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            struct Varyings
            {
                float4 pos : SV_POSITION;
                float3 local : TEXCOORD0;
                half3 normal : TEXCOORD1;
                half3 tint : COLOR;
            };
            Varyings Vert(float3 p:POSITION,float3 n:NORMAL,half4 paint:COLOR)
            {
                Varyings o;
                o.pos=TransformObjectToHClip(p);
                o.local=p;
                o.normal=n;
                o.tint=paint.rgb*paint.rgb;
                return o;
            }

            // The camera is orthographic. Use rock-local coordinates so the
            // bedding planes keep their scale while panning and rotating.
            half4 Frag(Varyings i):SV_Target
            {
                float3 p=i.local;
                float3 face=cross(ddy(p),ddx(p));
                face*=rsqrt(max(1.e-19,dot(face,face)));
                face*=dot(face,i.normal)<0 ? -1 : 1;
                half3 n=normalize(lerp(i.normal,face,.66));
                half wall=saturate(1.17h-abs(n.y)*1.13h);
                float2 uv=p.xz+float2(.35,.91)*p.y;
                half3 grain=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.176).rgb-.5h;
                half3 chips=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,float2(p.x-.71*p.z,p.y+.13*p.z)*float2(.129,.33)).rgb-.5h;
                half scratches=lerp(grain.r,chips.g,wall);
                float bed=p.y+.075*p.z+.042*p.x+.074*sin(p.z*1.65+p.x*.72)+.15*grain.g;
                float seam=abs(frac(bed*1.7)-.5);
                half ridge=1-smoothstep(.03,.13+min(.3,fwidth(bed)),seam);
                half iron=saturate(.38+.45*sin(6.7*bed)+.25*sin(2.07*bed));
                half3 pigment=i.tint*lerp(half3(1,.97,.89),half3(.81,.65,.59),iron*wall);
                pigment*=1-.23h*ridge*wall;
                half3 lightDir=half3(-.523h,.766h,.374h);
                half sun=saturate(dot(n,lightDir)+.27h*scratches);
                half3 skylight=lerp(half3(.24,.205,.251),half3(.37,.375,.455),saturate(n.y));
                half3 lit=skylight+sun*half3(1.22,1.02,.81);
                half occlusion=lerp(.74h,1.h,saturate(p.y*.82+.04))*wall+(1-wall);
                half3 color=pigment*lit*(1+scratches*.52h+grain.b*.23h)*occlusion;
                color+=half3(.017,.010,.008)*(1-sun);
                // Suspended dust separates the distant mesas from near ridges.
                half haze=smoothstep(47.,95.,length(p.xz))*.45h;
                return half4(lerp(color,half3(.52,.21,.091),haze),1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}