Shader "Frontier/OrbitalHardware" {
Properties {
    [PerRendererData] _Impact("Damage and hit time", Vector) = (0,0,0,0)
    _MainTex("Metal atlas", 2D) = "white" {}
    _Windows("Observation port", 2D) = "black" {}
}
SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
 HLSLINCLUDE
 #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
 struct Input { float4 vertex:POSITION; float3 normal:NORMAL; float2 uv:TEXCOORD0; half4 color:COLOR; };
 ENDHLSL
 Pass {
  Tags { "LightMode"="UniversalForwardOnly" }
  HLSLPROGRAM
  #pragma vertex vert
  #pragma fragment frag
  #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE
  #pragma multi_compile_fragment _ _SHADOWS_SOFT
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
  float4 _FrontierDeckMarker;
  float4 _Impact;
  TEXTURE2D(_MainTex); SAMPLER(sampler_MainTex);
  TEXTURE2D(_Windows); SAMPLER(sampler_Windows);
  struct F { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; half4 color:COLOR; float3 world:TEXCOORD1; half3 n:TEXCOORD2; };
  F vert(Input a) {
    F o; o.world=TransformObjectToWorld(a.vertex.xyz);
    o.pos=TransformWorldToHClip(o.world); o.uv=a.uv; o.color=a.color;
    o.n=TransformObjectToWorldNormal(a.normal); return o;
  }
  half4 frag(F i):SV_Target {
    float3 eye=GetCameraPositionWS();
    float3 target=_FrontierDeckMarker.xwy;
    float3 sight=normalize(eye-target);
    float3 delta=i.world-target;
    float depth=dot(sight,delta);
    if(_FrontierDeckMarker.z>.5 && depth>.25) {
      float radius=length(delta-depth*sight);
      float fade=smoothstep(.95,2.1,radius);
      clip(fade-frac(52.982*frac(dot(floor(i.pos.xy),float2(.06711,.005837))))-.0001);
    }
    if(i.color.a<.1) return half4(SAMPLE_TEXTURE2D(_Windows,sampler_Windows,i.uv).rgb*1.25,1);
    if(i.color.a<.3) {
      float2 cell=i.world.xz*1.65;
      float2 id=floor(cell);
      float hash=frac(52.982*frac(dot(id,float2(.06711,.005837))));
      float2 offset=frac(cell)-.16-.68*frac(hash*float2(127.3,311.7));
      float star=step(.94,hash)*exp2(-dot(offset,offset)*190)*frac(hash*67.1);
      float cloud=.5+.5*sin(cell.x*.091+cell.y*.17+sin(cell.y*.29));
      return half4(half3(.004,.008,.024)+cloud*half3(.012,.012,.042)+star*half3(.35,.52,1),1);
    }
    if(i.color.a<.8) return half4(i.color.rgb*(1.55+.25*sin(2.4*_Time.y+i.world.z)),1);
    half3 base=SAMPLE_TEXTURE2D(_MainTex,sampler_MainTex,i.uv).rgb*i.color.rgb;
    Light key=GetMainLight(TransformWorldToShadowCoord(i.world));
    half3 n=normalize(i.n);
    half3 v=normalize(eye-i.world);
    half3 h=normalize(v+key.direction);
    half spec=pow(saturate(dot(n,h)),32);
    half rim=pow(1-saturate(dot(n,v)),4);
    half3 sky=half3(.39,.46,.66)+.22*n.y;
    half3 sun=key.shadowAttenuation*(base*saturate(dot(n,key.direction))*.65+spec*.18);
    half3 rgb=base*sky+sun+half3(.075,.12,.20)*rim;
    rgb*=lerp(.42,1,saturate(i.world.y*2));
    if (_Impact.x > 0) {
      half flash = saturate(1 - (_Time.y - _Impact.y) * 7);
      rgb *= 1 - .68 * _Impact.x;
      rgb += half3(1,.24,.035) * (flash + .35 * _Impact.x * rim);
    }
    return half4(rgb,1);
  }
  ENDHLSL
 }
 Pass {
  Tags { "LightMode"="ShadowCaster" }
  ZWrite On ColorMask 0
  HLSLPROGRAM
  #pragma vertex cast
  #pragma fragment shadow
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Shadows.hlsl"
  float3 _LightDirection;
  float4 cast(Input a):SV_POSITION {
    return TransformWorldToHClip(ApplyShadowBias(TransformObjectToWorld(a.vertex.xyz),
        TransformObjectToWorldNormal(a.normal),_LightDirection));
  }
  half4 shadow():SV_Target { return 0; }
  ENDHLSL
 }
}
}
