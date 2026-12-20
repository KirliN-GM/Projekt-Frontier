Shader "Frontier/Nereida Aperture"
{
    Properties { _Clouds ("High atmosphere",2D)="black"{} }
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
            TEXTURE2D(_Clouds); SAMPLER(sampler_Clouds);
            struct F {float4 pos:SV_POSITION; float3 ray:TEXCOORD0;};
            F Vert(float3 p:POSITION)
            {
                F i;i.pos=TransformObjectToHClip(p);i.ray=p;return i;
            }
            half4 Frag(F i):SV_Target
            {
                float3 d=normalize(i.ray);
                float y=saturate(d.y);
                half3 sky=lerp(half3(.066,.226,.275),half3(.57,.823,.95),smoothstep(.0,.37,y));
                sky=lerp(sky,half3(.045,.23,.49),smoothstep(.25,1,y));
                half2 clouds=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,float2(.5+atan2(d.x,d.z+.00001)*.15915494,y),.95).rg;
                half sun=saturate(dot(d,half3(-.479,.708,.518)));
                sky+=smoothstep(.13,.41,y)*(1-smoothstep(.92,1,y))*((half3(.34,.55,.66)-sky)*clouds.r+half3(.97,.68,.44)*clouds.g);
                sky+=half3(1,.76,.53)*(.44*pow(sun,8)+.68*pow(sun,60)+3*pow(sun,1080));
                return half4(sky,1);
            }
            ENDHLSL
        }
    }
}
