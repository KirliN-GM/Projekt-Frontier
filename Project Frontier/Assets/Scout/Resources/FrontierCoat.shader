Shader "Frontier/Field coat"
{
    Properties
    {
        [MainTexture] _BaseMap("Recon atlas",2D) = "white" {}
        [MainColor] _BaseColor("Tint",Color)=(1.25,1.25,1.25,1)
        _Cull("Cull",Float)=0
        _ZWrite("Depth",Float)=1
        _Smoothness("Smoothness",Range(0,1))=.17
    }
    SubShader
    {
        Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
        Pass
        {
            Name "FrontierCoat"
            Tags { "LightMode"="UniversalForwardOnly" }
            Cull Off
            HLSLPROGRAM
            #pragma vertex LitPassVertex
            #pragma fragment LitPassFragment
            #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE
            #pragma multi_compile_fragment _ _SHADOWS_SOFT
            #include "Packages/com.unity.render-pipelines.universal/Shaders/LitInput.hlsl"

            // The original atlas has separate front and rear projections.
            // Anchor the tailoring to those projections so it deforms with the skin.
            void FieldSurface(float2 uv, out SurfaceData s)
            {
                InitializeStandardLitSurfaceData(uv,s);
                float2 px = float2(uv.x*1774, (1-uv.y)*887);
                float x = abs(px.x-1404);
                float y = px.y;
                float aa = max(.7,fwidth(x+y*.4));
                half3 col=s.albedo;
                col = max(0, col * 1.17h - .04h);
                if(x < 112 && y>399 && y<617)
                {
                    // Reinforced split tails with a double seam and ochre piping.
                    float seam = abs(x - (46 + (y-420)*.095));
                    float hem = y + .33*x;
                    half rim = smoothstep(0,aa,hem-554);
                    col *= lerp(half3(1,1,1),half3(.37,.41,.49),rim);
                    col *= 1-.52*saturate((2.3+aa-seam)/aa);
                    col *= 1-.50*saturate((3+aa-abs(hem-553))/aa);
                    float trim = saturate((1.9+aa-abs(hem-562))/aa)*smoothstep(10,18,x);
                    col=lerp(col,half3(.8,.33,.06)*(.33+col.r),trim*.88);
                    float edge=saturate((15+aa-x)/aa);
                    col*=1-edge*.37;
                }
                if(x<68 && y<150)
                {
                    float seam=abs(x-16-y*.063);
                    col *= 1-.38*saturate((1.35+aa-seam)/aa);
                    col *= 1-.32*smoothstep(121,151,y);
                }
                // Increase the distinction between the worn fabric and harness.
                float belt=saturate(min((y-292)*.05,(404-y)*.06))*saturate((111-x)*.12);
                col *= 1-.19*belt;
                // Retain the warm amber visor and its hard specular contrast.
                float visor=saturate(min((48-abs(px.x-376))*.12,(34-abs(y-93))*.12));
                visor *= saturate((col.r-col.b)*6);
                s.smoothness=lerp(.15,.71,visor);
                s.metallic=visor*.65;
                s.emission=half3(.32,.11,.013)*visor;
                s.albedo=col;
            }
            #define InitializeStandardLitSurfaceData FieldSurface
            #include "Packages/com.unity.render-pipelines.universal/Shaders/LitForwardPass.hlsl"
            ENDHLSL
        }
        UsePass "Universal Render Pipeline/Lit/ShadowCaster"
        UsePass "Universal Render Pipeline/Lit/DepthOnly"
        UsePass "Universal Render Pipeline/Lit/DepthNormals"
    }
}
