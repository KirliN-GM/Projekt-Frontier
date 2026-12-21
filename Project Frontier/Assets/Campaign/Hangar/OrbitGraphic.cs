namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;

// One canvas graphic per symbol. No font icon pack, stencil masks or tiny button textures.
[RequireComponent(typeof(CanvasRenderer))]
public sealed class OrbitGraphic : MaskableGraphic
{
    public enum Style {Panel, Play, Orbit, Pilot, World, Spark, Gear, Back, Forward, Shade, Fade, Case, Crate, Base, Mail, Shield, Tag, Calendar, Favorite}
    public Style shape;
    public Color32 edge;
    public float borderWidth=2;
    protected override void OnPopulateMesh(VertexHelper v)
    {
        v.Clear();Rect r=rectTransform.rect;
        float w=r.width,h=r.height;
        Vector2 c=r.center;
        Vector2 P(float x,float y)=>new(x*w+r.x,y*h+r.y);
        void Quad(Vector2 a,Vector2 b,Vector2 d,Vector2 e,Color32 ca,Color32 cb,Color32 cd,Color32 ce){
            int k=v.currentVertCount;
            v.AddVert(a,ca,Vector2.zero);v.AddVert(b,cb,Vector2.zero);v.AddVert(d,cd,Vector2.zero);v.AddVert(e,ce,Vector2.zero);
            v.AddTriangle(k,k+1,k+2);v.AddTriangle(k,k+2,k+3);
        }
        void Line(Vector2 a,Vector2 b,float width,Color32 tint){
            var n=Vector2.Perpendicular((b-a).normalized)*(width*.5f);
            Quad(a-n,a+n,b+n,b-n,tint,tint,tint,tint);
        }
        void Ring(Vector2 o,float x,float y,float tilt,float width,float start=0,float arc=360){
            Vector2 Point(float angle){
                float a=angle*Mathf.Deg2Rad;
                return (Vector2)(Quaternion.Euler(0,0,tilt)*new Vector3(Mathf.Cos(a)*x,Mathf.Sin(a)*y,0))+o;
            }
            int parts=Mathf.Max(12,Mathf.CeilToInt(arc/8));
            var prev=Point(start);
            for(int i=1;i<=parts;i++){
                var p=Point(start+arc*(float)i/parts);
                Line(prev,p,width,color);prev=p;
            }
        }
        float t=Mathf.Min(w,h)*.062f;
        switch(shape){
            case Style.Favorite:
                int start=v.currentVertCount;
                v.AddVert(c,color,Vector2.zero);
                for(int i=0;i<10;i++){
                    float angle=i*Mathf.PI/5, radius=(i%2==0?.5f:.23f)*Mathf.Min(w,h);
                    v.AddVert(c+new Vector2(Mathf.Sin(angle),Mathf.Cos(angle))*radius,color,Vector2.zero);
                }
                for(int i=0;i<10;i++)v.AddTriangle(start,start+i+1,start+(i+1)%10+1);
                break;
            case Style.Case:
            case Style.Mail:
            case Style.Calendar:
                Line(P(.08f,.18f),P(.92f,.18f),t,color);
                Line(P(.08f,.79f),P(.92f,.79f),t,color);
                Line(P(.08f,.16f),P(.08f,.81f),t,color);
                Line(P(.92f,.16f),P(.92f,.81f),t,color);
                if(shape==Style.Mail){
                    Line(P(.09f,.77f),P(.52f,.42f),t,color);
                    Line(P(.91f,.77f),P(.48f,.42f),t,color);
                }else if(shape==Style.Case){
                    Line(P(.34f,.78f),P(.34f,.92f),t,color);Line(P(.66f,.78f),P(.66f,.92f),t,color);
                    Line(P(.31f,.92f),P(.69f,.92f),t,color);
                    Line(P(.09f,.51f),P(.91f,.51f),t,color);Line(P(.5f,.39f),P(.5f,.59f),2*t,color);
                }else{
                    Line(P(.08f,.61f),P(.92f,.61f),t,color);
                    for(int i=0;i<2;i++)Line(P(.3f+.4f*i,.71f),P(.3f+.4f*i,.96f),t*1.35f,color);
                    for(int i=0;i<3;i++)Line(P(.23f+.2f*i,.4f),P(.35f+.2f*i,.4f),2*t,color);
                }
                break;
            case Style.Crate:
                for(int i=0;i<6;i++)Line(c+Polar(i),c+Polar(i+1),t,color);
                for(int i=1;i<6;i+=2)Line(c,c+Polar(i),t,color);
                Vector2 Polar(int i)=>new Vector2(Mathf.Sin(i*Mathf.PI/3)*w*.46f,Mathf.Cos(i*Mathf.PI/3)*h*.46f);
                break;
            case Style.Base:
                Line(P(.06f,.46f),P(.52f,.87f),t,color);Line(P(.48f,.87f),P(.94f,.46f),t,color);
                Line(P(.18f,.54f),P(.18f,.11f),t,color);Line(P(.82f,.54f),P(.82f,.11f),t,color);
                Line(P(.15f,.12f),P(.85f,.12f),t,color);Line(P(.5f,.13f),P(.5f,.43f),4*t,color);break;
            case Style.Shield:
                Line(P(.49f,.95f),P(.89f,.8f),t,color);Line(P(.51f,.95f),P(.11f,.8f),t,color);
                Line(P(.11f,.82f),P(.19f,.32f),t,color);Line(P(.89f,.82f),P(.81f,.32f),t,color);
                Line(P(.18f,.34f),P(.51f,.06f),t,color);Line(P(.82f,.34f),P(.49f,.06f),t,color);
                Line(P(.5f,.36f),P(.5f,.74f),2*t,color);break;
            case Style.Tag:
                Line(P(.07f,.54f),P(.55f,.08f),t,color);Line(P(.52f,.08f),P(.92f,.48f),t,color);
                Line(P(.91f,.46f),P(.45f,.92f),t,color);Line(P(.46f,.91f),P(.1f,.91f),t,color);
                Line(P(.1f,.92f),P(.09f,.53f),t,color);Ring(P(.29f,.725f),t,t,0,t);break;
            case Style.Fade:
                Quad(P(0,0),P(0,1),P(1,1),P(1,0),color,color,edge,edge);break;
            case Style.Shade:
                Quad(P(0,0),P(0,1),P(1,1),P(1,0),color,edge,edge,color);break;
            case Style.Orbit:
                Ring(c,w*.48f,h*.31f,12,2,41,218);
                Ring(P(.765f,.93f),4,4,0,7);break;
            case Style.World:
                Ring(c,w*.33f,h*.33f,0,t);
                Ring(c,w*.52f,h*.12f,27,t,116,305);break;
            case Style.Pilot:
                Ring(P(.5f,.69f),.185f*w,.185f*h,0,t);
                Ring(P(.5f,.095f),w*.355f,h*.31f,0,t,0,180);break;
            case Style.Gear:
                Ring(c,w*.155f,h*.155f,0,t);
                Ring(c,w*.329f,h*.329f,0,t);
                for(int i=0;i<8;i++){
                    Vector2 ray=new Vector2(Mathf.Sin(i*.785398f),Mathf.Cos(i*.785398f))*w;
                    Line(c+ray*.31f,c+ray*.456f,t*1.72f,color);
                }
                break;
            case Style.Spark:
                Line(P(.06f,.65f),P(.81f,.65f),t*1.5f,color);
                Line(P(.80f,.65f),P(.90f,.53f),t,color);
                Line(P(.90f,.53f),P(.35f,.48f),t,color);
                Line(P(.35f,.48f),P(.20f,.15f),t*1.85f,color);
                Line(P(.48f,.5f),P(.58f,.26f),t,color);
                Line(P(.44f,.755f),P(.71f,.755f),t,color);
                break;
            case Style.Forward:case Style.Back:
                bool left=shape==Style.Back;
                Line(P(left?.66f:.34f,.84f),P(left?.33f:.67f,.48f),t*1.55f,color);
                Line(P(left?.33f:.67f,.52f),P(left?.66f:.34f,.16f),t*1.55f,color);
                break;
            default:
                bool action=shape==Style.Play;
                float k=Mathf.Min((action?.19f:.108f)*h,.064f*w);
                var a=P(0,0)+Vector2.right*k;var b=P(0,1)-Vector2.up*k;var d=P(0,1)+Vector2.right*k;
                var e=P(1,1)-Vector2.right*k;var f=P(1,0)+Vector2.up*k;var g=P(1,0)-Vector2.right*k;
                var l=P(0,0)+Vector2.up*k;var m=P(1,1)-Vector2.up*k;
                Color32 bottom=action?new Color32(243,145,30,255):color;
                Color32 top=action?new Color32(255,221,126,255):color;
                Quad(a,d,e,g,bottom,top,top,bottom);Quad(l,b,d,a,bottom,top,top,bottom);
                Quad(g,e,m,f,bottom,top,top,bottom);
                float thick=action?3:borderWidth;
                Line(a,l,thick,edge);Line(l,b,thick,edge);Line(b,d,thick,edge);
                Line(d,e,thick,edge);Line(e,m,thick,edge);Line(m,f,thick,edge);
                Line(f,g,thick,edge);Line(g,a,thick,edge);
                break;
        }
    }
}
}
