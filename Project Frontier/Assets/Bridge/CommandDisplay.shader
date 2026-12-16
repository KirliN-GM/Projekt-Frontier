Shader "Frontier/CommandDisplay" {
 SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" }
 Pass {
  Cull Off
  HLSLPROGRAM
  #pragma vertex vert
  #pragma fragment frag
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
  struct V {float4 pos:SV_POSITION; float2 uv:TEXCOORD0; float4 data:COLOR;};
  V vert(float4 p:POSITION,float2 uv:TEXCOORD0,float4 data:COLOR){
    V o;o.pos=TransformObjectToHClip(p.xyz);o.uv=(uv-.009)/.482;o.data=data;return o;
  }
  float screenStroke(float d,float w){return 1-smoothstep(w,w+max(.003,fwidth(d)),abs(d));}
  half4 frag(V i):SV_Target {
    float2 uv=i.uv;
    float t=_Time.y+i.data.g*9;
    if(i.data.r>.8) {
        float blink=smoothstep(.35,.52,sin(t*4.3));
        return half4(lerp(half3(.01,.035,.065),i.data.b>.5 ? half3(.04,1.4,1.8) : half3(2,.33,.02),blink),1);
    }
    float2 p=(uv-.5)*float2(1.65,1);
    float2 grid=abs(frac(uv*float2(16,10))-.5);
    float map=.12*max(screenStroke(grid.x,.012),screenStroke(grid.y,.012));
    float sweep=frac(t*.23);
    map+=.24*screenStroke(uv.y-sweep,.004);
    float2 frame=abs(uv-.5);
    map+=.6*screenStroke(max(frame.x,frame.y)-.465,.004);
    float r=length(p);
    if(i.data.g<.5) {
        map+=screenStroke(r-.37,.006)+.45*screenStroke(r-.24,.005)+screenStroke(r-.12,.004);
        float angle=atan2(p.y,p.x+.0001);
        map+=step(r,.37)*pow(frac((angle-t*1.35)/6.283),6);
        map+=step(.55,abs(p.x))*step(.58,frac(uv.y*13))*step(abs(p.x),.68+.06*sin(floor(uv.y*13)*12+t));
    } else {
        float index=floor(uv.x*18);
        float level=.43+.19*sin(index*3+t)+.17*sin(index*.74-t*2);
        map+=.67*step(uv.y,level)*step(.15,uv.y)*step(.28,frac(uv.x*18))*step(abs(p.x),.71);
        map+=screenStroke(uv.y-.77-.05*sin(uv.x*28+t*3),.007);
    }
    half3 tint=i.data.b>.5?half3(.035,.76,1.32):half3(1,.42,.045);
    return half4(half3(.004,.023,.052)+tint*map,1);
  }
  ENDHLSL
 }
}
}
