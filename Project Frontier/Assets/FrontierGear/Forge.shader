Shader "Frontier/Forge" {
Properties { _MainTex("Atlas",2D)="white"{} }
SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
 Pass {
  Tags { "LightMode"="UniversalForwardOnly" }
  HLSLPROGRAM
  #pragma vertex vert
  #pragma fragment frag
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
  TEXTURE2D(_MainTex); SAMPLER(sampler_MainTex);
  struct A { float4 vertex:POSITION; float3 n:NORMAL; float2 uv:TEXCOORD0; };
  struct B { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; half3 n:TEXCOORD1; float3 w:TEXCOORD2; };
  B vert(A v) {
    B o; o.w=TransformObjectToWorld(v.vertex.xyz); o.pos=TransformWorldToHClip(o.w);
    o.uv=v.uv; o.n=TransformObjectToWorldNormal(v.n); return o;
  }
  half4 frag(B i):SV_Target {
    half3 n=normalize(i.n), v=normalize(GetCameraPositionWS()-i.w);
    half3 albedo=SAMPLE_TEXTURE2D(_MainTex,sampler_MainTex,i.uv).rgb;
    half3 key=normalize(half3(.4,.8,.35));
    half shine=pow(saturate(dot(n,normalize(v+key))),28);
    half rim=pow(1-saturate(dot(n,v)),3);
    return half4(albedo*(.75+.68*saturate(dot(n,key)))+albedo.b*.45*albedo+shine*.12+rim*half3(.045,.065,.09),1);
  }
  ENDHLSL
 }
 UsePass "Universal Render Pipeline/Lit/ShadowCaster"
}
}
