Shader "Frontier/Colony bioalloys"
{
    Properties
    {
        [PerRendererData] _BeastPulse ("Warning, damage, fall, phase",Vector)=(0,0,0,0)
        [PerRendererData] _ColonyCycle ("Clock, impact, planet, open",Vector)=(0,0,3,0)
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

            CBUFFER_START(UnityPerMaterial)
                float4 _BeastPulse;
                float4 _ColonyCycle;
            CBUFFER_END

            struct Input
            {
                float3 pos:POSITION;
                float3 normal:NORMAL;
                float3 rest:TEXCOORD0;
                half4 paint:COLOR;
            };
            struct Data
            {
                float4 pos:SV_POSITION;
                half3 normal:TEXCOORD0;
                half3 view:TEXCOORD1;
                float3 rest:TEXCOORD2;
                half4 mist:TEXCOORD3;
                half4 rhythm:TEXCOORD4;
                half4 paint:COLOR;
            };

            Data Vert(Input v)
            {
                Data o;
                if(_BeastPulse.z>0)v.pos.y=max(v.pos.y,-.988);
                float3 world=TransformObjectToWorld(v.pos);
                o.pos=TransformWorldToHClip(world);
                o.normal=TransformObjectToWorldNormal(v.normal);
                float3 ray=GetWorldSpaceViewDir(world);
                float d=length(ray);
                o.view=ray/max(.001,d);
                o.paint=v.paint;
                o.rest=v.rest;
                float map=_ColonyCycle.z;
                float wave=.5+.5*sin(dot(v.rest,float3(6,5,-4))-_ColonyCycle.x*5);
                float caustics=sin(world.z*5+world.y*7+_Time.y*2.7)+sin(world.x*3-world.z*4-_Time.y*1.35);
                o.rhythm=half4(wave,saturate(world.y*1.53),saturate((caustics-1.11)*1.12),saturate(1-d/14));
                if(map<3.5)
                {
                    o.mist=half4(.067,.232,.283,smoothstep(7,119,d));
                }
                else if(map<4.5)
                {
                    o.mist=half4(.672,.354,.342,1-exp2(-.0058*max(0,d-16)));
                }
                else
                {
                    half3 air=lerp(half3(.167,.419,.415),half3(.726,.92,.801),smoothstep(54,162,d));
                    o.mist=half4(air,smoothstep(16,153,d));
                }
                return o;
            }

            // One procedural bind-space pattern. It travels with each limb
            // and fades out beyond touching distance to avoid pixel shimmer.
            half grain(float3 p)
            {
                float3 v=frac(floor(p)*float3(.1031,.103,.0973));
                v+=dot(v,v.zxy+31.71);
                return frac((v.x+v.z)*v.y);
            }
            half4 Frag(Data i):SV_Target
            {
                half warn=_BeastPulse.x, hurt=_BeastPulse.y, fall=_BeastPulse.z, phase=_BeastPulse.w;
                half wet=1-step(3.5h,_ColonyCycle.z);
                half forest=step(4.5h,_ColonyCycle.z);
                half storm=1-wet-forest;
                half open=_ColonyCycle.w;
                half3 n=normalize(i.normal);
                half3 v=normalize(i.view);
                half3 corpse=fallenFinish(i.paint.rgb,n,v,step(.8h,i.paint.a));
                UNITY_BRANCH if(fall>=1)return half4(lerp(corpse,i.mist.rgb,i.mist.a),1);
                half3 lightDir=half3(-.479,.708,.518)*wet+half3(-.523,.766,.374)*forest+half3(-.46,.21,.863)*storm;
                half3 sky=half3(.21,.57,.72)*wet+half3(.64,.74,.66)*forest+half3(.62,.49,.79)*storm;
                half3 key=half3(.97,1.08,1.09)*wet+half3(1.09,1,.75)*forest+half3(1.74,.81,.41)*storm;
                half3 tone=i.paint.rgb*i.paint.rgb;
                half3 rgb;
                half facing=saturate(dot(v,n));
                half rim=(1-facing)*(1-facing);
                if(i.paint.a>.8h)
                {
                    half3 pulse=lerp(tone,half3(1,.046,.006),saturate(1.42h*warn));
                    pulse=lerp(pulse,half3(.25,1,.76),open);
                    rgb=pulse*(1.34h+.62h*i.rhythm.x+warn*2.4h+_ColonyCycle.y+phase*.6h+open*.82h);
                    rgb+=half3(.39,.21,.07)*facing*facing*(.33h+warn+open);
                }
                else
                {
                    half metal=step(.16h,i.paint.a)*step(i.paint.a,.36h);
                    half organic=step(.4h,i.paint.a);
                    half resolve=i.rhythm.w*saturate(1-dot(fwidth(i.rest),float3(8,8,8)));
                    half freckle=grain(i.rest*float3(73,134,85));
                    tone*=1+resolve*((freckle-.5h)*.156h-.196h*step(.91h,freckle));
                    half contact=.41h+.59h*i.rhythm.y;
                    half direct=saturate(dot(n,lightDir));
                    half3 ambient=lerp(half3(.34,.253,.34),sky,saturate(n.y*.64h+.52h));
                    half spec=saturate(dot(n,normalize(lightDir+v)));
                    half lobe=spec*spec;
                    lobe*=lobe;lobe*=lobe;lobe*=lobe;
                    half shine=lobe*(.054h+lobe*(.28h*organic+.47h*metal));
                    rgb=tone*(ambient*contact+key*direct);
                    rgb+=shine*key+rim*sky*(.134h+.276h*organic+.122h*metal)*contact;
                    rgb+=wet*i.rhythm.z*half3(.018,.137,.16)*(.21h+direct);
                    rgb+=half3(.62,.046,.011)*phase*(.22h*rim+.063h*i.rhythm.x);
                    rgb+=half3(1,.079,.009)*warn*(.083h+.641h*rim+.112h*i.rhythm.x);
                    rgb+=half3(.059,.72,.54)*open*(.41h*rim+.068h*i.rhythm.x);
                }
                rgb=lerp(rgb,half3(1.53,.61,.27),hurt*hurt*.71h);
                rgb=lerp(rgb,corpse,fall);
                return half4(lerp(rgb,i.mist.rgb,i.mist.a),1);
            }
            ENDHLSL
        }
    }
}
