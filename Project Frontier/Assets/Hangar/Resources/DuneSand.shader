Shader "Frontier/DuneSand"
{
    Properties
    {
        _Field ("Ripples, crust, deposits, gravel", 2D) = "gray" {}
        _Tread ("Rover tracks", 2D) = "gray" {}
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" "Queue"="Geometry" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma target 3.0
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "../FootContact.hlsl"

            TEXTURE2D(_Field); SAMPLER(sampler_Field);
            TEXTURE2D(_Tread); SAMPLER(sampler_Tread);
            TEXTURE2D(_DuneShadow); SAMPLER(sampler_DuneShadow);
            float4 _FrontierDeckMarker;

            struct V
            {
                float4 vertex : POSITION;
                half3 normal : NORMAL;
                float2 road : TEXCOORD0;
                float2 spur : TEXCOORD1;
                half4 zones : COLOR;
            };
            struct F
            {
                float4 vertex : SV_POSITION;
                float3 world : TEXCOORD0;
                float4 paths : TEXCOORD1;
                half3 zone : TEXCOORD2;
            };

            F vert(V a)
            {
                F o;
                o.world = TransformObjectToWorld(a.vertex.xyz);
                o.vertex = TransformWorldToHClip(o.world);
                o.paths = float4(a.road, a.spur);
                half slope = saturate(dot(a.normal, half3(-.523,.766,.374)));
                o.zone = half3(a.zones.rg, .39h + .796h * slope);
                return o;
            }

            // Project the head, torso and moving ankles onto the sand. The
            // projection stays attached to the feet and softens in mid-air.
            half joinShadow(float2 p, float2 a, float2 b, float width, float feather)
            {
                float2 axis = b-a;
                float2 d = p-a-axis*saturate(dot(p-a,axis)/max(.001,dot(axis,axis)));
                return 1-smoothstep(width-feather,width+feather,length(d));
            }

            half suitShadow(float2 position, float2 player, float floorHeight)
            {
                float2 light = float2(.683,-.488);
                float y = max(.9,_FrontierDeckMarker.w-floorHeight);
                float2 core = player + light*y;
                float2 head = core + light*.84;
                float blur = .074 + max(0,y-1)*.056;
                half trunk = joinShadow(position,core-light*.19,core+light*.43,.298,blur);
                half skull = joinShadow(position,head,head-light*.13,.174,blur);
                float2 l = _FrontierFootL.xz + light*(_FrontierFootL.y-floorHeight);
                float2 r = _FrontierFootR.xz + light*(_FrontierFootR.y-floorHeight);
                half left = joinShadow(position,l,core,.124,blur*.8);
                half right = joinShadow(position,r,core,.124,blur*.8);
                return max(max(left,right),max(trunk,skull))*_FrontierFootL.w;
            }

            half4 frag(F i) : SV_Target
            {
                // Three readings of one linear field at unrelated scales.
                // All high-frequency erosion, grain and relief are prefiltered
                // in the mip chain. No procedural noise loops on the device.
                float2 p = i.world.xz - float2(0,600);
                half4 strata = SAMPLE_TEXTURE2D(_Field, sampler_Field, float2(p.x*.8-p.y*.6,p.x*.6+p.y*.8)/72.0);
                half4 sand = SAMPLE_TEXTURE2D(_Field, sampler_Field, p/9.50 + (strata.b-.5h)*.12h);
                half4 fine = SAMPLE_TEXTURE2D(_Field, sampler_Field, p/2.64);
                half shoulder = smoothstep(.49h,1.08h,abs(i.paths.y));
                half route = 1-smoothstep(1.38h,4.2h,abs(i.paths.x)+(strata.b-.5h)*3+(sand.b-.5h)*1.5h);

                // Wind restores the drifts across the road in irregular swaths.
                half eroded = smoothstep(.18h,.57h,strata.b*.62h+sand.b*.38h);
                half3 drive = SAMPLE_TEXTURE2D(_Tread,sampler_Tread,float2(i.paths.x/6.60+.5,p.y/13.2)).rgb;
                half3 turn = SAMPLE_TEXTURE2D(_Tread,sampler_Tread,float2(i.paths.z/6.60+.5,p.y/13.2+.22)).rgb;
                half3 tracks = lerp(drive,turn,max(0.0h,i.paths.w*turn.g));
                half rut = saturate(drive.g + turn.g*i.paths.w) * i.zone.g;
                half impression = ((drive.r-.5h) + (turn.r-.5h)*i.paths.w) * i.zone.g;
                half wear = lerp(.24h,1.0h,eroded);
                half gravel = smoothstep(.31h,.67h,sand.b*.48h+strata.b*.52h+.23h*shoulder);
                half clay = smoothstep(.38h,.83h,strata.b*.7h+sand.b*.3h+.24h*i.zone.r-.16h*route);
                half oxide = saturate(.10h + .70h*i.zone.r + .36h*shoulder
                    + (strata.b-.5h)*1.02h + (sand.b-.5h)*.29h - route*.30h + clay*.16h);
                half3 color = lerp(half3(.808,.535,.266),half3(.572,.194,.069),oxide);
                color *= lerp(1,half3(.79,.745,.717),clay);
                color *= lerp(1.0h,.76h,shoulder);

                // Wind ripples give way to fractured clay on the valley floor.
                half patternValue = (sand.r-.5h)*1.07h*(1.0h-.78h*clay)*(1.0h-.84h*rut);
                patternValue += (sand.g-.53h) * clay*1.6h;
                patternValue += (sand.a-.53h)*(.58h+gravel*1.04h);
                patternValue += (fine.a-.53h)*.52h+(fine.b-.5h)*.1h;
                patternValue += (strata.r-.50h)*.33h + (strata.b-.5h)*.24h + (sand.b-.5h)*.24h;
                patternValue += (impression*1.45h + (tracks.b-.5h)*rut*.91h)*wear;
                color *= max(.075h,1.0h+patternValue)*i.zone.b;

                half shade = SAMPLE_TEXTURE2D(_DuneShadow,sampler_DuneShadow,
                    float2(p.x/80+.5,(p.y+24)/320)).r;
                float2 toPlayer = i.world.xz-_FrontierDeckMarker.xy;
                float r2 = dot(toPlayer,toPlayer);
                UNITY_BRANCH if (r2 < 16)
                {
                    shade = max(shade,suitShadow(i.world.xz,_FrontierDeckMarker.xy,i.world.y)*.86h);
                    color *= scoutContact(i.world,sqrt(r2));
                }
                half3 occluded = color*half3(.22,.24,.31) + half3(.012,.012,.022);
                color = lerp(color,occluded,shade);

                float ring = abs(sqrt(r2)-.73);
                half marker = _FrontierDeckMarker.z;
                color *= 1-.64h*marker*(1-smoothstep(.04,.081,ring));
                color += half3(.04,.93,.8)*marker*(1-smoothstep(.014,.044,ring));
                float dist = distance(i.world,GetCameraPositionWS());
                half haze = smoothstep(25.0,204.0,dist);
                color = lerp(color,half3(1,.731,.456),haze);
                return half4(color,1);
            }
            ENDHLSL
        }
    }
}
