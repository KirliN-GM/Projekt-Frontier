Shader "Frontier/ArsenalSurface"
{
    Properties
    {
        _Wear ("Steel abrasion", 2D) = "gray" {}
        _Grain ("Granules", 2D) = "gray" {}
        _Shade ("Contact occlusion", 2D) = "black" {}
        _Lights ("Workshop lighting", 2D) = "black" {}
        _Detail ("Surface detail", Float) = 2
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
            #include "../CoverFade.hlsl"
            #include "../IndustrialLight.hlsl"
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Grain); SAMPLER(sampler_Grain);
            TEXTURE2D(_Shade); SAMPLER(sampler_Shade);
            TEXTURE2D(_Lights); SAMPLER(sampler_Lights);
            float4 _Stamp;
            float _Detail;
            struct V { float4 vertex : POSITION; half4 color : COLOR; half3 normal : NORMAL; };
            struct F {
                float4 pos : SV_POSITION;
                float3 world : TEXCOORD0;
                float3 local : TEXCOORD1;
                half3 normal : TEXCOORD2;
                half4 tint : TEXCOORD3;
            };
            F vert(V a)
            {
                F o;
                o.local=a.vertex.xyz;
                o.world=TransformObjectToWorld(a.vertex.xyz);
                o.pos=TransformWorldToHClip(o.world);
                o.normal=TransformObjectToWorldNormal(a.normal);
                o.tint=half4(a.color.rgb*a.color.rgb,a.color.a);
                return o;
            }
            half4 frag(F i) : SV_Target
            {
                FrontierCoverFade(i.world,i.pos.xy,1.0);
                float3 p=i.local;
                float3 eye=GetCameraPositionWS()-i.world;
                float range=length(eye);
                half3 n=normalize(i.normal);
                half3 v=eye/max(range,.001);
                half tag=i.tint.a*255;
                float2 uv=abs(n.y)>.65h?p.xz:float2(abs(n.z)>.65h?p.x:p.z,p.y);
                float2 stamp=p.xz*_Stamp.xy+_Stamp.zw;
                half3 lamp=SAMPLE_TEXTURE2D(_Lights,sampler_Lights,stamp).rgb;
                half4 wear=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.37);
                half4 grain=SAMPLE_TEXTURE2D(_Grain,sampler_Grain,uv*float2(.157,.088));
                half grime=clamp(.65h+.67h*wear.g+.88h*(grain.a-.5h),.27h,1.23h);
                half3 c=i.tint.rgb;
                half facing=saturate(dot(n,half3(-.39,.74,-.55)));
                half rim=1-saturate(dot(n,v));
                half spec=saturate(dot(normalize(v+half3(-.22,.95,.18)),n));
                float2 aa=clamp(fwidth(uv),.002,.15);
                UNITY_BRANCH if(tag<64)
                {
                    c*=2.6h+.14h*sin(_Time.y*3.1+p.z);
                }
                else if(tag>125 && tag<208)
                {
                    half stain=grain.g+.23h*wear.g;
                    half soaked=smoothstep(.55h,.72h,stain);
                    half detail=1;
                    if(_Detail>.5)
                        detail=clamp(.86h+SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*float2(.18,1.4)).g*.36h,.74h,1.16h);
                    if(tag<156) // loading yards, water in broken tarmac
                    {
                        c*=half3(.24,.26,.31)+lamp*1.6;
                        c+=soaked*(lamp+.08h)*(.027h+.16h*pow(spec,29));
                        c*=.93h-.39h*smoothstep(.72h,.85h,wear.r);
                    }
                    else // brushed concrete and small ceramic tiles
                    {
                        float2 cell=abs(frac(uv*(tag>185?1.54:float2(.245,.414)))-.5);
                        float joint=smoothstep(.491-.4*aa.x,.5,max(cell.x,cell.y));
                        c*=half3(.21,.22,.24)+lamp*.99h;
                        c*=1-(tag>185?.43:.22)*joint;
                        c*=1-.37h*soaked;
                        c+=lamp*pow(spec,18)*.063h;
                    }
                    c*=grime*detail;
                    c*=.93h+.22h*saturate(lamp.g+grain.a-.41h);
                }
                else
                {
                    half3 key=half3(.23,.26,.32)+.49h*facing+lamp*.65h;
                    c*=key*(.21h+.81h*grime);
                    if(tag<125)c+=half3(.04,.16,.29)*(.21h+rim+pow(spec,13));
                    else if(tag<236)
                    {
                        float seam=smoothstep(.477-aa.x*.3,.5,abs(frac(uv.x*.82)-.5));
                        c*=1-.37h*seam;
                        c*=.6h+.56h*saturate(p.y*.59);
                    }
                    else c+=.053h*pow(spec,30)*wear.g+half3(.008,.015,.022)*rim*rim;
                }
                if(p.y<.34h)
                {
                    half shadow=SAMPLE_TEXTURE2D(_Shade,sampler_Shade,stamp).r;
                    c*=1-.91h*shadow*saturate(1.13h-p.y*3);
                }
                if(n.y>.6h)c*=scoutContact(i.world,distance(i.world.xz,_FrontierFootL.xz));
                c=industrialLight(c,i.world,tag<64?1:0);
                return half4(lerp(c,half3(.012,.02,.034),smoothstep(46,102,range)),1);
            }
            ENDHLSL
        }
    }
}
