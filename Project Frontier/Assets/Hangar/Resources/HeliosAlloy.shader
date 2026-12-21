Shader "Frontier/HeliosAlloy"
{
    Properties
    {
        _Wear ("Brushed metal", 2D) = "gray" {}
        _Rock ("Basalt grains", 2D) = "gray" {}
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
            #include "../IndustrialLight.hlsl"
            #include "../CoverFade.hlsl"

            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Rock); SAMPLER(sampler_Rock);
            struct V { float4 vertex : POSITION; half4 color : COLOR; half3 normal : NORMAL; float2 drive : TEXCOORD0; };
            struct F { float4 pos : SV_POSITION; float3 world : TEXCOORD0; float3 local : TEXCOORD1;
                half3 normal : TEXCOORD2; half4 tint : TEXCOORD3; };

            F vert(V a)
            {
                F o;
                float3 p=a.vertex.xyz, n=a.normal;
                millMotion(p,n,a.drive);
                o.world=TransformObjectToWorld(p);
                o.pos=TransformWorldToHClip(o.world);
                o.local=a.vertex.xyz;
                o.tint=half4(a.color.rgb*a.color.rgb,a.color.a);
                o.normal=TransformObjectToWorldNormal(n);
                return o;
            }

            half4 frag(F i) : SV_Target
            {
                float2 p=i.local.xz;
                FrontierCoverFade(i.world,i.pos.xy,1.0);
                float3 view=GetCameraPositionWS()-i.world;
                half direct=saturate(dot(i.normal,half3(-.6,.72,.35)));
                half4 steel=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,(p+i.local.yy*.55)/3.2);
                half4 grit=SAMPLE_TEXTURE2D(_Rock,sampler_Rock,(p+i.local.yy*.5)*.28);
                half3 c=i.tint.rgb;
                half id=i.tint.a;
                float2 slab=abs(frac(p*.5)-.5);
                float gap=max(slab.x,slab.y);
                float2 ward=abs(float2(abs(p.x)-10.86,abs(frac(p.y/50)*50-25)-10.65));
                if(id<.24h)c*=2.6h;
                else if(id<.69h)
                {
                    c*=half3(.8,.92,1.14)*(.43h+1.1h*direct)*max(.18h,.79h+1.74h*(grit.a-.51h)+grit.g-.5h);
                }
                else if(id<.82h)
                {
                    // Ferrum. Tags separate the plate bed, painted lanes and work bays.
                    float sector=floor(p.y/50);
                    float station=frac(p.y/50)*50;
                    float x=abs(p.x), passage=abs(station-25);
                    half seam=1-smoothstep(.477,.498,gap);
                    half bevel=smoothstep(.454,.477,gap)*seam;
                    half bolts=1-smoothstep(.015,.031,length(slab-.424));
                    half light=saturate(.51h+steel.g*.72h+(grit.r-.5h)*.55h);
                    // Expose worn metal through the enamel on traffic lanes.
                    half wear=smoothstep(.57h,.76h,.67h*steel.b+.33h*grit.g);
                    c=lerp(c,half3(.09,.092,.084),wear*.78h);
                    if(id>.76h)
                    {
                        float2 d=abs(ward-float2(0.10,0.25));
                        half pool=exp2(-dot(ward,ward)*.074);
                        light*=.55h+.96h*pool+.13h*steel.r;
                        c+=half3(.026,.046,.054)*pool;
                        light*=.38h+.62h*smoothstep(-.28,.6,max(d.x-1.97,d.y-1.31));
                        light*=1-.38h*smoothstep(3.76,5.25,max(ward.x,ward.y));
                    }
                    else
                    {
                        // Only the three real elevated spans cast a bridge shadow.
                        if(sector==2 || sector==5 || sector==8)
                        {
                            float rise=saturate((18-passage)/9);
                            float shade=max(abs(p.x-1.23*rise)-2.69,passage-18);
                            light*=.34h+.66h*smoothstep(-.4,.74,shade);
                        }
                        float lane=abs(frac(p.x*.5)-.5);
                        light*=.81h+.17h*smoothstep(.06,.46,lane);
                        light+=.17h*exp2(-passage*.39);
                    }
                    c*=light*lerp(.29h,1,seam)*(1-.68h*bolts)+bevel*.18h;
                    c*=scoutContact(i.world,0);
                }
                else if(id<.995h)
                {
                    half seam=1-smoothstep(.479,.494,gap);
                    half highlight=smoothstep(.46,.48,gap)*seam;
                    half bolts=1-smoothstep(.015,.026,length(slab-.431));
                    half light=saturate(.6h+steel.r*.48h+grit.a*.4h-steel.b*.19h);
                    if(id<.90h)
                    {
                        float2 rails=float2(p.x*7,p.y*2);
                        float2 aa=clamp(fwidth(rails),.03,.47);
                        float2 bars=smoothstep(.22-aa,.24+aa,abs(frac(rails)-.5));
                        half grate=lerp(max(bars.x,bars.y),1,smoothstep(.4,.45,gap));
                        c*=.14h+.81h*grate;
                        light*=.6h+.4h*saturate(abs(p.x)*.5);
                    }
                    else if(id<.97h)
                    {
                        half pool=exp2(-dot(ward,ward)*.107);
                        light*=.51h+.9h*pool+.12h*steel.g;
                        light*=1-.48h*smoothstep(-.96,-.13,max(ward.x-4.8,ward.y-5.5));
                        c+=half3(.018,.035,.063)*pool;
                    }
                    else light*=.78h;
                    // Static contact darkening is evaluated with the floor finish.
                    // Keep the service bay, airlock and boss apron free of bridge shadows.
                    float street=abs(frac(p.y/50)*50-25);
                    float x=abs(p.x);
                    bool crossing=p.y>=0 && p.y<550 && (p.y<350 || p.y>=400);
                    if(crossing)
                    {
                        float rise=saturate((18-street)/9);
                        float beam=abs(p.x-1.6*rise)-2.72;
                        float shadow=max(beam,street-18);
                        half penumbra=.09h+.46h*rise;
                        half occluded=1-smoothstep(-penumbra,penumbra,shadow);
                        half canopy=1-smoothstep(-.4,.95,max(x-2.7,street-18));
                        light*=1-.56h*occluded-.23h*canopy;
                        float2 brace=float2(x-2.45,street-7.7);
                        light*=1-.75h*exp2(-dot(brace,brace)*1.6);
                        // Cast a shorter, softer shadow from the four ward walls.
                        float2 ext=ward-float2(4.79,5.48);
                        float2 litSide=abs(float2(abs(p.x-.84)-10.86,abs(frac((p.y+.54)/50)*50-25)-10.65));
                        half side=1-smoothstep(-.14,.32,max(litSide.x-4.81,litSide.y-5.50));
                        light*=1-.41h*side*smoothstep(-.2,.09,max(ext.x,ext.y));
                        light*=.6h+.4h*smoothstep(.03,.93,abs(max(ext.x,ext.y)));
                        half glow=exp2(-dot(ext,ext)*.47);
                        c+=half3(.01,.05,.096)*glow;
                        if(x<2.66 && street>18.08 && street<18.69)
                        {
                            float stripe=abs(frac(p.x*1.35+street*1.38)-.5);
                            half bands=smoothstep(.2,.3,stripe);
                            c=lerp(half3(.027,.031,.048),half3(.93,.49,.063),bands)*(.47h+.7h*steel.g);
                        }
                        float lamp=max(abs(x-3.68)-.044,abs(frac(p.y*.25)-.5)-.28);
                        c+=half3(.042,.29,.45)*(1-smoothstep(0,.15,lamp));
                    }
                    c*=light*lerp(.43h,1,seam)*(1-.69h*bolts)+highlight*.14h;
                    c*=scoutContact(i.world,0);
                }
                else c*=max(.15h,.47h+direct)*(.75h+steel.g*.45h);
                c=industrialLight(c,i.world,id<.1h?1:0);
                half haze=smoothstep(35,108,length(view));
                return half4(lerp(c,half3(.053,.081,.132),haze),1);
            }
            ENDHLSL
        }
    }
}
