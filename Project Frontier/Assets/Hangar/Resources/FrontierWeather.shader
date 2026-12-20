Shader "Frontier/Weather"
{
    Properties
    {
        _Dust("Particles",Color)=(1,1,1,1)
        _Haze("Haze",Color)=(1,1,1,.1)
        _Wind("Wind and eddy radius",Vector)=(0,-1,0,1)
        _Shape("Size and streak",Vector)=(.02,0,0,0)
        _Flow("Time, intensity, overhead, gust",Vector)=(0,0,0,0)
    }
    SubShader
    {
        // Behind tracers and telegraphs, with the opaque world as occluder.
        Tags { "Queue"="Transparent-50" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off ZWrite Off ZTest LEqual
            Blend SrcAlpha OneMinusSrcAlpha
            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _Dust, _Haze, _Wind, _Shape, _Flow;
            CBUFFER_END

            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                half4 tint : COLOR;
                half2 uv : TEXCOORD0;
            };

            Varyings Vert(float3 seed:POSITION, float2 uv:TEXCOORD0)
            {
                Varyings o;
                o.uv=uv;
                float time=_Flow.x;
                float3 eye=GetCameraPositionWS();
                if(seed.z<0)
                {
                    float layer=-seed.z;
                    // Project to a depth in metres. Shift the first layer away
                    // from the player when the overhead camera is 15 m back.
                    float z=layer*(4.4+1.6*layer)+_Flow.z*(7-layer);
                    float2 xy=seed.xy*z/float2(UNITY_MATRIX_P._m00,UNITY_MATRIX_P._m11);
                    float3 world=eye+mul((float3x3)UNITY_MATRIX_I_V,float3(xy,-z));
                    float3 p=world-time*_Wind.xyz*float3(.51,.035,.51);
                    float billow=sin(dot(p,float3(.48,.71,.22))+layer)
                               +.6*sin(dot(p,float3(-.25,.84,.59))-.74*time);
                    z+=billow*1.1;
                    float4 clipPos=mul(UNITY_MATRIX_P,float4(0,0,-z,1));
                    clipPos.xy=seed.xy*clipPos.w;
                    o.positionCS=clipPos;
                    o.tint=_Haze;
                    o.tint.a*=_Flow.y*(.87+.19*billow+.09*_Flow.w)*(layer==1?.66:1);
                    return o;
                }

                // Wrap the simulated world, not the camera axes: turning the
                // view reveals the same flakes moving in the same direction.
                float k=frac(dot(seed,float3(43.2,17.1,13.7)));
                float phase=seed.x*29+seed.z*17+time*(1.3+.74*k);
                float3 eddy=float3(sin(phase),.62*cos(phase),cos(phase*.84+seed.y*7));
                float3 drift=_Wind.xyz*(time*(.74+.46*seed.y)+.16*_Flow.w)+_Wind.w*eddy;
                float3 offset=(frac(seed+(drift-eye)/28+.5)-.5)*28;
                float r=length(offset);
                float fade=smoothstep(.85,3.8,r)*(1-smoothstep(10,14,r));
                float3 view=mul((float3x3)UNITY_MATRIX_V,offset);
                float2 trail=mul((float3x3)UNITY_MATRIX_V,_Wind.xyz).xy*_Shape.y;
                float radius=_Shape.x*(.61+.84*k);
                float2 axis=trail+float2(0,.0001);
                axis*=rsqrt(max(dot(axis,axis),1.e-8));
                view.xy+=radius*uv.x*float2(axis.y,-axis.x)+(radius*axis+trail)*uv.y;
                o.positionCS=mul(UNITY_MATRIX_P,float4(view,1));
                o.tint=_Dust;
                o.tint.rgb*=.79+.31*k+.13*eddy.x;
                o.tint.a*=_Flow.y*fade*(.7+.3*k);
                return o;
            }

            half4 Frag(Varyings i):SV_Target
            {
                half falloff=saturate(1-dot(i.uv,i.uv));
                return half4(i.tint.rgb,i.tint.a*falloff*falloff);
            }
            ENDHLSL
        }
    }
}
