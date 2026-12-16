Shader "Frontier/HangarBurst" {
 Properties { [PerRendererData] _Burst("Start and layer", Vector)=(0,0,0,0) }
 SubShader {
 Tags { "Queue"="Transparent" "RenderType"="Transparent" "RenderPipeline"="UniversalPipeline" }
 Pass {
  Blend One One
  ZWrite Off Cull Off
  HLSLPROGRAM
  #pragma vertex vert
  #pragma fragment frag
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
  float4 _Burst;
  struct Output { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; };
  Output vert(float4 vertex:POSITION,float2 uv:TEXCOORD0){
    Output o; o.pos=TransformObjectToHClip(vertex.xyz); o.uv=2*uv-1; return o;
  }
  half4 frag(Output i):SV_Target {
    float t=saturate((_Time.y-_Burst.x)*1.62);
    float2 p=i.uv;
    float d=length(p);
    float wave=1-pow(1-t,4);
    float band=exp2(-abs(d-wave*.97)*48);
    float angle=atan2(p.y,p.x+.00001);
    float sparks=pow(saturate(cos(17*angle+sin(7*angle)*4)),9);
    float r=d+.055*sin(18*p.x+7*t)*cos(16*p.y-6*t);
    float flame=exp2(-max(0,r)*5/(.25+wave))*(1-smoothstep(.65,.94,d));
    half3 glow=lerp(half3(1,.17,.018)*(band+exp2(-d*4)),
      half3(4,1.15,.095)*(flame*2+sparks*band)+half3(1,.93,.6)*exp2(-d*12),_Burst.y);
    return half4(glow*(1-t)*(1-t),1);
  }
  ENDHLSL
 }
 }
}
