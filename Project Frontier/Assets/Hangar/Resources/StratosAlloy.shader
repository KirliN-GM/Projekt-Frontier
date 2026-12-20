Shader "Frontier/StratosAlloy"
{
    Properties {
        [NoScaleOffset] _Wear("Alloy", 2D) = "white" {}
        [NoScaleOffset] _Shade("Deck shade", 2D) = "black" {}
        _Storm("Flash",Float)=0
        _Power("Beacon",Float)=0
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
            TEXTURE2D(_Shade); SAMPLER(sampler_Shade);
            CBUFFER_START(UnityPerMaterial)
                float _Storm,_Power;
            CBUFFER_END
            float4 _FrontierDeckMarker;
            struct V {
                float4 p : SV_POSITION;
                float3 w : TEXCOORD0;
                float3 n : TEXCOORD1;
                float3 uv : TEXCOORD2;
                half4 c : COLOR;
            };
            V Vert(float3 p:POSITION,float3 n:NORMAL,float2 uv:TEXCOORD0,half4 tint:COLOR)
            {
                V o;
                if(tint.a>.17&&tint.a<.2) {
                    float wind=sin(p.z*.65-_Time.y*1.95)+.47*sin(p.z*2.7+_Time.y*3.2);
                    p.x+=uv.x*(.46*wind+.2*sin(_Time.y*.64));
                    p.y+=uv.x*.18*wind;
                }
                o.w=TransformObjectToWorld(p);
                o.p=TransformWorldToHClip(o.w);
                o.n=TransformObjectToWorldNormal(n);
                o.uv=float3(uv,p.z);
                o.c=half4(tint.rgb*tint.rgb,tint.a);
                return o;
            }
            half4 Frag(V i):SV_Target
            {
                float3 eye=GetCameraPositionWS();
                if(_FrontierDeckMarker.z>.5 && i.w.y>.45) {
                    float3 t=_FrontierDeckMarker.xwy;
                    float3 axis=normalize(eye-t);
                    float3 diff=i.w-t;
                    float h=dot(diff,axis);
                    if(h>.2) {
                        float f=smoothstep(1.35,2.44,length(diff-axis*h));
                        clip(f-frac(52.982*frac(dot(floor(i.p.xy),float2(.06711,.005837))))-.0001);
                    }
                }
                float3 ray=i.w-eye;
                float distanceToEye=length(ray);
                float3 d=ray/max(.001,distanceToEye);
                half3 n=normalize(i.n);
                const half3 sun=normalize(half3(-.48,.21,.9));
                half dir=saturate(dot(d,sun));
                half light=pow(dir,9);
                half3 haze=lerp(half3(.57,.323,.395),half3(1,.54,.238),light);
                half m=i.c.a;
                half3 col=i.c.rgb;
                // Vertex alpha is a surface code shared by the six sectors.
                if(m<.044h) {
                    clip(_Storm-.042);
                    return half4(half3(.93,1,1)*(.46+_Storm*2),1);
                }
                if(m<.17h) {
                    half pulse=sin(i.w.y*1.16+i.w.z*.69-_Time.y*3.9);
                    if(m<.1) col=lerp(col,half3(.026,.94,.87),_Power);
                    col*=1.71+.38*pulse;
                } else {
                    half plate=step(.51,m)*(1-step(.68,m));
                    float2 tileUV=plate>0?float2(i.uv.x,i.uv.z):i.uv.xy;
                    half3 wear=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,tileUV*.19).rgb;
                    half up=saturate(n.y);
                    half face=saturate(dot(n,sun));
                    half reflection=saturate(dot(reflect(d,n),sun));
                    half rim=pow(saturate(1+dot(d,n)),3);
                    half3 illumination=half3(.345,.402,.58)*(.55+.55*up)+
                        half3(1,.554,.277)*face*1.85+half3(.112,.051,.056)*(1-up);
                    half shine=pow(reflection,31)*(.56+wear.b)+pow(reflection,6)*.155;
                    if(m>.27 && m<.41) {
                        half windows=smoothstep(.35,.47,frac(i.uv.x*1.5));
                        col=col*(.25+.71*up)+half3(.024,.048,.095)+rim*haze*.64+shine*haze;
                        col+=half3(.34,.17,.047)*windows*smoothstep(.53,.73,wear.g);
                    } else {
                        col*=.67+wear.r*.43;
                        half shade=1;
                        if(plate>0){
                            float x=i.uv.x;
                            float z=i.uv.z;
                            float2 t=tileUV/float2(2.4,3);
                            float2 aa=clamp(fwidth(t),.0001,.12);
                            float2 g=abs(frac(t+.5)-.5);
                            float2 gap=1-smoothstep(.002,.006+aa,g);
                            float2 trim=1-smoothstep(.005,.012+aa,abs(g-.037));
                            col*=1-.56*max(gap.x,gap.y)+.076*max(trim.x,trim.y);
                            col+=half3(.145,.065,.016)*smoothstep(.59,.82,wear.g);
                            // Contact occlusion, a railing's soft shadow and the
                            // alternating ribs of the ballast bay on brushed plates.
                            float edge=i.uv.y-abs(x);
                            float offsetToRail=x+i.uv.y;
                            float pick=abs(frac((z+offsetToRail*1.67)/3)-.5);
                            float2 projected=float2((i.w.x+32)/64,(z+20)*(3.0/1024.0));
                            shade*=1-.47*SAMPLE_TEXTURE2D(_Shade,sampler_Shade,projected).r;
                            shade*=.64+.36*smoothstep(.16,2.2,edge);
                            shade*=1-.27*(1-smoothstep(.022,.086,pick))*(1-smoothstep(.2,3.8,offsetToRail));
                            shade*=1-.42*smoothstep(146,155,z)*(1-smoothstep(188,202,z))*
                                 (.37+.63*smoothstep(.02,.24,frac((z+.46*x)*.105)));
                            float band=abs(abs(x)-3.36);
                            half edgePaint=1-smoothstep(.032,.071+aa.x,band);
                            col=lerp(col,half3(.843,.497,.174),edgePaint*.84);
                            shine*=.38+.58*wear.g;
                        }
                        col=col*illumination+haze*(shine*.48+.117*rim);
                        col*=shade;
                    }
                    col+=half3(.24,.43,.8)*_Storm*up*.35;
                }
                float fog=1-exp2(-.0058*max(0,distanceToEye-16));
                fog=max(fog,smoothstep(352,470,distanceToEye));
                fog=max(fog,smoothstep(17,92,-i.w.y));
                return half4(lerp(col,haze+half3(.38,.47,.69)*_Storm,fog),1);
            }
            ENDHLSL
        }
    }
}
