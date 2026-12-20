Shader "Frontier/Eden Canopy"
{
    Properties
    {
        [NoScaleOffset] _Clouds("Clouds",2D)="black"{}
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
            TEXTURE2D(_Clouds);
            SAMPLER(sampler_Clouds);

            struct Pixel
            {
                float4 vertex : SV_POSITION;
                float3 ray : TEXCOORD0;
            };

            Pixel Vert(float3 position : POSITION)
            {
                Pixel o;
                o.vertex=TransformObjectToHClip(position);
                o.ray=position;
                return o;
            }

            half4 Frag(Pixel i) : SV_Target
            {
                float3 d=normalize(i.ray);
                float y=saturate(d.y);
                half3 sky=lerp(half3(.021,.205,.41),half3(.20,.645,.815),exp2(-3.18*y));
                sky=lerp(sky,half3(.91,.985,.77),exp2(-13*y));
                float3 sun=normalize(float3(-.56,.82,.4));
                float flare=saturate(dot(d,sun));
                sky+=half3(1,.93,.59)*(.19*pow(flare,8)+.53*pow(flare,160)+smoothstep(.99951,.99997,flare));

                // A faint ringed planet remains fixed relative to the forest.
                float3 polar=normalize(float3(.41,.44,1));
                float3 u=normalize(cross(float3(-.32,1,0),polar));
                float3 v=cross(polar,u);
                float2 disk=float2(dot(d,u),dot(d,v))/.225;
                float r2=dot(disk,disk);
                UNITY_BRANCH if(dot(d,polar)>.82 && r2<5)
                {
                    float z=sqrt(saturate(1-r2));
                    half light=saturate(dot(disk,float2(-.76,.51))+z*.39);
                    half bars=sin(disk.y*32.0+sin(disk.x*5)*.8)*.04+.04;
                    half3 gas=lerp(sky*.92,half3(.77,.94,.87)+bars,light);
                    sky=lerp(sky,gas,.67*(1-smoothstep(.979,1.012,r2)));
                    float ring=length(disk*float2(1,4.7));
                    half alpha=smoothstep(1.31,1.42,ring)*(1-smoothstep(2,2.1,ring));
                    alpha*=.37+.15*sin(ring*62)+.095*sin(ring*123);
                    if(disk.y<0 || r2>1)sky=lerp(sky,half3(.94,1,.87),alpha);
                }
                float azimuth=atan2(d.x,d.z+.00001)*.15915494+.5;
                half2 cloud=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,float2(azimuth+_Time.y*.00061,y),.6).rg;
                half height=smoothstep(.02,.118,y)*(1-smoothstep(.915,.99,y));
                sky+=((half3(.31,.525,.633)-sky)*cloud.r+half3(.85,.69,.54)*min(cloud.r,cloud.g))*height;
                return half4(sky,1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
