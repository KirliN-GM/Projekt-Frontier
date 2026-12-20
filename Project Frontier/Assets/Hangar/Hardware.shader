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
  #include "Orbit.hlsl"
  #include "FootContact.hlsl"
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
    if(i.color.a<.3) {
      // The glass mask belongs to the panel. Every opening samples the same
      // celestial sphere along an outgoing world-space ray, just like the hull.
      float3 ray=normalize(i.world-eye);
      if(i.color.a<.1) {
        half3 panel=SAMPLE_TEXTURE2D(_Windows,sampler_Windows,i.uv).rgb*1.25;
        float glass=glassMask(i.uv);
        if(glass<=0) return half4(panel,1);
        return half4(lerp(panel,orbitalSky(ray),glass),1);
      }
      return half4(orbitalSky(ray),1);
    }
    if(i.color.a<.8) return half4(i.color.rgb*(1.55+.25*sin(2.4*_Time.y+i.world.z)),1);
    half3 base=SAMPLE_TEXTURE2D(_MainTex,sampler_MainTex,i.uv).rgb*i.color.rgb;
    Light key=GetMainLight(TransformWorldToShadowCoord(i.world));
    half3 n=normalize(i.n);
    half3 v=normalize(eye-i.world);
    half3 h=normalize(v+key.direction);
    half spec=pow(saturate(dot(n,h)),32);
    half rim=pow(1-saturate(dot(n,v)),4);
    half3 ambient=half3(.39,.46,.66)+.22*n.y;
    half3 sun=key.shadowAttenuation*(base*saturate(dot(n,key.direction))*.65+spec*.18);
    half3 rgb=base*ambient+sun+half3(.075,.12,.20)*rim;
    rgb*=lerp(.42,1,saturate(i.world.y*2));
    if (_Impact.x > 0) {
      half flash = saturate(1 - (_Time.y - _Impact.y) * 7);
      rgb *= 1 - .68 * _Impact.x;
      rgb += half3(1,.24,.035) * (flash + .35 * _Impact.x * rim);
    }
    if (i.world.y > 0 && i.world.y < .95 && abs(i.world.x)<9.6 && i.world.z>24.8 && i.world.z<30.8)
    {
        float radius=distance(i.world.xz,_FrontierDeckMarker.xy);
        float ring=abs(radius-.73);
        rgb*=scoutContact(i.world,radius);
        rgb+=half3(.04,.93,.8)*_FrontierDeckMarker.z*(.7*(1-smoothstep(.011,.037,ring))+.15*exp2(-ring*18));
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
