Shader "Frontier/Infested maintenance unit"
{
    Properties { [PerRendererData] _DroneSignal ("Charge, impact, collapse, phase", Vector) = (0,0,0,0) }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../Fallen.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"

            CBUFFER_START(UnityPerMaterial)
                float4 _DroneSignal;
            CBUFFER_END

            struct Attributes { float4 vertex:POSITION; float3 normal:NORMAL; float4 color:COLOR; };
            struct Interpolators
            {
                float4 pos:SV_POSITION;
                half3 normal:TEXCOORD0;
                half3 view:TEXCOORD1;
                float3 local:TEXCOORD2;
                half4 tint:COLOR;
                half flicker:TEXCOORD3;
            };

            Interpolators Vert(Attributes v)
            {
                Interpolators o;
                float3 p=v.vertex.xyz;
                float time = _Time.y + _DroneSignal.w;
                float power = 1-_DroneSignal.z;
                // Organic strands and lift exhaust flex per vertex, leaving the rigid hull intact.
                if (v.color.a>.26 && v.color.a<.55)
                {
                    float tip = saturate((-p.y-.34)*2.1);
                    p.xz += float2(.075,.085)*tip*power*sin(time*5+p.y*7+p.xz*4.3);
                }
                if (v.color.a>.9)
                    p.y -= saturate(-p.y-.27)*power*(.26+.18*sin(time*38+p.x*8));
                float3 world=TransformObjectToWorld(p);
                if (power<=0) world.y=max(world.y,TransformObjectToWorld(float3(0,0,0)).y-.368);
                o.pos=TransformWorldToHClip(world);
                o.view=GetWorldSpaceViewDir(world);
                o.normal=TransformObjectToWorldNormal(v.normal);
                o.local=v.vertex.xyz;
                o.tint=v.color;
                o.flicker=.5+.5*sin(time*4+12.566*_DroneSignal.x*_DroneSignal.x);
                return o;
            }

            // Stable speckles in local space, with distance fade to avoid grain flicker.
            half wear(float3 p)
            {
                float3 q=frac(floor(p*float3(93,166,108))*.1031);
                q+=dot(q,q.yzx+33.33);
                return frac((q.x+q.y)*q.z);
            }

            half4 Frag(Interpolators i):SV_Target
            {
                half mask=i.tint.a;
                half charge=_DroneSignal.x;
                half kick=_DroneSignal.y;
                half down=_DroneSignal.z;
                half wave=i.flicker;
                half3 original=i.tint.rgb*i.tint.rgb;
                float3 p=i.local;
                half3 v=normalize(i.view);
                half3 n=normalize(i.normal);
                half3 fallen=fallenFinish(i.tint.rgb,n,v,step(.4h,mask));
                UNITY_BRANCH if (down>=1) return half4(fallen,1);
                half3 l=GetMainLight().direction;
                half glancing=1-saturate(dot(n,v));
                half aperture=length(p.xy);
                half optic=step(.36,p.z)*(1-smoothstep(.115h,.29h,aperture));
                half3 rgb;
                if(mask>.4h)
                {
                    half brightness = mask>.90h ? .8h+wave*.5h : 1.16h+wave*.35h;
                    if (mask>.55h && mask<.9h)
                    {
                        original = lerp(original,half3(1,.69,.36),charge*charge);
                        brightness += charge*(1+wave);
                    }
                    rgb = original * brightness;
                    if (mask>.55h && mask<.9h && optic>.55h)
                    {
                        // Layered aperture, dark outer glass and a narrow reflected strip.
                        half iris=saturate(1-aperture*6.6h);
                        half3 glassN=normalize(half3(p.x*4,p.y*4,1));
                        half glint=pow(saturate(dot(glassN,normalize(half3(-.2,.27,1)))),86.0h);
                        float2 irisUV=p.xy/max(.01h,aperture);
                        half streak=abs(frac(irisUV.x*21+irisUV.y*12)-.5h);
                        half groove=1-smoothstep(.001h,.004h,abs(aperture-.095h));
                        rgb=lerp(half3(.1,.003,.001),rgb, .13h+iris*iris*3.1h);
                        rgb*=1-.62h*groove-.40h*streak;
                        rgb+=half3(.99,.33,.06)*smoothstep(.115h,.135h,aperture);
                        rgb+=half3(1,.95,.78)*glint*1.35h;
                    }
                }
                else
                {
                    half metal=1-step(.08h,mask);
                    half organic=step(.24h,mask);
                    half edge=glancing;
                    half spec = pow(saturate(dot(n,normalize(v+l))),lerp(32.0h,13.0h,organic));
                    if (mask>.10h && mask<.24h)
                    {
                        float scale = saturate(.18-dot(fwidth(i.local),float3(1,1,1)))*6;
                        half stain = saturate(10*(wear(i.local)-.902h));
                        half grime=wear(p*float3(.36,.09,.4))*.35h+wear(p*float3(.23,.77,.24))*.21h;
                        original *= .84h-grime*.46h;
                        original = lerp(original,half3(.105,.029,.008),saturate(scale)*stain*.85h);
                        half bevel = 1-smoothstep(0.0h,.026h,abs(aperture-.37h));
                        original *= 1.0h - bevel*.62h*saturate(p.z*6.0h);
                    }
                    half3 sky=half3(.21,.26,.38)+n.y*.18;
                    half diffuse=saturate(dot(n,l));
                    half grad=saturate(.64h+p.y*.92h);
                    rgb=original*(sky+diffuse*half3(.7,.57,.45))*lerp(.54h,1.21h,grad);
                    // Broad soft box reflection and the warm reflection of the iris.
                    half3 ray=reflect(-v,n);
                    half strip=exp2(-62.0h*abs(.41h-ray.y))+.45h*exp2(-40.0h*abs(.26h+ray.y));
                    rgb+=half3(.23,.31,.44)*strip*(.28h+.71h*metal);
                    rgb+=half3(.38,.057,.006)*optic;
                    if (organic>.5h)
                    {
                        half pearl=sin(dot(p,float3(27,32,14)));
                        rgb*=half3(.63,.24,.52);
                        rgb+=half3(.12,.007,.063)*(.55+.45*pearl)*grad;
                        rgb+=half3(.24,.17,.3)*strip;
                    }
                    rgb+=spec*lerp(half3(.055,.058,.07),half3(.29,.32,.38),metal);
                    rgb+=edge*edge*edge*lerp(half3(.15,.23,.36),half3(.29,.014,.12),organic);
                    // Warm under-light when winding up, visible even from directly above.
                    rgb+=half3(.93,.082,.022)*charge*(.12+.32*wave+edge*.62+optic*.65);
                }
                rgb+=half3(1.4,.31,.08)*saturate(kick)*(.18h+glancing*.6h+optic*.32h);
                rgb=lerp(rgb,fallen,down);
                return half4(rgb,1);
            }
            ENDHLSL
        }
    }
}
