Shader "Frontier/Core Firmament"
{
    Properties
    {
        [NoScaleOffset] _Field("Density",2D)="gray"{}
        _Mist("Atmosphere",Vector)=(0,0,0,0)
        _Clock("Motion",Vector)=(0,0,0,0)
    }
    SubShader
    {
        Tags { "Queue"="Background" "RenderType"="Background" "PreviewType"="Skybox" "RenderPipeline"="UniversalPipeline" }
        Cull Off ZWrite Off
        Pass
        {
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Field); SAMPLER(sampler_Field);
            CBUFFER_START(UnityPerMaterial)
                float4 _Mist, _Clock;
            CBUFFER_END
            struct F {float4 pos:SV_POSITION;float3 ray:TEXCOORD0;};
            F Vert(float3 v:POSITION)
            {
                F i;i.pos=TransformObjectToHClip(v);i.ray=v;return i;
            }
            float star(float3 p)
            {
                float3 d=frac(p)-.5;
                float3 q=frac(floor(p)*float3(.1367,.1919,.1231));
                q+=dot(q,q.yzx+17.25);
                float r=frac((q.x+q.z)*q.y);
                return smoothstep(.966,.999,r)*saturate(1-26*dot(d,d));
            }
            half4 Frag(F i):SV_Target
            {
                float3 d=normalize(i.ray);
                float2 uv=float2(atan2(d.x,d.z+.00001)*.15915494+.5,d.y*.5+.5);
                half4 n=SAMPLE_TEXTURE2D_LOD(_Field,sampler_Field,uv*float2(4,2),1.3);
                half3 gas=SAMPLE_TEXTURE2D_LOD(_Field,sampler_Field,uv*float2(2,1)+n.b*.081,1.15).rgb;
                float altitude=abs(d.y);
                half3 sky=_Mist.rgb;
                if(_Mist.w>.5)
                {
                    half ice=saturate(d.y*1.41);
                    half fracture=smoothstep(.57,.79,gas.b*.71+n.b*.29);
                    sky=lerp(sky,half3(.012,.012,.08),ice*.8);
                    sky+=half3(.025,.39,.516)*fracture*ice*ice;
                    sky+=star(d*114)*half3(.21,.89,1)*ice;
                    return half4(sky,1);
                }
                half nebula=pow(saturate(1-abs(d.y+.39*d.x-.19+(gas.b-.5)*.51)),6);
                sky=lerp(half3(.006,.004,.03),sky,exp2(-7*altitude));
                sky+=nebula*(half3(.32,.08,.19)*pow(saturate(n.b+.25*gas.b),3)+half3(.029,.049,.21)*gas.r);
                sky+=star(d*97)*1.13+star(d*238)*.59;
                // The eclipsed star and tilted disk use the world direction,
                // never the viewing orientation or the player's heading.
                float3 polar=normalize(float3(-.386,.317,.9));
                float3 east=normalize(cross(float3(.27,1,0),polar));
                float3 north=cross(polar,east);
                float2 f=float2(dot(d,east),dot(d,north))/.211;
                float r=length(f);
                if(dot(d,polar)>.41)
                {
                    float rim=abs(r-1);
                    half glow=.21*exp2(-3.9*rim)+1.2*exp2(-32*rim)+1.35*exp2(-126*rim);
                    sky+=half3(1,.63,.24)*glow*(.71+.61*n.g);
                    float band=length(f*float2(.73,5.3));
                    half corona=smoothstep(.91,1.32,band)*(1-smoothstep(1.72,2.4,band));
                    sky+=half3(.92,.44,.12)*corona*(.25+.13*sin(band*58)+.28*n.g);
                    sky=lerp(half3(.005,.003,.021),sky,smoothstep(.92,.995,r));
                }
                return half4(sky,1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
