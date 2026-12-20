Shader "Frontier/DuneMetal" {
Properties {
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
      o.uv = v.uv;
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
          half ground=1-saturate((i.world.y+.08h)*.82h);
          half erosion=metal.g*.65h+rough.g*.35h;
          half oxidation=smoothstep(.57h,.76h,erosion+.1h*ground);
          half fine=rough.b-.5h;
          half dusty=smoothstep(.1h,.88h,erosion*ground);
          if (glow<.51h) {
              // Dark blue dielectric inspection glass.
              half sky=saturate(reflect(-view,n).y*1.35h+.41h);
              color=base*(.31h+sky*.68h)+half3(.083,.175,.21)*rim;
              color+=.035h*fine+highlight*.38h;
          } else {
              if (glow<.78h) {
                  float hazardBand=frac((i.uv.x+.68*i.uv.y)*11);
                  base*=1-.88h*smoothstep(.42h,.49h,hazardBand)*(1-smoothstep(.92h,1,hazardBand));
              }
              base=lerp(base,half3(.275,.082,.021),oxidation*.88h);
              base=lerp(base,half3(.58,.305,.133),dusty*.55h);
              half detail=saturate(metal.r*1.26h+fine*.24h);
              base*=detail*(.873h+.24h*rough.r);
              half3 indirect=half3(.385,.41,.5)+half3(.10,.12,.19)*up;
              half3 bounce=half3(.195,.093,.028)*saturate(.5h-n.y);
              color=base*(indirect+bounce+facing*half3(1.09,.92,.72));
              half gloss=(.08h+.21h*metal.b)*(1-.9h*oxidation);
              color+=gloss*highlight+rim*half3(.063,.094,.133);
              color+=(metal.r-.73h)*.013h;
          }
          color*=.48h+.52h*saturate(i.world.y*1.41h+.02h);
      }
      half haze=saturate((len-25.0)/161.0);
      haze=haze*(1.48h-.48h*haze);
      return half4(lerp(max(color,0),half3(1.0,.695,.456),haze),1);
  }
  ENDHLSL
 }
}
}
