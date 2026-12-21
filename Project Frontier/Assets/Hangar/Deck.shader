Shader "Frontier/HangarDeck" {
Properties { _Detail("Steel", 2D) = "gray" {}
 _MainTex("Deck", 2D) = "white" {} }
SubShader {
 Tags { "RenderPipeline"="UniversalPipeline" "RenderType"="Opaque" }
 Pass {
  Tags { "LightMode"="UniversalForwardOnly" }
  HLSLPROGRAM
  #pragma vertex vert
  #pragma fragment frag
  #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE
  #pragma multi_compile_fragment _ _SHADOWS_SOFT
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
  #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
  float4 _FrontierDeckMarker;
  #include "FootContact.hlsl"
  #include "IndustrialLight.hlsl"
  TEXTURE2D(_Detail); SAMPLER(sampler_Detail);
  TEXTURE2D(_MainTex); SAMPLER(sampler_MainTex);
  struct V { float4 pos:POSITION; float2 uv:TEXCOORD0; half4 tint:COLOR; };
  struct F { float4 pos:SV_POSITION; float2 uv:TEXCOORD0; half4 tint:COLOR; float3 world:TEXCOORD1; };
  F vert(V a) {
    F o; o.world=TransformObjectToWorld(a.pos.xyz);
    o.pos=TransformWorldToHClip(o.world); o.uv=a.uv; o.tint=a.tint; return o;
  }
  half4 frag(F i):SV_Target {
    half3 rgb=SAMPLE_TEXTURE2D(_MainTex,sampler_MainTex,i.uv).rgb;
    float2 repeatUV=i.world.xz*.19;
    half grain=SAMPLE_TEXTURE2D_GRAD(_Detail,sampler_Detail,.025+frac(repeatUV)*.44,ddx(repeatUV)*.44,ddy(repeatUV)*.44).r;
    rgb*=clamp(.79+grain*1.32,.78,1.45);
    float2 p=i.uv*float2(1024,1536);
    float t=_Time.y;
    half light=MainLightRealtimeShadow(TransformWorldToShadowCoord(i.world));
    half3 c=rgb*i.tint.rgb*lerp(0.44h,1.0h,light);
    // Sequential runway markers and two pairs of docking beacons.
    float2 r=float2(p.x-512,abs(p.y-607)-150);
    float2 q=float2(p.x-512,abs(p.y-177)-150);
    float2 led=float2(p.x-512,p.y-914);
    led.y-=89*clamp(round(led.y/89),0,4);
    float pulse=pow(saturate(0.5+0.5*sin(3.0*t-p.y*.014)),4);
    c+=half3(.09,.28,1)*exp2(-dot(led,led)*.003)*pulse*step(35,abs(p.y-1003));
    float radius=distance(i.world.xz,_FrontierDeckMarker.xy);
    float ring=abs(radius-.73);
    c+=half3(.04,.93,.8)*_FrontierDeckMarker.z*(.7*(1-smoothstep(.011,.037,ring))+.15*exp2(-ring*18));
    float flash=pow(saturate(sin(3.0*t)),6);
    r.x*=.45; q.x*=.45;
    c+=half3(1,.035,.01)*flash*exp2(-min(dot(r,r),dot(q,q))*.004);
    c.b+=max(0,rgb.b-rgb.r*1.6)*(.11+.09*sin(t*1.7));
    float2 edge=float2(23.6,35.6)-abs(i.world.xz);
    c*=lerp(.25,1,saturate(min(edge.x,edge.y)*.65));
    float2 pad=abs(i.world.xz)-float2(20,32);
    float d=length(pad);
    float bars=step(min(abs(pad.x),abs(pad.y)),.08)*step(max(abs(pad.x),abs(pad.y)),.4);
    float border=1-smoothstep(.018,.056,abs(d-1.22));
    c+=half3(.035,.81,.48)*(.65+.13*sin(t*2))*(bars+border+.17*exp2(-d*d));
    // Broad, rough reflections of the amber lintel lamps and cool overhead
    // strips. Intersect the mirrored eye ray analytically instead of rendering
    // the hangar a second time. The overhead view retains its original deck.
    if (_FrontierDeckMarker.z < .5) {
        float3 ray=i.world-GetCameraPositionWS();
        float2 dir=ray.xz/max(-ray.y,.12);
        float2 projected=i.world.xz+dir*3.23;
        float lampX=projected.x-6*clamp(round(projected.x/6),-3,3);
        float2 falloff=float2(lampX*.77,(abs(projected.y)-34.3)*.075);
        float reflection=exp2(-dot(falloff,falloff));
        float2 ceiling=i.world.xz+dir*8.78;
        float stripZ=ceiling.y-11.6*clamp(round(ceiling.y/11.6),-3,3);
        float2 strip=float2(ceiling.x*.29,stripZ*.38);
        float cool=exp2(-dot(strip,strip));
        float grazing=1-saturate(-ray.y*rsqrt(max(.01,dot(ray,ray))));
        c+=(half3(.47,.153,.022)*reflection+half3(.11,.18,.27)*cool)*
           grazing*saturate(grain*2.7+.17)*lerp(.45,1.0,light);
    }
    return half4(industrialLight(c,i.world,0)*scoutContact(i.world,radius),1);
  }
  ENDHLSL
 }
}
}
