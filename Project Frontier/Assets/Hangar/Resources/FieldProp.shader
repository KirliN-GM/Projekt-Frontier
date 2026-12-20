Shader "Frontier/Recovery equipment"
{
    Properties
    {
        [NoScaleOffset] _Wear("Anodized panels",2D)="white" {}
        [PerRendererData] _Status("Power, flash, pulse, shutdown",Vector)=(0,0,0,0)
        [PerRendererData] _Region("Local signal",Color)=(.2,.9,1,1)
    }
    SubShader
    {
        Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4x4 _ArmOne;
                float4x4 _ArmTwo;
                float4x4 _ArmThree;
                half4 _Status;
                half4 _Region;
            CBUFFER_END
            float4 _FrontierDeckMarker;
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);

            struct V { float4 p:POSITION; float3 n:NORMAL; float2 joint:TEXCOORD0; half4 paint:COLOR; };
            struct F
            {
                float4 pos:SV_POSITION;
                float3 world:TEXCOORD0;
                float2 uv:TEXCOORD1;
                half3 normal:TEXCOORD2;
                half4 paint:COLOR;
            };
            F Vert(V v)
            {
                F o;
                float3 p=v.p.xyz;
                float3 n=v.n;
                // Rigid islands share a single draw. Local UVs follow each moving part.
                if(v.joint.x>.5)
                {
                    if(v.joint.x<1.5)
                    {
                        p=mul(_ArmOne,float4(p,1)).xyz;
                        n=mul((float3x3)_ArmOne,n);
                    }
                    else if(v.joint.x<2.5)
                    {
                        p=mul(_ArmTwo,float4(p,1)).xyz;
                        n=mul((float3x3)_ArmTwo,n);
                    }
                    else
                    {
                        p=mul(_ArmThree,float4(p,1)).xyz;
                        n=mul((float3x3)_ArmThree,n);
                    }
                }
                o.world=TransformObjectToWorld(p);
                o.pos=TransformWorldToHClip(o.world);
                o.normal=TransformObjectToWorldNormal(n);
                half3 side=abs(v.n);
                o.uv=(side.y>.7 ? v.p.xz : side.x>.7 ? v.p.zy : v.p.xy)*.72;
                o.paint=half4(v.paint.rgb*v.paint.rgb,v.paint.a);
                return o;
            }

            half4 Frag(F i):SV_Target
            {
                float3 eye=GetCameraPositionWS();
                if(_FrontierDeckMarker.z>.5)
                {
                    float3 hero=_FrontierDeckMarker.xwy;
                    float3 axis=normalize(eye-hero);
                    float3 d=i.world-hero;
                    float z=dot(d,axis);
                    if(z>.25)
                    {
                        float open=smoothstep(.57,1.21,length(d-axis*z));
                        clip(open-frac(52.982*frac(dot(floor(i.pos.xy),float2(.06711,.005837))))-.0001);
                    }
                }
                half3 n=normalize(i.normal);
                half3 v=normalize(eye-i.world);
                half3 sun=half3(-.44,.80,-.405);
                half rim=1-saturate(dot(n,v));
                rim*=rim;
                half reflection=saturate(dot(n,normalize(sun+v)));
                reflection*=reflection;reflection*=reflection;
                reflection*=reflection;reflection*=reflection;
                half3 baseTone=i.paint.rgb;
                half id=i.paint.a;
                half3 lit;
                if(id<.43h)
                {
                    // Hot fixed emitters, amber-to-mint status lamps, local livery.
                    half3 led=id<.13h ? _Region.rgb : id<.25h ?
                        lerp(baseTone,half3(.035,1,.48),_Status.x) : baseTone;
                    lit=led*(1.12h+.76h*_Status.z+.16h*_Status.x)+.16h*rim;
                    lit=lerp(lit,half3(.019,.065,.09),_Status.w*.94h);
                }
                else if(id<.59h)
                {
                    // Simulated horizon and glints keep the visor readable at
                    // toy scale in overhead view without a reflection probe.
                    half3 r=reflect(-v,n);
                    half h=r.y+r.x*.16;
                    half edge=saturate(1-abs(h-.13h)*8);
                    half3 sky=lerp(half3(.018,.021,.052),baseTone,saturate(h+.52h));
                    lit=sky+half3(.12,.32,.45)*(rim+.74h*edge)+.68h*reflection*reflection;
                    lit+=_Region.rgb*.13h*saturate(1-abs(h+.28h)*20);
                }
                else
                {
                    half3 metal=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,i.uv).rgb;
                    if(id<.76h)
                    {
                        float stripe=frac((i.uv.x+.64*i.uv.y)*11);
                        baseTone*=1-.88h*smoothstep(.42,.49,stripe)*(1-smoothstep(.91,1,stripe));
                    }
                    half rough=saturate(.58h+.55h*metal.r);
                    half gloss=id>.95h ? .17h:.44h;
                    half3 sky=lerp(half3(.29,.25,.23),half3(.56,.64,.76),saturate(.55h+.56h*n.y));
                    lit=baseTone*rough*(sky+half3(.91,.83,.68)*saturate(dot(n,sun)));
                    lit+=half3(.97,.92,.79)*reflection*gloss*(metal.b+.45h);
                    lit+=rim*(half3(.063,.088,.106)+.086h*_Region.rgb);
                    lit*=.52h+.48h*saturate(i.world.y*2.9);
                }
                lit+=_Status.y*(half3(.056,.41,.32)+.32h*rim);
                half haze=smoothstep(29,69,length(eye-i.world))*.4h;
                return half4(lerp(lit,half3(.11,.17,.22),haze),1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
