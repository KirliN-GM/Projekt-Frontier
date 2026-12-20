Shader "Frontier/Regent"
{
    Properties
    {
        [NoScaleOffset] _Wear("Armour", 2D) = "white" {}
        _RegentAction ("Lift, slam, volley, rush", Vector)=(0,0,0,0)
        _RegentStride ("Stride", Vector)=(0,0,0,0)
        _RegentSignal ("Charge, impact, collapse, damage phase", Vector)=(0,0,0,0)
        _RegentMotion ("Clock, strike, breath, sway", Vector)=(0,0,0,1)
        _RegentExposure ("Uncovered core", Float)=0
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../Fallen.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"

            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            CBUFFER_START(UnityPerMaterial)
                float4 _RegentSignal;
                float4 _RegentMotion;
                float4 _RegentAction;
                float4 _RegentStride;
                float _RegentExposure;
            CBUFFER_END

            struct Attributes
            {
                float4 position:POSITION;
                float3 normal:NORMAL;
                float2 joint:TEXCOORD0;
                half4 tint:COLOR;
            };

            struct Varyings
            {
                float4 pos:SV_POSITION;
                half3 normal:TEXCOORD0;
                half3 view:TEXCOORD1;
                float3 rest:TEXCOORD2;
                half4 tint:COLOR;
                half2 wave:TEXCOORD3;
            };

            float2 rotatePair(float2 v,float angle)
            {
                float sn,cs;
                sincos(angle,sn,cs);
                return float2(v.x*cs-v.y*sn,v.x*sn+v.y*cs);
            }

            Varyings Vert(Attributes input)
            {
                Varyings o;
                float t=_RegentMotion.x;
                float strike=_RegentMotion.y;
                float breath=_RegentMotion.z;

                float charge=_RegentSignal.x;
                float hit=_RegentSignal.y;
                float dead=_RegentSignal.z;
                float rage=_RegentSignal.w;
                float lift=_RegentAction.x, slam=_RegentAction.y;
                float volley=_RegentAction.z, rush=_RegentAction.w;
                float steps=_RegentStride.x, gait=_RegentStride.y;
                float sway=cos(t*2.1);
                float pace=sin(steps);
                float group=abs(input.joint.x);
                float s=sign(input.joint.x);
                float3 p=input.position.xyz;
                float3 n=input.normal;
                float lockToBody=1.0;
                float travel=max(smoothstep(.04,.76,charge),max(slam,max(volley,rush)));

                if (group==1 || group==7)
                {
                    if(group==7) {
                        float3 elbow=float3(s*1.95,.91,.41);
                        float bend=-.23*lift-.29*volley+.068*slam-.13*rush+.061*s*pace*gait+.07*sway;
                        p.yz=elbow.yz+rotatePair(p.yz-elbow.yz,bend);
                        n.yz=rotatePair(n.yz,bend);
                        float grip=s*(.157*volley+.081*lift-.12*rush);
                        p.xz=elbow.xz+rotatePair(p.xz-elbow.xz,grip);
                        n.xz=rotatePair(n.xz,grip);
                    }
                    // Separate the upper arms first, then swing from the shoulder.
                    // In a rush, the talons reach wide past the shoulder plates.
                    float wide=s*(.028*breath + .055*rage + .37*lift + .56*rush-.06*slam)
                        + .039*sway+.066*pace*gait;
                    float sweep=-1.52*lift+.058*slam-.33*volley-.48*rush
                        +(.042*s*breath + .125*s*pace*gait)*(1-slam) + strike*volley*.31;
                    float twist=s*(.68*volley-.26*rush+.045*sway+.105*slam);
                    float3 pivot=float3(s*1.14,1.43,-.17);
                    p-=pivot;
                    p.xy=rotatePair(p.xy,wide);
                    n.xy=rotatePair(n.xy,wide);
                    p.yz=rotatePair(p.yz,sweep);
                    n.yz=rotatePair(n.yz,sweep);
                    p.xz=rotatePair(p.xz,twist);
                    n.xz=rotatePair(n.xz,twist);
                    p+=pivot;
                }
                else if (group==2)
                {
                    float2 hinge=float2(s*.52,1.68);
                    float bite=s*(.13+.078*breath+.45*travel+.28*rush+.27*lift-.1*strike+.085*rage);
                    p.xy=hinge+rotatePair(p.xy-hinge,bite);
                    n.xy=rotatePair(n.xy,bite);
                }
                else if (group==3)
                {
                    float u=input.joint.y;
                    float phase=t*3.1-u*6+s*1.41;
                    float amp=u*u*(.25+.14*rage+.22*travel+.35*rush);
                    p.xz+=float2(s,1)*amp*sin(float2(phase,phase+.8)+p.y*1.4);
                    p.y+=amp*cos(phase+p.y*1.9);
                    p.z-=u*rush*.83;
                }
                else if (group==4 || group==12)
                {
                    float angle=group==4?_RegentMotion.w:-_RegentMotion.w;
                    p.xy=float2(0,.3)+rotatePair(p.xy-float2(0,.3),angle);
                    n.xy=rotatePair(n.xy,angle);
                    p.z+=volley*.11+_RegentExposure*.18;
                }
                else if (group==15)
                {
                    float2 pivot=float2(.69*s,.925);
                    float opening=s*(1.16*_RegentExposure+.34*volley+.081*breath);
                    p.xy=pivot+rotatePair(p.xy-pivot,opening);
                    n.xy=rotatePair(n.xy,opening);
                }
                else if (group==5 || group==6)
                {
                    float side=s*(group==5?1:-1);
                    float footWeight=1-smoothstep(-.8,.22,p.y);
                    float kneeWeight=smoothstep(-.69,.06,p.y);
                    float toePhase=side*pace;
                    float carry=max(0.0,cos(steps)*side);
                    float2 dir=_RegentStride.zw;
                    float brace=travel*.12+.1*slam;
                    p.xz+=footWeight*(dir*toePhase*gait*.455+float2(s,side*s*.58)*brace);
                    p.y+=footWeight*gait*carry*carry*.35;
                    p.x+=kneeWeight*(.055*side*breath+s*gait*.16*carry);
                    p.z+=kneeWeight*(.084*side*sway+toePhase*.17*gait);
                    lockToBody=kneeWeight;
                }
                else if (group>=8 && group<=11)
                {
                    float3 pivot=float3(.74*s,1.54,-.79);
                    float blade=group-8;
                    float openBlades=saturate(travel*.79+rage+.47*lift+.55*rush);
                    float fold=s*((.53-.096*blade)*(1-openBlades)-openBlades*.107
                        +.038*sin(t*2+s+blade*.66));
                    float fan=(1-openBlades)*(-.34+.084*blade)+.14*openBlades;
                    p-=pivot;
                    p.xy=rotatePair(p.xy,fold); n.xy=rotatePair(n.xy,fold);
                    p.yz=rotatePair(p.yz,fan); n.yz=rotatePair(n.yz,fan);
                    p+=pivot;
                    p.x+=s*.26*rage;
                }
                else if (group==13 || group==14)
                {
                    // The lens recedes inside the heart when it is inactive.
                    float energy=max(volley*smoothstep(.04,.97,charge),_RegentExposure*.86);
                    float3 pivot=float3(0,.39,1.35);
                    p-=pivot;
                    p*=.001+energy*(.95+.043*sin(t*28));
                    float turn=(group==13?-1:1)*t*5.7;
                    p.xy=rotatePair(p.xy,turn); n.xy=rotatePair(n.xy,turn);
                    p+=pivot;
                    p.z-=(1-energy)*.78;
                }

                float tilt=lockToBody*(.384*rush + .149*slam - .154*lift -.08*hit-.118*strike*volley-.137*_RegentExposure);
                p.yz=rotatePair(p.yz,tilt);
                n.yz=rotatePair(n.yz,tilt);
                p+=lockToBody*float3(.032*sway+pace*gait*.139,
                    .054*breath+.154*lift-.139*slam-.104*rush-.076*gait*cos(steps*2)+.087*volley,
                    .16*slam-.156*hit-.118*lift-.42*strike*volley);
                p.y=max(-.99,p.y);
                // Fold the shell to the deck as its power dies.
                p.y=lerp(p.y,-.988+.245*(p.y+1),dead);
                p.xz*=1-.115*dead;
                float3 world=TransformObjectToWorld(p);
                o.pos=TransformWorldToHClip(world);
                o.view=GetWorldSpaceViewDir(world);
                o.normal=TransformObjectToWorldNormal(n);
                o.rest=input.position.xyz;
                o.tint=input.tint;
                o.wave=half2(.5+.5*sin(t*(4+rage*2)+dot(input.position.xyz,float3(1,2.5,1.7))),
                             .5+.5*sin(t*16));
                return o;
            }

            half4 Frag(Varyings i):SV_Target
            {
                float3 p=i.rest;
                half charge=_RegentSignal.x;
                half hit=_RegentSignal.y;
                half dead=_RegentSignal.z;
                half rage=_RegentSignal.w;
                half3 n=normalize(i.normal);
                half3 v=normalize(i.view);
                half3 key=half3(-.442,.70,.556);
                half edge=1-saturate(dot(n,v));
                half3 pigment=i.tint.rgb*i.tint.rgb;
                half mask=i.tint.a;
                half3 fallen=fallenFinish(i.tint.rgb,n,v,step(.55h,mask));
                UNITY_BRANCH if (dead>=1) return half4(fallen,1);
                float2 iris=p.xy-float2(0,.3);
                float r=length(iris);
                half hearth=saturate(1.0-r*.96)*saturate((p.z-.2)*1.8);
                half warmth=charge*(.74+.26*i.wave.y);
                half3 rgb;
                half3 hot=lerp(half3(1,.142,.017),half3(.98,.005,.126),rage);
                if(mask>.55h)
                {
                    half3 incandescent=lerp(pigment,hot,saturate(.17h+.31h*rage));
                    rgb=incandescent*(1.06+.49*i.wave.x);
                    rgb=lerp(rgb,half3(2.42,.79,.18),warmth*warmth);
                    if(p.z>.925 && r<.52)
                    {
                        float2 dir=iris/max(.009,r);
                        float ripple=abs(frac(8*r-.6*_RegentMotion.x)-.5);
                        float streak=abs(frac(17*dir.x+9*dir.y+4*r+_RegentMotion.x)-.5);
                        float fade=saturate(1-26*fwidth(r));
                        rgb*=.86+fade*(.43-streak*.85+.72*ripple);
                        rgb+=hot*(1.12-.96*saturate(r*3.0))*(.5+i.wave.x);
                        rgb+=half3(.88,.81,.56)*smoothstep(.0,.8,warmth);
                        if(_RegentAction.z>.3 && p.z>1.17)
                            rgb=lerp(rgb,half3(1,.28,.044)*(.92h+i.wave.x)+
                                half3(.6,.81,1.35)*(.44h+edge*edge),_RegentAction.z);
                    }
                    if(p.z>1 && p.y>1.55 && abs(p.x)<.65)
                        rgb+=half3(1.54,.56,.14);
                    rgb=lerp(rgb,half3(.16,1.51,1.13)*(.86+.57*i.wave.x),
                        _RegentExposure*saturate(1.75*hearth));
                }
                else
                {
                    // Etched lines projected in rest space stay attached to moving
                    // plates without a tangent stream or another material pass.
                    float2 uv=float2(p.x+.49*p.z,p.y+.74*p.z);
                    half3 panel=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.63).rgb;
                    half3 wear=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*2.56).rgb;
                    half chitin=step(.3h,mask);
                    half gilt=step(.1h,mask)*(1-chitin);
                    half diffuse=saturate(dot(n,key));
                    half light=saturate(.49h+n.y*.38h);
                    half3 ambient=lerp(half3(.11,.103,.188),half3(.55,.672,.88),light);
                    half grime=smoothstep(.52,.81,panel.g*.62+wear.g*.38);
                    half hull=saturate(panel.r*1.17+wear.r*.146);
                    pigment=lerp(pigment,half3(.054,.042,.038),grime*.72);
                    rgb=pigment*(ambient+half3(.98,.87,.7)*diffuse)*hull;
                    half3 reflection=reflect(-v,n);
                    half high=exp2(-26*abs(reflection.y-.42h));
                    half low=exp2(-17*abs(reflection.y+.34h));
                    half3 glint=lerp(half3(.34,.55,.88),half3(.92,.56,.27),gilt);
                    half gloss=saturate((.27+.94*wear.b)*hull*(1-grime*.76));
                    half spec=pow(saturate(dot(n,normalize(v+key))),52);
                    half rim=edge*edge*edge;
                    rgb+=glint*gloss*(high*.24h+low*.079h+.98*spec+rim*.245);
                    if(chitin>.5h)
                    {
                        float grain=dot(p,float3(19,38,7))+n.z*3;
                        half scale=saturate(1-fwidth(grain)*.34);
                        half ridge=abs(frac(grain*.193)-.5);
                        half3 nacre=lerp(half3(.31,.038,.13),half3(.025,.31,.49),
                            saturate(.26+edge*.7+n.x*.2+n.y*.21));
                        rgb=rgb*(1-.38*ridge*scale)+nacre*(.035+.31*rim+.26*high)*gloss;
                    }
                    half heat=saturate(hearth*hearth*.67+rage*.035+warmth*(.114+.44*edge+.41*hearth));
                    rgb+=hot*heat;
                    rgb*=.37+.63*saturate((p.y+1)*1.93);
                    rgb+=half3(.04,.18,.31)*rim*saturate(.22+n.y);
                }
                rgb+=half3(1.3,.51,.22)*hit*(.22+edge*.52+hearth*.49);
                return half4(lerp(rgb,fallen,dead),1);
            }
            ENDHLSL
        }
    }
}
