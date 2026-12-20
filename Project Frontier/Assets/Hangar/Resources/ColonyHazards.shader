Shader "Frontier/Transit warning" {
    Properties {
        _Kind("World",Float)=0
        _Signal("Charge, active, cooldown",Vector)=(0,0,0,0)
    }
    SubShader {
        Tags { "Queue"="Transparent+2" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Blend SrcAlpha OneMinusSrcAlpha
        Cull Off ZWrite Off
        Pass {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _Signal;
                float _Kind;
            CBUFFER_END
            struct V {float4 p:SV_POSITION;float4 uv:TEXCOORD0;};
            V Vert(float3 p:POSITION,float4 uv:TEXCOORD0)
            {
                V o;
                if(uv.z>2.5)p.y*=.19+.23*_Signal.x+.58*_Signal.y;
                o.p=TransformObjectToHClip(p);
                o.uv=uv;
                return o;
            }
            half4 Frag(V i):SV_Target
            {
                float2 p=i.uv.xy;
                float type=i.uv.z,k=i.uv.w;
                float load=_Signal.x,fire=_Signal.y,cool=_Signal.z;
                float t=_Time.y;
                half3 natural=_Kind<.5?half3(.09,.85,1):_Kind<1.5?half3(1,.17,.012):
                    _Kind<2.5?half3(.26,.39,1):_Kind<3.5?half3(.64,1,.09):half3(1,.66,.08);
                float pulse=.5+.5*sin(load*21);
                half3 warning=lerp(half3(1,.38,.037),half3(1,.03,.044),load)*(.83+.57*pulse);
                half3 light=load>0?warning:natural*(.63-.43*cool);
                if(type<.5) {
                    float rim=step(.931,abs(p.y))+step(.981,abs(p.x));
                    float hatch=step(.48,frac(p.x*11-p.y*.82));
                    float strip=step(.79,abs(p.y));
                    float grille=step(.22,frac(p.x*29));
                    half3 base=half3(.018,.04,.063)*(.48+grille);
                    base+=light*(.081+.21*hatch)*(.53+fire);
                    base+=strip*hatch*light*.71;
                    if(load>0 && abs(p.x)>1-load && abs(p.y)<.22)base+=light*.84;
                    return half4(lerp(base,light,saturate(rim)),.92);
                }
                if(type<1.5)return half4(.079,1,.69,.97);
                if(type<2.5)return half4(light,.84);
                if(type>3.5) {
                    float laser=abs(frac(p.y*1.52+t*.4)-.5);
                    float live=(_Kind>3.5)?1-smoothstep(.04,.18,laser):0;
                    return half4(natural+live*.62,fire*live*.95);
                }
                float h=.5+.5*p.y;
                float s=t*6.2+k*8.15;
                float dx=abs(p.x);
                float shape;
                if(_Kind<.5) {
                    // Irregular crystalline tips push up from the frozen grate.
                    float width=.88*(1-h)*(.76+.23*sin(k*8));
                    shape=(1-smoothstep(width,width+.043,dx))*(.73+.27*step(0,p.x));
                } else if(_Kind<1.5) {
                    float plume=abs(p.x+.24*sin(h*5.7+s));
                    shape=(1-smoothstep(.04,.94,plume+.61*h))*(.89+.11*sin(s+h*8));
                } else if(_Kind<2.5) {
                    float arc=abs(p.x+.42*sin(h*11+s)+.18*sin(h*35-s));
                    shape=1-smoothstep(.044,.27,arc);
                } else if(_Kind<3.5) {
                    float2 spore=float2(p.x+.39*sin(s*.39),frac(h*2.7-t*.92-k*.19)-.5);
                    shape=(1-smoothstep(.028,.256,length(spore)))*(1-h*.4);
                } else {
                    shape=1-smoothstep(.04,.16,dx);
                }
                return half4(natural+shape*.37,shape*(fire>.5?.92:.52*load));
            }
            ENDHLSL
        }
    }
}