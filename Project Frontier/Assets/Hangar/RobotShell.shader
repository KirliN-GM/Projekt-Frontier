Shader "Frontier/RobotShell" {
Properties { [PerRendererData] _Impact("Hit", Vector)=(0,0,0,0) }
SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
 Pass {
  Tags { "LightMode"="UniversalForwardOnly" }
  HLSLPROGRAM
  #pragma vertex vert
  #pragma fragment frag
  #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
  float4 _Impact;
  struct Vert {float4 pos:POSITION; float3 n:NORMAL; half4 tint:COLOR;};
  struct Frag {float4 pos:SV_POSITION; float3 world:TEXCOORD0; half3 n:TEXCOORD1; float3 local:TEXCOORD2; half4 tint:COLOR;};
  Frag vert(Vert v) {
    Frag o;
    o.local=v.pos.xyz;
    o.world=TransformObjectToWorld(o.local);
    o.pos=TransformWorldToHClip(o.world);
    o.n=TransformObjectToWorldNormal(v.n);
    o.tint=v.tint;
    return o;
  }
  half4 frag(Frag i):SV_Target {
    if(i.tint.a<.8) return half4(i.tint.rgb*2,1);
    half3 n=normalize(i.n), v=normalize(GetCameraPositionWS()-i.world);
    Light l=GetMainLight(TransformWorldToShadowCoord(i.world));
    half3 key=normalize(half3(.4,.85,.39)+l.direction*.34);
    half shine=saturate(dot(n,normalize(v+key)));
    half rim=pow(1-saturate(dot(n,v)),4);
    float3 cell=frac(floor(i.local*120)*float3(.1031,.11369,.13787));
    cell+=dot(cell,cell.yzx+19.19);
    half grain=frac((cell.x+cell.y)*cell.z);
    half3 paint=i.tint.rgb*(.82+.24*grain);
    half3 rgb=paint*(half3(.19,.21,.26)+.95*saturate(dot(n,key))*l.shadowAttenuation);
    rgb+=half3(.29,.38,.52)*rim + pow(shine,40)*.47 + pow(shine,9)*.095;
    if(_Impact.x>0) rgb+=half3(1,.17,.035)*saturate(1-(_Time.y-_Impact.y)*7);
    return half4(rgb,1);
  }
  ENDHLSL
 }
 UsePass "Universal Render Pipeline/Lit/ShadowCaster"
}
}
