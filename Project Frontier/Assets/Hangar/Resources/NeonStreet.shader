Shader "Frontier/NeonStreet"
{
    Properties
    {
        _Wear ("Rolled steel", 2D) = "gray" {}
        _Grain ("Surface microrelief", 2D) = "gray" {}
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
                o.tint=half4(a.color.rgb*a.color.rgb,a.color.a);
                o.normal=TransformObjectToWorldNormal(a.normal);
                return o;
            }
            float hash21(float2 cell)
            {
                float3 v=frac(cell.xyx*float3(.1031,.1030,.0973));
                v+=dot(v,v.yzx+33.33);
                return frac((v.x+v.y)*v.z);
            }
            half4 frag(F i) : SV_Target
            {
                FrontierCoverFade(i.world,i.pos.xy,1.0);
                float3 p=i.local;
                float3 eye=GetCameraPositionWS()-i.world;
                float range=length(eye);
                half3 v=eye/max(range,.001);
                half3 n=normalize(i.normal);
                half3 c=i.tint.rgb;
                half tag=i.tint.a*255;
                float t=_Time.y;
                float2 uv=abs(n.y)>.65h?p.xz:float2(abs(n.z)>.65h?p.x:p.z,p.y);
                half4 raw=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.32);
                half4 grain=SAMPLE_TEXTURE2D(_Grain,sampler_Grain,uv*.137);
                half facing=saturate(dot(n,half3(-.35,.76,.55)));
                half rim=1-saturate(dot(v,n));
                half3 key=half3(.105,.16,.29)+half3(.54,.55,.67)*facing;
                half3 neon=lerp(half3(.02,.67,1),half3(1,.018,.32),.5+.5*sin(p.z*.24+p.x*.15));
                float2 aa=clamp(fwidth(uv),.002,.21);
                half metal=clamp(.585h+.72h*raw.g+.61h*(grain.a-.5h),.39h,1.35h);
                UNITY_BRANCH if(tag<51)
                {
                    half pulse=sin(t*3.1+p.z*.55+p.y*.4)*.104h;
                    c=c*(2.5h+pulse)+.065h*c.gbr;
                }
                else if(tag<95)
                {
                    c=c*(1.5h+.24h*sin(t*2.7+p.x*.4))+neon*.18h*rim;
                }
                else if(tag<126)
                {
                    half gloss=saturate(dot(normalize(half3(-.36h,.77h,.354h)+v),n));
                    c=c*key*metal+neon*(.025h+.22h*rim*rim)*(.24h+.68h*facing)+pow(gloss,36)*.48h;
                }
                else if(tag<150)
                {
                    float scan=frac(uv.y*.37-t*.32);
                    float pixelFade=1-smoothstep(.018,.075,aa.y);
                    half detail=1-pixelFade*.38*smoothstep(.77,1,frac(uv.y*13));
                    half grid=1-.21h*pixelFade*step(.74,frac(uv.x*12));
                    c=c*(1.93h+scan*.52h)*detail*grid+.17h*smoothstep(.91,1,scan);
                }
                else if(tag<174)
                {
                    c=c*key*.86h+neon*(.036h+.19h*rim)*(.5h+.5h*sin(uv.y*5+uv.x*.62));
                }
                else if(tag<216)
                {
                    // Millimetre grooves, recessed stud heads and flaked safety paint.
                    // Filter the narrowest marks out before they become subpixel.
                    float pitch=tag<190?1.54:2.38;
                    float2 g=(frac(uv/pitch+.5)-.5)*pitch;
                    float2 q=abs(g);
                    float gap=pitch*.5-max(q.x,q.y);
                    float w=max(aa.x,aa.y);
                    half seam=smoothstep(.011-w*.48,.022+w*.48,gap);
                    half bevel=1-smoothstep(.033,.048+w*.3,gap);
                    float2 pin=q-(pitch*.5-.119);
                    half bolt=1-smoothstep(.017,.039+w*.2,length(pin));
                    half light=saturate(.49+.44*hash21(floor(uv/pitch+.5))+.31*raw.g);
                    half wear=saturate(grain.a*.93+raw.g*.59);
                    c*=lerp(.658h,1.09h,light)*metal;
                    if(tag>201)c*=.56h+.65h*wear;
                    else c*=half3(.285,.38,.55);
                    half edgeLit=saturate(.49h+.42h*sign(q.x>q.y ? g.x : g.y));
                    c=c*lerp(.12h,1.h,seam)+bevel*seam*edgeLit*.079h;
                    if(tag<201)
                    {
                        // Soot at each kerb and the two drainage seams along the avenue.
                        float z=frac(p.z/50)*50;
                        float bend=(frac(p.z/100)<.5?-1:1)*(p.z<50?4.7:2.6);
                        float roadX=p.x-bend*smoothstep(0,7,z)*(1-smoothstep(10,21,z));
                        float side=min(abs(roadX)-3.55,abs(z-25)-3.8);
                        float kerb=1-smoothstep(.05,.46,abs(side));
                        float shop=length(max(float2(abs(abs(p.x)-11.6)-2.5,abs(abs(z-25)-11)-3.9),0));
                        half contact=lerp(.195h,1.h,smoothstep(.03,1.9,shop));
                        if(p.z>0 && p.z<550 && abs(p.z-375)>25)
                            c*=contact*(1-.55*kerb);
                    }
                    if(_Detail>.5)c*=1-.69h*bolt;
                    // Shop reflections break up in the water on the slabs. The
                    // oscillation is tied to world coordinates, not to the camera.
                    float2 rp=p.xz+float2(v.x,v.z)*2.1;
                    float lane=frac((rp.y+1)/50);
                    half bank=saturate(.94-abs(abs(rp.x)-6.9)*.115);
                    half stripe=1-smoothstep(.027,.104,min(abs(lane-.28),abs(lane-.72)));
                    half flux=sin(t*2.3+rp.y*.28)*.1h+.87h;
                    half3 hue=lerp(half3(1,.018,.228),half3(.008,.44,1),smoothstep(-2,3,rp.x));
                    half damp=clamp(.24+1.12*grain.a+raw.g-.76,.09,.91);
                    if(_Detail>.5 && tag<201)
                    {
                        // Long, broken light paths on wet tiles. Metal brushing feeds the
                        // distortion so the highlights stay attached to the street.
                        float2 mirror=p.xz+v.xz*float2(2.6,3.8);
                        float rippleOffset=(raw.g-.45)*.55+(grain.a-.5)*.84;
                        float x=abs(mirror.x)+rippleOffset;
                        float y=abs(frac((mirror.y+.17*rippleOffset)/50)*50-25);
                        half sheen=saturate(.2+raw.g*2+grain.a*1.72-1.42);
                        half3 signColor=lerp(half3(1,.01,.245),half3(.019,.27,1),step(0,p.x));
                        half3 bulb=lerp(half3(.01,.46,.99),half3(1,.34,.037),step(0,p.x));
                        float2 dist=float2(x-8.28,y-11);
                        half pool=saturate(1-dot(dist*dist,float2(.041,.032)));
                        float2 lamp=float2(min(abs(x-5.7),abs(x-15.8)),y-4.35);
                        half beam=saturate(1-dot(lamp*lamp,float2(.28,.11)));
                        half slats=saturate(.38+sin(y*3.71)*.4+(grain.a*.37));
                        c+=signColor*(.047+.29*sheen*slats)*pool*pool;
                        c+=bulb*(.036+.41*sheen)*beam*beam;
                        float2 glare=mirror+float2(0,1.52);
                        half shine=saturate(1-abs(frac(glare.x*.17)*2-1)*1.25);
                        c+=half3(.028,.052,.095)*shine*shine*sheen*damp;
                    }
                    c+=hue*bank*bank*(.042h+.28h*stripe)*damp*flux;
                    c+=half3(.031,.075,.19)*rim*rim*damp;
                    if(_Detail>1.5)
                    {
                        float2 tile=floor(uv*1.35);
                        float cycle=frac(.76*t+hash21(tile));
                        float2 d=frac(uv*1.35)-.5;
                        float ripple=abs(length(d)-.39*cycle);
                        half ring=(1-smoothstep(0,.009+w*.47,ripple))*(1-cycle);
                        c+=half3(.046,.124,.168)*ring*damp*saturate(1-w*7);
                    }
                    c*=scoutContact(i.world,0);
                }
                else if(tag<238)
                {
                    float2 pane=uv*float2(.85,.76);
                    half window=step(.24,frac(pane.x))*step(.55,frac(pane.y));
                    float id=hash21(floor(pane));
                    c=c*key*metal*.51+window*step(.58,id)*lerp(half3(.062,.35,.72),half3(.87,.42,.154),step(.88,id))*(.2+.67*id)*smoothstep(.41,.98,frac(pane.y));
                }
                else
                {
                    // Cool reflected light under parapets, sharp lacquer rim,
                    // visible brushing at close range. No per-window light objects.
                    half ao=lerp(.42h,1.h,smoothstep(.01,.71,p.y));
                    c*=key*metal*ao;
                    c+=neon*(.004h+.048h*rim*rim)*ao;
                    if(_Detail>.5)
                    {
                        float2 panel=abs(frac(uv*float2(.71,.95))-.5);
                        float edge=max(panel.x,panel.y);
                        half groove=smoothstep(.47-aa.x*.4,.5,edge);
                        half scratch=saturate(2.9*raw.g-.82);
                        c*=1-groove*.59;
                        c+=half3(.104,.145,.22)*scratch*(1-smoothstep(.004,.012+aa.x*.5,abs(.467-edge)))*facing;
                        half reflected=1-smoothstep(.22,1.52,abs(p.y-3.54));
                        half3 lightHue=lerp(half3(1,.015,.32),half3(.012,.43,1),step(0,p.x));
                        c+=lightHue*reflected*(.013h+.17h*rim*rim)*(1-.68h*abs(n.y));
                    }
                    if(_Detail>1.5)c+=half3(.002,.005,.012)*saturate(raw.r*1.38)*facing;
                }
                half haze=smoothstep(38,106,range);
                return half4(lerp(c,half3(.017,.025,.089),haze),1);
            }
            ENDHLSL
        }
    }
}
