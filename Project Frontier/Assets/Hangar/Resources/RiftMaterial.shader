Shader "Frontier/RiftMaterial" {
 Properties {
    [NoScaleOffset] _Wear("Alloy",2D)="white"{}
    [NoScaleOffset] _Crust("Fracture distance",2D)="gray"{}
    _Hot("Foundry",Float)=0
 }
 SubShader {
    Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
    Pass {
        Tags { "LightMode"="UniversalForwardOnly" }
        HLSLPROGRAM
        #pragma target 3.0
        #pragma vertex Vert
        #pragma fragment Frag
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
        TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
        TEXTURE2D(_Crust); SAMPLER(sampler_Crust);
        CBUFFER_START(UnityPerMaterial)
            float _Hot;
        CBUFFER_END
        float4 _FrontierDeckMarker;
        struct V {
            float4 p : SV_POSITION;
            float3 w : TEXCOORD0;
            half3 n : TEXCOORD1;
            float2 uv : TEXCOORD2;
            half4 c : COLOR;
        };
        V Vert(float3 p:POSITION,float3 n:NORMAL,float2 uv:TEXCOORD0,half4 paint:COLOR){
            V o;
            o.w=TransformObjectToWorld(p);
            o.p=TransformWorldToHClip(o.w);
            o.n=TransformObjectToWorldNormal(n);
            o.uv=uv;
            o.c=half4(paint.rgb*paint.rgb,paint.a);
            return o;
        }
        half4 Frag(V i):SV_Target {
            float3 eye=GetCameraPositionWS();
            if(_FrontierDeckMarker.z>.5 && i.w.y>.45) {
                float3 t=_FrontierDeckMarker.xwy;
                float3 axis=normalize(eye-t);
                float3 diff=i.w-t;
                float h=dot(diff,axis);
                if(h>.2) {
                    float f=smoothstep(1.43,2.52,length(diff-axis*h));
                    clip(f-frac(52.982*frac(dot(floor(i.p.xy),float2(.06711,.005837))))-.0001);
                }
            }
            float3 ray=i.w-eye;
            float dist=length(ray);
            half3 d=ray/max(.001,dist);
            half3 n=normalize(i.n);
            half3 sun=normalize(half3(-.57,.52,.96));
            half lit=saturate(dot(n,sun)),up=saturate(n.y);
            half rim=pow(saturate(1+dot(d,n)),3);
            half gloss=pow(saturate(dot(reflect(d,n),sun)),24);
            half a=i.c.a;
            float t=_Time.y;
            half3 v=i.c.rgb;
            half3 mist=lerp(half3(.199,.381,.612),half3(.502,.106,.066),_Hot);
            half3 direct=lerp(half3(.673,.992,1),half3(1,.449,.19),_Hot);
            half3 bounce=lerp(half3(.302,.393,.617),half3(.342,.273,.358),_Hot);
            float2 uv=i.uv;
            half3 grit=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.176).rgb;
            float2 fissure=uv*.108+(grit.rg-.5)*.032;
            float2 flow=float2(.032*t,.012*t);
            if(a>.49 && a<.61) fissure+=flow;
            half seam=SAMPLE_TEXTURE2D(_Crust,sampler_Crust,fissure).r;
            half sparkling=1-smoothstep(.011,.092,seam);
            if(a<.14) {
                half pulse=.5+.5*sin(t*3.4+floor(i.w.z*.62));
                v*=1.53+.47*pulse;
            } else if(a<.28) {
                v+=rim*direct*.34+half3(.022,.05,.083);
                v+=gloss*direct;
                half port=smoothstep(.29,.48,frac(i.uv.x*1.1))*smoothstep(.48,.75,grit.g);
                v+=half3(.54,.257,.087)*port;
            } else if(a<.48) {
                // Slats and heated billet holders move lengthwise on the belt.
                float pitch=frac(i.uv.x*.48-t*.82);
                half hotMetal=(1-smoothstep(.24,.31,abs(pitch-.5)))*smoothstep(.18,.48,grit.r);
                v=v*(.55+grit.r)+hotMetal*half3(1.24,.214,.018)+smoothstep(.91,.935,pitch)*.29;
            } else if(a<.61) {
                half moving=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.061-flow*.73).g;
                half energy=smoothstep(.21,.79,moving+grit.g*.31);
                half core=saturate((1-seam*1.63)*energy+.35*sparkling+.17*grit.b);
                v=lerp(half3(.119,.012,.014),half3(1.66,.196,.006),core)+
                  half3(.88,.79,.092)*core*core*core;
            } else if(a<.79) {
                // Mineral colours vary by facet. Luminous seams meet inside 
                // the glacier; clouded caps scatter cold light.
                half frosted=smoothstep(.49,.88,up+grit.g*.27);
                half3 flake=half3(.589,.792,.962);
                v=lerp(v*(.31+.64*lit+.25*grit.r),flake,frosted);
                v+=half3(.051,.29,.347)*(1-seam)+half3(.43,.88,.983)*sparkling*.62;
                v+=rim*half3(.121,.412,.544)+gloss*.71;
            } else {
                half3 sky=bounce*(.78+.49*up)+direct*lit*1.24;
                v*=(.61+grit.r*.51)*sky;
                if(a<.91) {
                    v+=half3(.94,.141,.024)*sparkling*smoothstep(.36,.79,grit.g)*_Hot;
                    v+=up*(1-_Hot)*half3(.35,.514,.63);
                } else {
                    v+=gloss*direct*.47+rim*bounce*.25;
                }
                v+=half3(.264,.047,.009)*_Hot*(1-up)*saturate((5-i.w.y)*.19);
            }
            float haze=1-exp2(-max(0,dist-13)*lerp(.0064,.0084,_Hot));
            haze=max(haze,smoothstep(350,478,dist));
            return half4(lerp(v,mist,haze),1);
        }
        ENDHLSL
    }
 }
}
