Shader "Frontier/ColonyWorks" {
Properties {
    _Mist("Atmosphere",Color)=(.2,.35,.4,1)
    [NoScaleOffset] _Wear("Plating, oxidation, roughness", 2D) = "white" {}
}
SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
 Pass {
  Tags { "LightMode"="UniversalForwardOnly" }
  HLSLPROGRAM
  #pragma target 3.0
  #pragma vertex Vert
  #pragma fragment Frag
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

  float4 _Mist;
  float4 _FrontierDeckMarker;
  TEXTURE2D(_Wear); SAMPLER(sampler_Wear);
  struct Vertex {
      float4 vertex : POSITION;
      float3 normal : NORMAL;
      float2 uv : TEXCOORD0;
      half4 material : COLOR;
  };
  struct Pixel {
      float4 pos : SV_POSITION;
      float2 uv : TEXCOORD0;
      half4 tint : COLOR;
      float3 world : TEXCOORD1;
      half3 normal : TEXCOORD2;
  };

  Pixel Vert(Vertex v) {
      Pixel o;
      o.world = TransformObjectToWorld(v.vertex.xyz);
      o.pos = TransformWorldToHClip(o.world);
      o.normal = TransformObjectToWorldNormal(v.normal);
      o.tint = half4(v.material.rgb*v.material.rgb, v.material.a);
      half3 axis=abs(o.normal);
      o.uv = .42 * (axis.y>.71h ? o.world.xz : (axis.x>.71h ? o.world.zy : o.world.xy));
      return o;
  }

  half4 Frag(Pixel i):SV_Target {
      float3 eye=GetCameraPositionWS();
      if (_FrontierDeckMarker.z>.5) {
          float3 target=_FrontierDeckMarker.xwy;
          float3 toEye=normalize(eye-target);
          float3 d=i.world-target;
          float depth=dot(toEye,d);
          if(depth>.2) {
              float dist=length(d-toEye*depth);
              float clear=smoothstep(1.15,2.4,dist);
              clip(clear-frac(52.982*frac(dot(floor(i.pos.xy),float2(.06711,.005837))))-.0001);
          }
      }

      float3 ray=eye-i.world;
      float len=length(ray);
      half3 view=ray/max(.001,len);
      half3 n=normalize(i.normal);
      const half3 sun=half3(-.523,.766,.374);
      half glow=i.tint.a;
      half3 color;
      if (glow<.04h) {
          color=i.tint.rgb; // unlit inside the extraction shaft
      } else if (glow<.25h) {
          half pulse=pow(.5h+.5h*sin(_Time.y*4.3h+floor(i.world.z*.25)),7.0h);
          color=i.tint.rgb*(1.9h+1.55h*pulse);
      } else {
          half3 metal=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,i.uv).rgb;
          half3 rough=SAMPLE_TEXTURE2D(_Wear,sampler_Wear,i.uv*3.23).rgb;
          half3 base=i.tint.rgb;
          half facing=saturate(dot(n,sun));
          half up=saturate(n.y);
          half fres=1-saturate(dot(n,view));
          half rim=fres*fres*fres;
          half refl=saturate(dot(normalize(sun+view),n));
          half highlight=pow(refl,25);
          half grime=saturate(.6h*metal.g+.4h*rough.g);
          color=lerp(i.tint.rgb,half3(.093,.087,.07),.36h*smoothstep(.55h,.89h,grime));
          color*=saturate(.25h+metal.r+.12h*rough.r)*(.44h+facing*1.1h+up*.22h);
          color+=highlight*(.06h+.19h*metal.b)+rim*half3(.055,.078,.099);
          color*=.45h+.55h*saturate(i.world.y*1.14h);
      }
      half haze=smoothstep(18.0,94.0,len);
      return half4(lerp(max(color,0),_Mist.rgb,haze),1);
  }
  ENDHLSL
 }
}
}
