Shader "Frontier/Helix Equatorial Sky"
{
    Properties
    {
        _Dust ("Cloud density, curl, stars, storm bands",2D)="black"{}
        _Level ("Sky detail",Float)=1
    }
    SubShader
    {
        Tags { "Queue"="Background" "RenderType"="Background" "PreviewType"="Skybox" "RenderPipeline"="UniversalPipeline" }
        Cull Off ZWrite Off
        Pass
        {
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            TEXTURE2D(_Dust);SAMPLER(sampler_Dust);
            CBUFFER_START(UnityPerMaterial)
                float _Level;
            CBUFFER_END
            struct F {float4 pos:SV_POSITION; float3 ray:TEXCOORD0;};
            F Vert(float3 p:POSITION)
            {
                F i;i.pos=TransformObjectToHClip(p);i.ray=p;return i;
            }
            float4 Dust(float2 uv){return SAMPLE_TEXTURE2D_LOD(_Dust,sampler_Dust,uv,0);}
            half4 Frag(F i):SV_Target
            {
                // All directions are in the celestial frame. Neither walking
                // along the gantry nor changing aim can drag the stars with it.
                float3 d=normalize(i.ray);
                float2 polar=float2(atan2(d.x,d.z+.00001)*.15915494,asin(clamp(d.y,-1,1))*.31830989)+.5;
                float4 haze=Dust(polar);
                float4 detail=Dust(polar*3.0+float2(.37,.45));
                float gas=saturate(haze.x*.56+haze.y*.48+detail.g*.32-.21);
                float plane=dot(d,normalize(float3(-.31,.91,.29)))+.22*(haze.y-.5);
                float luminous=exp2(-abs(plane)*6.7);
                half3 sky=half3(.002,.003,.012);
                sky+=lerp(half3(.039,.035,.157),half3(.007,.171,.221),saturate(d.x*.8+.64))*gas*gas*(.35+2.35*luminous);
                sky+=half3(.149,.061,.14)*smoothstep(.42,.85,gas)*(.14+luminous);
                float stars=detail.b*1.17+haze.b*.57;
                if (_Level>.5) stars+=Dust(polar*6+float2(.12,.77)).b*.65;
                sky+=lerp(half3(.53,.71,1),half3(1,.79,.51),saturate(haze.r*1.74-.35))*stars*(1-smoothstep(.934,1,abs(d.y)));

                const float3 star=normalize(float3(-.74,.51,-.47));
                float angle=saturate(dot(star,d));
                sky+=half3(1,.78,.54)*(.081*pow(angle,6)+.52*pow(angle,179)+2.5*pow(angle,1443)+smoothstep(.99987,.99993,angle));

                // Analytic ray intersections keep the near arc in front and
                // the far ring behind the planet, including at the limb.
                const float3 centre=normalize(float3(.29,.156,1));
                const float radius=.329;
                const float3 pole=normalize(float3(-.335,.913,.304));
                const float3 right=normalize(cross(pole,centre));
                float distanceAlong=dot(centre,d);
                float disc=distanceAlong*distanceAlong-1+radius*radius;
                float planetDepth=9;
                if(distanceAlong>.61)
                {
                    float hazeBand=smoothstep(-.046,0,disc);
                    sky+=half3(.25,.32,.49)*pow(hazeBand,4)*saturate(dot(d-centre,star)*2.6+.24);
                }
                UNITY_BRANCH if (disc>0 && distanceAlong>0)
                {
                    planetDepth=distanceAlong-sqrt(disc);
                    float3 n=(d*planetDepth-centre)/radius;
                    float lat=dot(n,pole);
                    float2 uv=float2(dot(n,right)*.291+.4,lat*.421+.5);
                    float4 cloud=Dust(uv);
                    float4 storm=Dust(uv*float2(2.42,3.8));
                    half band=saturate(cloud.a*.87+storm.a*.38-.18);
                    half ivory=smoothstep(.49,.74,band);
                    half3 pigment=lerp(half3(.31,.081,.037),half3(.87,.41,.162),smoothstep(.05,.46,band));
                    pigment=lerp(pigment,half3(1,.82,.59),ivory);
                    pigment*=.81+.38*storm.r;
                    float beam=dot(n,star);
                    float ringDepth=-lat/dot(star,pole);
                    float ringR=length(n+star*ringDepth);
                    float shade=ringDepth>0?smoothstep(1.25,1.36,ringR)*(1-smoothstep(2.09,2.38,ringR)):0;
                    half illumination=.84*smoothstep(-.06,.03,beam)*sqrt(saturate(beam+.065));
                    half rim=1-saturate(dot(-n,d));
                    half3 twilight=half3(.014,.019,.053)*(1+.52*storm.g);
                    half3 cloudLight=pigment*illumination*(1-.57*shade)+twilight;
                    cloudLight+=pow(rim,2.8)*lerp(half3(.04,.087,.24),half3(.76,.67,.47),saturate(.23+beam*1.4));
                    sky=lerp(sky,cloudLight,smoothstep(0,.00063,disc));
                }
                float denom=dot(d,pole);
                float hit=dot(centre,pole)/max(denom,.0001);
                UNITY_BRANCH if (hit>0 && hit<planetDepth && denom>.01)
                {
                    float3 p=(d*hit-centre)/radius;
                    float r=length(p);
                    if (r>1.17 && r<2.32)
                    {
                        float ringNoise=Dust(float2(.38,r*.84)).a;
                        float main=smoothstep(1.275,1.405,r)*(1-smoothstep(1.802,1.82,r));
                        float outer=smoothstep(1.861,1.884,r)*(1-smoothstep(2.14,2.176,r));
                        float faint=smoothstep(1.182,1.21,r)*(1-smoothstep(2.17,2.28,r));
                        float slit=smoothstep(1.591,1.61,r)*(1-smoothstep(1.621,1.643,r));
                        float alpha=saturate((.146*faint+.79*main+.64*outer-.48*slit)*(.66+ringNoise*.67+.095*cos(r*124)));
                        float shade=smoothstep(.94,1.05,length(p+star*max(0,-dot(p,star))));
                        half3 dustIce=lerp(half3(.34,.24,.21),half3(.98,.839,.675),ringNoise*.81+outer*.24);
                        sky=lerp(sky,dustIce*(.13+.73*shade)+half3(.013,.022,.059),alpha);
                    }
                }
                return half4(sky,1);
            }
            ENDHLSL
        }
    }
}
