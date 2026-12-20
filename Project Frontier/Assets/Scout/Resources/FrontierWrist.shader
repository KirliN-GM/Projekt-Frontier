Shader "Frontier/Extraction link"
{
    Properties { _Contact("Contact, acknowledgement, raise",Vector)=(0,0,0,0) }
    SubShader
    {
        Tags { "RenderType"="Opaque" "RenderPipeline"="UniversalPipeline" }
        Pass
        {
            Tags { "LightMode"="UniversalForwardOnly" }
            HLSLPROGRAM
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            CBUFFER_START(UnityPerMaterial)
                float4 _Contact;
            CBUFFER_END

            struct Input
            {
                float3 pos:POSITION;
                float3 normal:NORMAL;
                half4 color:COLOR;
            };
            struct Output
            {
                float4 pos:SV_POSITION;
                float3 local:TEXCOORD0;
                half3 normal:TEXCOORD1;
                half3 view:TEXCOORD2;
                half4 color:COLOR;
            };
            Output Vert(Input v)
            {
                Output o;
                float3 world=TransformObjectToWorld(v.pos);
                o.pos=TransformWorldToHClip(world);
                o.local=v.pos;
                o.view=TransformWorldToView(world)*-1;
                o.normal=mul((float3x3)UNITY_MATRIX_V,TransformObjectToWorldNormal(v.normal));
                o.color=v.color;
                return o;
            }
            float Stroke(float d,float w,float aa)
            {
                return 1-smoothstep(w-aa,w+aa,abs(d));
            }

            // This draws the inactive glass and its acknowledgement sequence.
            // Text and the touch hitbox belong to the localized UI overlay.
            half3 Display(float2 p)
            {
                float2 a=abs(p);
                float pixel=clamp(fwidth(p.x),.00065,.004);
                float r=length(p);
                half tap=_Contact.x, ack=_Contact.y;
                half3 ink=lerp(half3(.016,.69,.97),half3(.019,1,.57),ack);
                half3 c=half3(.005,.021,.036);
                float2 grid=abs(frac(p*28+.5)-.5);
                float lines=1-smoothstep(.011,.09,min(grid.x,grid.y));
                float glow=saturate(1-r*2.7);
                c+=ink*(.041+.076*glow+.041*lines);
                float d=max(a.x-.362,a.y-.088);
                c+=ink*(Stroke(d,.0012,pixel)*.61+.083*saturate(1-abs(d)*79));
                float corner=max(step(.338,a.x),step(.076,a.y));
                c+=ink*corner*Stroke(d,.0028,pixel);
                // Paired inward brackets either side of the button.
                float chevron=a.x+.58*a.y;
                c+=ink*(Stroke(chevron-.334,.0024,pixel)+Stroke(chevron-.347,.0017,pixel))*
                    (1-smoothstep(.021,.026,a.y));
                c+=ink*.57*Stroke(a.y-.077,.002,pixel)*step(.18,a.x)*step(.29,a.x)*step(.52,frac(a.x*112));
                c+=half3(.15,.3,.38)*pow(saturate(1-abs(p.y+.35*p.x-.117)*10),5);
                c+=ink*pow(glow,6)*(.62*tap);
                float ping=.019+.386*ack;
                c+=ink*Stroke(r-ping,.003,pixel)*(1-ack)*step(.001,ack);
                c+=ink*pow(saturate(1-abs(r-ping)*17),3)*(.26*step(.001,ack));
                // A transmission lock with a check mark and outgoing ticks.
                float lock=smoothstep(.04,.40,ack);
                float ring=Stroke(r-.064,.0028,pixel)+.38*Stroke(r-.073,.0014,pixel);
                float2 q=p-float2(-.011,-.019);
                float tick=Stroke(q.y-q.x*sign(q.x),.005,pixel)*step(-.018,q.x)*step(q.x,.043);
                float track=Stroke(p.y,.0015,pixel)*step(.09,a.x)*step(a.x,.261);
                float signal=Stroke(a.x-.109-.14*ack,.008,pixel)*Stroke(p.y,.009,pixel);
                c+=lock*ink*(ring+tick+.52*track+signal);
                c+=lock*half3(.6,.9,.82)*tick;
                return c;
            }
            half4 Frag(Output i):SV_Target
            {
                UNITY_BRANCH if(i.color.a>.92h) return half4(Display(i.local.xy),1);
                if(i.color.a>.68h)
                {
                    half3 hue=lerp(i.color.rgb,half3(.18,1,.6),_Contact.y);
                    return half4(hue*(1.12h+.7h*_Contact.x),1);
                }
                // A camera-space soft key keeps the gauntlet legible in both
                // the dark corridors and the intense light of the canyon.
                half3 n=normalize(i.normal);
                half3 v=normalize(i.view);
                half3 l=normalize(half3(-.44,.72,.68));
                half3 base=i.color.rgb*i.color.rgb;
                half matte=1-step(.23h,i.color.a);
                half steel=step(.44h,i.color.a);
                half key=saturate(dot(n,l));
                half rim=1-saturate(dot(n,v));
                half glint=pow(saturate(dot(n,normalize(l+v))),lerp(18.0h,42.0h,steel));
                half3 rgb=base*(half3(.23,.29,.4)+.097h*n.y+half3(.91,.82,.69)*key);
                rgb+=half3(.8,.92,1)*glint*(.031h+.25h*steel+.059h*(1-matte));
                rgb+=half3(.136,.205,.28)*rim*rim*(.4h+.56h*steel);
                float2 tex=i.local.xy+float2(.35,-.23)*i.local.z;
                float2 thread=tex*float2(180,164);
                half visible=saturate(1.0-fwidth(thread.x)-fwidth(thread.y));
                float weave=abs(frac(thread.x+thread.y)-.5)+abs(frac(thread.x-thread.y)-.5);
                rgb*=1+(weave-.5)*.49*matte*visible;
                half reflected=saturate(1.0-abs(i.local.y)*3.9)*saturate(1.0-abs(i.local.x)*2.34);
                rgb+=lerp(half3(.02,.31,.52),half3(.02,.46,.32),_Contact.y)*reflected*
                    (.16h+.52h*_Contact.x)*(.75h-.25h*n.y);
                return half4(rgb,1);
            }
            ENDHLSL
        }
    }
}
