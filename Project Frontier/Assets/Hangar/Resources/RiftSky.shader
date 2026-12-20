Shader "Frontier/RiftSky" {
    Properties {
        [NoScaleOffset] _Clouds("Cloud columns",2D)="black"{}
        _Hot("Foundry",Float)=0
        _Mip("Quality",Float)=1
    }
    SubShader {
        Tags { "Queue"="Background" "RenderType"="Background" "PreviewType"="Skybox" "RenderPipeline"="UniversalPipeline" }
        Cull Off ZWrite Off
        Pass {
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Clouds); SAMPLER(sampler_Clouds);
            CBUFFER_START(UnityPerMaterial)
                float _Hot,_Mip;
            CBUFFER_END
            struct V { float4 p:SV_POSITION; float3 ray:TEXCOORD0; };
            V Vert(float3 p:POSITION)
            {
                V o; o.p=TransformObjectToHClip(p); o.ray=p; return o;
            }
            half4 Frag(V i):SV_Target
            {
                float3 d=normalize(i.ray);
                float y=saturate(d.y);
                float u=atan2(d.x,d.z+.00001)*.15915494+.5;
                float t=_Time.y;
                float drift=t*.00078;
                half2 rain=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,float2(u+drift,y),_Mip).rg;
                half2 roll=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,float2(.91-u+drift*.51,.13+y*.73),_Mip+.84).rg;
                half3 sky;
                if(_Hot>.5) {
                    const float3 star=normalize(float3(-.57,.28,.96));
                    float f=saturate(dot(star,d));
                    half glow=pow(f,7);
                    sky=lerp(half3(.048,.019,.063),half3(.58,.14,.036),exp2(-4.3*y));
                    sky+=half3(1,.17,.036)*(glow*.92+1.25*pow(f,151));
                    sky+=half3(1,.83,.33)*smoothstep(.9980,.9984,f);
                    half3 ember=half3(.967,.216,.043)*(.55+.83*glow);
                    half a=smoothstep(.031,.28,y);
                    sky+=((half3(.076,.03,.046)-sky)*rain.r+ember*rain.g)*a;
                    sky+=((half3(.039,.017,.031)-sky)*roll.r+ember*.63*roll.g)*a;
                    sky+=half3(.29,.094,.016)*exp2(-19*y);
                } else {
                    // A fixed stellar sphere behind two travelling polar curtains.
                    sky=lerp(half3(.006,.013,.067),half3(.176,.392,.603),exp2(-8*y));
                    sky+=half3(.28,.11,.24)*exp2(-16*y);
                    float2 grain=d.xz/(1+y)*530;
                    float2 tile=floor(grain);
                    float seed=frac(52.982*frac(dot(tile,float2(.06711,.005837))));
                    float size=saturate(1-length(frac(grain)-.5)*2.65);
                    sky+=size*smoothstep(.969,1,seed)*smoothstep(.04,.32,y)*.97;
                    float arc=d.x*4.3+d.z*1.63+sin(t*.084)*.6;
                    float bends=.21+.075*sin(arc+.61*sin(arc*2.7+t*.18))+.036*sin(arc*3.1+t*.13);
                    float h=y-bends;
                    half bands= .78 + .13*sin(arc*29+t*.66) + .09*sin(arc*73-t*1.23);
                    half tail=exp2(-max(0,h)*8)*smoothstep(-.037,.013,h);
                    half silk=exp2(-max(0,h-.23)*7)*smoothstep(.18,.26,h);
                    sky+=lerp(half3(.019,.95,.573),half3(.306,.081,.831),saturate(h*4.6))*
                        bands*tail*(.63+.32*sin(arc*1.64));
                    sky+=half3(.095,.29,.88)*silk*bands*.32;
                    const float3 moon=normalize(float3(-.623,.29,.932));
                    float3 east=normalize(float3(.932,0,.623));
                    float2 disk=float2(dot(d,east),dot(d,cross(moon,east)))/.103;
                    float rr=dot(disk,disk);
                    if(dot(d,moon)>.982 && rr<1.064){
                        float2 uv=(disk*.5+.5)*float2(.25,1);
                        half sea=SAMPLE_TEXTURE2D_LOD(_Clouds,sampler_Clouds,uv,_Mip+.64).b;
                        sky=lerp(sky,half3(.098,.199,.357)+sea*half3(.69,.75,.91),
                                 .89*(1-smoothstep(.95,1.044,rr)));
                    }
                    sky+=((half3(.085,.124,.24)-sky)*rain.r+half3(.35,.52,.71)*rain.g)*
                        (.57*smoothstep(.01,.12,y));
                }
                return half4(sky,1);
            }
            ENDHLSL
        }
    }
}
