Shader "Frontier/PolarIce"
{
    Properties
    {
        _Wear ("Frost on alloy", 2D) = "gray" {}
        _Grain ("Drifts", 2D) = "gray" {}
        _Shade ("Equipment shadows", 2D) = "black" {}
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
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Grain); SAMPLER(sampler_Grain);
            TEXTURE2D(_Shade); SAMPLER(sampler_Shade);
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
                half3 sun=half3(-.52,.71,-.47);
                half facing=saturate(dot(n,sun));
                half rim=1-saturate(dot(n,v));
                float2 uv=abs(n.y)>.65h?p.xz:float2(abs(n.z)>.65h?p.x:p.z,p.y);
                half4 grit=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.39);
                half4 snow=SAMPLE_TEXTURE2D(_Grain,sampler_Grain,uv*float2(.055,.122));
                half tag=i.tint.a*255;
                half3 c=i.tint.rgb;
                half3 key=half3(.25,.39,.61)+half3(.79,.71,.56)*facing;
                half frost=clamp(.72h+.47h*grit.g+.45h*(snow.a-.48h),.55h,1.24h);
                half gloss=saturate(dot(normalize(sun+v),n));
                float2 aa=clamp(fwidth(uv),.002,.19);
                UNITY_BRANCH if(tag<64) // lamps and slowly travelling signal
                {
                    c*=1.98h+.27h*sin(_Time.y*2.7-p.z*.7+p.y*.41);
                }
                else if(tag<125) // cryoglass, ice
                {
                    half vein=smoothstep(.57,.74,snow.g+grit.g*.36);
                    c=c*key*frost+half3(.05,.21,.27)*(rim+vein*.45)+pow(gloss,40)*.45;
                }
                else if(tag<185) // wind-scoured snow and packed vehicle tracks
                {
                    float d=abs(p.x);
                    float parallel=abs(d-1.42+.18*sin(p.z*.119));
                    float compact=1-smoothstep(.19,.42,parallel+(snow.a-.5)*.49);
                    float tread=1-smoothstep(.26-aa.y,.47,abs(frac(p.z*2.9+parallel*.64)-.5));
                    float road=(1-smoothstep(3,5,d))*(1-smoothstep(543,552,p.z));
                    half relief=clamp(.81h+.52h*(snow.a-.35h)+.23h*(grit.g-.36h),.57h,1.18h);
                    c=c*key*relief;
                    c*=1-road*(.12+compact*(.23+.14*tread));
                    c+=half3(.16,.18,.17)*pow(gloss,17);
                }
                else // ceramic tiles, steel ribs and painted structures
                {
                    float2 cell=abs(frac(uv*float2(.67,.5))-.5);
                    float seamWidth=smoothstep(.473-aa.x*.25,.5,max(cell.x,cell.y));
                    c*=key*frost*(1-.33*seamWidth);
                    c+=pow(gloss,27)*.19+half3(.017,.041,.068)*rim*rim;
                    if(_Detail>.5)c+=half3(.051,.067,.088)*saturate(n.y)*smoothstep(.38,.67,snow.g);
                }
                if(p.y<.10 && n.y>.6h)
                {
                    half shadow=SAMPLE_TEXTURE2D(_Shade,sampler_Shade,p.xz*_Stamp.xy+_Stamp.zw).r;
                    c*=1-shadow*half3(.90,.73,.51);
                    if(_Detail>.5 && tag>125 && tag<185)
                    {
                        float2 wind=p.xz*float2(.055,.48)-float2(.13,.21)*_Time.y;
                        half drift=SAMPLE_TEXTURE2D(_Grain,sampler_Grain,wind).a;
                        c+=half3(.088,.094,.1)*smoothstep(.42,.64,drift)*(1-shadow);
                    }
                }
                if(n.y>.6h)c*=scoutContact(i.world,distance(i.world.xz,_FrontierFootL.xz));
                return half4(lerp(c,half3(.38,.58,.72),smoothstep(42,122,range)),1);
            }
            ENDHLSL
        }
    }
}
