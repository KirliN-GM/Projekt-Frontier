Shader "Frontier/RusthavenGround"
{
    Properties
    {
        _Field ("Sand, crust and gravel", 2D) = "gray" {}
        _Wear ("Weathering", 2D) = "gray" {}
        _Shade ("Contact and cast shadows", 2D) = "black" {}
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma target 3.0
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../FootContact.hlsl"
            TEXTURE2D(_Field); SAMPLER(sampler_Field);
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Shade); SAMPLER(sampler_Shade);
            float4 _FrontierDeckMarker;
            float4 _Stamp;
            struct V { float4 vertex : POSITION; half4 color : COLOR; half3 normal : NORMAL; };
            struct F { float4 vertex : SV_POSITION; float3 world : TEXCOORD0; float2 st : TEXCOORD1; half4 tint : TEXCOORD2; };

            F vert(V a)
            {
                F o;
                o.world = TransformObjectToWorld(a.vertex.xyz);
                o.vertex = TransformWorldToHClip(o.world);
                o.st = a.vertex.xz*_Stamp.xy+_Stamp.zw;
                half sun = saturate(dot(a.normal,half3(-.523,.766,.374)));
                o.tint=half4(a.color.rgb*a.color.rgb*(.33h+.85h*sun),a.vertex.y);
                return o;
            }

            half4 frag(F i) : SV_Target
            {
                float2 p=i.world.xz;
                float2 tilt=float2(p.x*.8-p.y*.6,p.x*.6+p.y*.8);
                half4 soil=SAMPLE_TEXTURE2D(_Field,sampler_Field,tilt/26.0);
                // Use the mineral and gravel channels here. The red dune
                // ripples read as parallel stripes across the entire town.
                half4 bed=SAMPLE_TEXTURE2D(_Field,sampler_Field,p/7.37+(soil.bg-.5h)*half2(.28h,.05h));
                half4 chips=SAMPLE_TEXTURE2D(_Field,sampler_Field,float2(tilt.y,-tilt.x)/2.39);
                half3 grime=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,p/3.2).rgb;
                half shade=SAMPLE_TEXTURE2D(_Shade,sampler_Shade,i.st).r;
                half ground=1-smoothstep(.011h,.019h,i.tint.a);
                half oil=smoothstep(.49h,.70h,soil.b*.57h+bed.b*.36h+grime.g*.16h);
                half wet=smoothstep(.42h,.59h,soil.b*.57h+bed.b*.43h+(grime.b-.5h)*.18h);
                half worn=(bed.g-.49h)*.73h+(bed.a-.52h)*1.29h+(chips.a-.53h)*.77h;
                half porous=(soil.a-.52h)*.34h+(soil.b-.5h)*.73h+(bed.b-.5h)*.53h;
                half3 rgb=lerp(i.tint.rgb,i.tint.bgr*.88h,oil*.34h*ground);
                rgb*=clamp(.89h+worn*.82h+porous*(.4h+.57h*ground)+(grime.r-.51h)*.34h,.28h,1.58h);
                rgb*=lerp(1,half3(.39h,.40h,.41h),oil*(.33h+.67h*ground));
                // Rust fines gather at the edges of oil patches and yard walls.
                half rust=ground*saturate(3.2h*(bed.b-.53h)+shade*.34h)*(1-oil);
                rgb*=lerp(half3(1,1,1),half3(1.19h,.79h,.62h),rust);
                rgb+=half3(.011h,.014h,.018h)*wet;
                rgb=lerp(rgb,rgb*half3(.17h,.22h,.29h)+half3(.005h,.006h,.010h),shade);
                float r=distance(p,_FrontierDeckMarker.xy);
                rgb*=scoutContact(i.world,r);
                rgb+=half3(.08h,.8h,.68h)*_FrontierDeckMarker.z*(1-smoothstep(.017h,.043h,abs(r-.73)));
                half haze=smoothstep(29,112,distance(i.world,GetCameraPositionWS()));
                return half4(lerp(rgb,half3(.255h,.152h,.104h),haze),1);
            }
            ENDHLSL
        }
    }
}