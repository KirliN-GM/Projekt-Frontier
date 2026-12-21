Shader "Frontier/Eden Surface"
{
    Properties
    {
        [NoScaleOffset] _Field("Mineral field",2D)="gray"{}
        [NoScaleOffset] _Wear("Alloy finish",2D)="gray"{}
        [NoScaleOffset] _Shade("Canopy shadow",2D)="black"{}
        _Restore("Habitat",Float)=0
    }
    SubShader
    {
        Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
        Cull Off
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../FootContact.hlsl"

            TEXTURE2D(_Field); SAMPLER(sampler_Field);
            TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
            TEXTURE2D(_Shade); SAMPLER(sampler_Shade);
            CBUFFER_START(UnityPerMaterial)
                float _Restore;
            CBUFFER_END
            #include "../CoverFade.hlsl"

            struct V
            {
                float4 vertex : POSITION;
                float3 n : NORMAL;
                half4 paint : COLOR;
                float2 uv : TEXCOORD0;
            };
            struct F
            {
                float4 vertex : SV_POSITION;
                float3 world : TEXCOORD0;
                half3 normal : TEXCOORD1;
                float2 uv : TEXCOORD2;
                half4 paint : COLOR;
            };
            F Vert(V v)
            {
                F o;
                float a=v.paint.a;
                float3 p=TransformObjectToWorld(v.vertex.xyz);
                UNITY_BRANCH if(a>.47 && a<.67)
                {
                    float wind=.69*sin(.33*p.x+1.6*_Time.y+.43*p.z)+.31*sin(.91*p.z+2.7*_Time.y);
                    float bend=wind*(a<.55?.095:.165)*saturate(p.y*.59);
                    p+=float3(bend,.21*bend,.43*bend);
                }
                else if(a>.29 && a<.34)
                {
                    float t=_Time.y+p.x*.8+p.z;
                    p+=float3(sin(t),sin(t*1.73+.63),cos(t*1.4))*.284;
                }
                o.world=p;
                o.vertex=TransformWorldToHClip(p);
                o.normal=TransformObjectToWorldNormal(v.n);
                o.paint=half4(v.paint.rgb*v.paint.rgb,a);
                o.uv=v.uv;
                return o;
            }

            // Walking lanes: concrete rain pavers, dark seams, moss under the
            // canopy, wet pools and faded floor paint. UV.x follows the bend.
            half3 Paving(F i,half3 view)
            {
                float2 p=i.world.xz-float2(0,600);
                float l=abs(i.uv.x);
                half side=smoothstep(.42,1,l/i.uv.y);
                half4 large=SAMPLE_TEXTURE2D(_Field,sampler_Field,p*.0179);
                half4 grain=SAMPLE_TEXTURE2D(_Field,sampler_Field,p*.118+large.b*.13);
                half3 fine=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,p*.25).rgb;
                float2 cell=p*float2(.45,.628);
                cell.x+=.5*floor(frac(cell.y*.5)*2);
                float2 joint=abs(frac(cell)-.5);
                float gap=.5-max(joint.x,joint.y);
                half seams=smoothstep(.003,.018,gap);
                half bevel=smoothstep(.01,.04,gap)*(1-smoothstep(.04,.055,gap));
                half3 base=lerp(half3(.24,.27,.25),half3(.47,.425,.322),large.g);
                half detail=saturate(fine.r*.85+.15+grain.g*.2);
                base*=detail*(.86+.44*(grain.g-.51)+.38*(fine.g-.5)+.47*(grain.a-.5));
                base*=lerp(.35,1,seams);
                base+=bevel*.047;
                half stripe=(1-smoothstep(.048,.089,abs(l-3.68)))*smoothstep(.41,.69,fine.r);
                half ticks=(1-smoothstep(.066,.12,abs(l-3.93)))*step(.82,frac(p.y*.48));
                half lane=1-smoothstep(241,246,p.y);
                base=lerp(base,half3(.81,.645,.29)*detail,lane*saturate(stripe+ticks));
                half humidity=.48*large.b+.32*grain.b+.2*fine.g+.32*side+.069*(1-seams);
                half moss=smoothstep(.581,.73,humidity);
                half3 growth=lerp(half3(.035,.076,.027),half3(.23,.39,.066),saturate((grain.a-.17)*1.8));
                base=lerp(base,growth*detail,moss);
                half water=smoothstep(.56,.663,large.g*.59+grain.b*.23+fine.r*.18)*(1-moss);
                half reflected=pow(saturate(1-view.y),4);
                half glitter=pow(saturate(dot(view,normalize(half3(.56,.82,-.4)))),23);
                base=lerp(base,base*.57+reflected*half3(.062,.19,.225)+glitter*.77,water);

                float2 castUV=float2(p.x/80+.5,(p.y+30)/400);
                half shade=SAMPLE_TEXTURE2D(_Shade,sampler_Shade,castUV).r;
                float2 canopy=float2(.43*p.x+.90*p.y,.43*p.y-.90*p.x)*.052;
                half speck=SAMPLE_TEXTURE2D(_Field,sampler_Field,canopy+float2(.01*sin(.61*_Time.y),0)).b;
                shade=max(shade,smoothstep(.49,.65,speck*.61+large.b*.39)*(.32+.45*side));
                // Side shadows from the player's suit and feet stay separate
                // from the environmental texture during rolls and jumps.
                float2 toPlayer=i.world.xz-_FrontierDeckMarker.xy;
                float r2=dot(toPlayer,toPlayer);
                UNITY_BRANCH if (r2<13)
                {
                    float2 beam=float2(.68,-.488);
                    float h=max(.9,_FrontierDeckMarker.w);
                    float2 delta=toPlayer-beam*h;
                    float2 perp=float2(-beam.y,beam.x);
                    float2 e=float2(dot(delta,beam)*1.39,dot(delta,perp)*2.65);
                    float2 head=delta-beam*.78;
                    half body=1-smoothstep(.49,1,dot(e,e));
                    half helmet=1-smoothstep(.026,.081,dot(head,head));
                    shade=max(shade,max(body,helmet)*.83*_FrontierFootL.w);
                    base*=scoutContact(i.world,sqrt(r2));
                }
                half3 color=lerp(base*half3(1.11,1.05,.88),base*half3(.216,.34,.438)+half3(.008,.015,.013),shade);
                float ring=abs(sqrt(r2)-.73);
                half marker=_FrontierDeckMarker.z;
                color*=1-.64*marker*(1-smoothstep(.04,.081,ring));
                color+=half3(.04,.93,.8)*marker*(1-smoothstep(.014,.044,ring));
                return color;
            }

            half4 Frag(F i):SV_Target
            {
                float3 p=i.world;
                FrontierCoverFade(p,i.vertex.xy,1.0);
                float3 ray=GetCameraPositionWS()-p;
                float dist=length(ray);
                half3 v=ray/max(dist,.001);
                half a=i.paint.a;
                half3 c=i.paint.rgb;
                // The roofs are deliberately absent in the tactical camera,
                // leaving the whole combat width visible along every bend.
                if(_FrontierDeckMarker.z>.5 && GetCameraPositionWS().y>11 && p.y>3.76 && abs(p.x-_FrontierDeckMarker.x)<11.5)
                    clip(-1);
                UNITY_BRANCH if(a<.03)
                {
                    c=Paving(i,v);
                }
                else if(a<.35)
                {
                    if(a<.09)
                        c*=1.24+.44*sin(p.z*.49-_Time.y*2)+abs(_Restore);
                    else if(a<.16)
                    {
                        half pulse=pow(saturate(.5+.5*cos(p.y*.59-_Time.y*3.1+p.z*.078)),4);
                        c*=1.12+pulse*1.76;
                        c+=half3(.27,.073,.018)*pulse;
                    }
                    else if(a<.28)
                    {
                        half on=a<.22?saturate(_Restore):saturate(-_Restore);
                        c*=.064+2.91*on;
                    }
                    else
                        c*=1.61+.82*sin(_Time.y*4+p.x*3);
                }
                else if(a<.42)
                {
                    float2 flow=float2(p.z*.31,p.y*.064+_Time.y*.29);
                    half falling=SAMPLE_TEXTURE2D(_Field,sampler_Field,flow).a;
                    c*=.54+falling*.93;
                    c+=.35*(1-smoothstep(.99,1.53,p.y));
                }
                else
                {
                    half3 n=normalize(i.normal);
                    n=dot(v,n)<0?-n:n;
                    const half3 sun=half3(-.523,.766,.374);
                    half light=saturate(dot(n,sun));
                    half rim=pow(saturate(1-dot(n,v)),3);
                    half up=saturate(n.y);
                    float2 uv=(abs(n.y)>.68)?p.xz:float2(abs(n.z)>abs(n.x)?p.x:p.z,p.y);
                    half3 rough=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,uv*.19).rgb;
                    half3 field=SAMPLE_TEXTURE2D(_Field,sampler_Field,uv*.066).rgb;
                    half3 direct=half3(1.06,.99,.73)*light;
                    half3 ambient=half3(.28,.39,.46)+half3(.11,.14,.13)*up;
                    half ao=saturate(.44+.54*p.y);
                    half gloss=pow(saturate(dot(n,normalize(sun+v))),23);
                    if(a<.56)
                    {
                        // Thin leaflets transmit some sun on the underside.
                        half transmission=saturate(-dot(n,sun));
                        c*=ambient+direct+half3(.47,.52,.17)*transmission;
                        c*=.79+.41*i.uv.y+.17*rough.r;
                        c+=half3(.08,.14,.04)*rim+.086*gloss;
                    }
                    else if(a<.67)
                    {
                        half mottling=saturate(rough.g*.97+field.b-.47);
                        c*=(.55+.83*mottling)*(ambient+direct);
                        c+=half3(.075,.118,.024)*smoothstep(.71,.93,mottling)*up;
                        c+=half3(.032,.067,.039)*rim;
                    }
                    else if(a<.78)
                    {
                        half grain=SAMPLE_TEXTURE2D(_Field,sampler_Field,uv*float2(.47,.071)).b;
                        c*=.38+grain*.93+.37*field.b;
                        c=lerp(c,half3(.051,.125,.032),smoothstep(.48,.81,field.b+.24*up));
                        c*=ambient+direct;
                    }
                    else if(a<.89)
                    {
                        float3 reflected=reflect(-v,n);
                        half sky=smoothstep(-.17,.71,reflected.y+field.r*.17);
                        c=c*(.37+.69*sky)+half3(.14,.28,.291)*rim+.41*gloss;
                        c+=half3(.061,.144,.123)*sky;
                    }
                    else
                    {
                        half erosion=smoothstep(.55,.74,.58*rough.g+.42*field.b+.094*(1-ao));
                        c=lerp(c,half3(.084,.112,.028),.83*erosion);
                        c*=(.46+.76*rough.r)*(ambient+direct);
                        c+=half3(.08,.10,.093)*rim+gloss*(.083+rough.b*.24);
                    }
                    c*=ao;
                }
                // Golden rim around the heart, deep blue-green aerial perspective.
                float3 offset=(p-float3(0,12,924))*float3(.091,.088,.071);
                half localGlow=saturate(1-dot(offset,offset));
                c+=half3(.58,.19,.026)*localGlow*localGlow*(.72+.24*sin(_Time.y*3));
                half haze=smoothstep(16,153,dist);
                half3 mist=lerp(half3(.167,.419,.415),half3(.726,.92,.801),smoothstep(54,162,dist));
                return half4(lerp(max(c,0),mist,haze),1);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
