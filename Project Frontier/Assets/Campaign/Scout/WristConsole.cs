namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Cutscene rig. One unit in the glass plane equals one screen height.
// Everything follows the director's unscaled animation, even while paused.
public sealed class WristConsole : MonoBehaviour
{
    static readonly int Contact=Shader.PropertyToID("_Contact");
    const float Distance=.46f;
    Camera lens;
    Transform arm, hand;
    Mesh leftMesh, rightMesh;
    Material finish;

    public static WristConsole Create(Camera viewing)
    {
        var obj=new GameObject("Recon / extraction link");
        obj.transform.SetParent(viewing.transform,false);
        var rig=obj.AddComponent<WristConsole>();
        rig.lens=viewing;
        int layer=0;
        while(layer<31 && (viewing.cullingMask & (1<<layer))==0)layer++;
        obj.layer=layer;
        var shader=Resources.Load<Shader>("FrontierWrist");
        rig.finish=new Material(shader){name="Extraction link / ceramic and glass"};
        var b=new Builder();
        b.LeftArm();
        rig.arm=rig.Part("Field terminal",b,out rig.leftMesh);
        b=new Builder();
        b.RightHand();
        rig.hand=rig.Part("Contact glove",b,out rig.rightMesh);
        rig.Pose(0,0,0);
        return rig;
    }

    Transform Part(string label,Builder b,out Mesh mesh)
    {
        var obj=new GameObject(label,typeof(MeshFilter),typeof(MeshRenderer));
        obj.layer=gameObject.layer;
        obj.transform.SetParent(transform,false);
        mesh=b.Bake(label);
        obj.GetComponent<MeshFilter>().sharedMesh=mesh;
        var r=obj.GetComponent<MeshRenderer>();
        r.sharedMaterial=finish;
        r.lightProbeUsage=LightProbeUsage.Off;
        r.reflectionProbeUsage=ReflectionProbeUsage.Off;
        r.shadowCastingMode=ShadowCastingMode.Off;
        r.receiveShadows=false;
        r.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        return obj.transform;
    }

    public void Pose(float raised,float touch,float confirm)
    {
        if(!lens || !finish)return;
        float rise=Mathf.Clamp01(raised);
        float tap=Mathf.Clamp01(touch);
        float ack=Mathf.Clamp01(confirm);
        float height=2*Distance*Mathf.Tan(lens.fieldOfView*Mathf.Deg2Rad*.5f);
        transform.localScale=Vector3.one*height;
        transform.localPosition=P(0,0,Distance);
        float low=1-rise, swing=Mathf.Sin(Mathf.PI*rise);
        arm.SetLocalPositionAndRotation(P(-.28f*low+.068f*swing,-1.34f*low+.067f*swing,.31f*low),
            Quaternion.Euler(34*low,-29*low,-32*low+7*swing));
        // Lead with the fingertip, hover a few centimetres above the glass,
        // then close the final gap along its normal. The pad is the pivot.
        float reach=Mathf.SmoothStep(0,1,Mathf.Clamp01(tap*1.27f));
        float hover=1-Mathf.SmoothStep(0,1,Mathf.InverseLerp(.6f,1,tap));
        float away=1-reach;
        hand.SetLocalPositionAndRotation(P(1.38f*away,-.72f*away+.056f*Mathf.Sin(reach*Mathf.PI),
            -.119f*hover-.095f*away),Quaternion.Euler(-9*hover,8*hover,-17*away+6*hover));
        hand.gameObject.SetActive(tap>.001f && rise>.01f);
        arm.gameObject.SetActive(rise>.001f);
        finish.SetVector(Contact,new Vector4(1-hover,ack,rise,0));
    }

    void OnDestroy()
    {
        if(leftMesh)Destroy(leftMesh);
        if(rightMesh)Destroy(rightMesh);
        if(finish)Destroy(finish);
    }

    static Vector3 P(float x,float y,float z)=>new Vector3(x,y,z);

    sealed class Builder
    {
        static readonly Color32 Cloth=new(183,167,143,10), Linen=new(211,199,177,10),
            Web=new(108,96,79,10), Hide=new(80,61,46,26), Rubber=new(34,37,42,29),
            Dark=new(29,40,52,124), Slate=new(70,87,102,124), Alloy=new(135,154,163,124),
            Ivory=new(221,215,196,89), Gold=new(240,150,56,95), Brass=new(179,111,50,128),
            Light=new(30,232,255,190), Amber=new(255,154,53,190), Glass=new(0,0,0,255);
        readonly List<Vector3> pos=new(17000);
        readonly List<Color32> tint=new(17000);
        readonly List<int> idx=new(24000);

        void V(Vector3 p,Color32 color) { pos.Add(p);tint.Add(color); }
        void Tri(int a,int b,int c) {idx.Add(a);idx.Add(b);idx.Add(c);}
        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 color)
        {
            int k=pos.Count;
            V(a,color);V(b,color);V(c,color);V(d,color);
            Tri(k,k+1,k+2);Tri(k,k+2,k+3);
        }

        // Hollow-looking beveled hardware and soft tapered fabric share the
        // same silhouette operation. Radius is measured perpendicular to axis.
        void Sleeve(Vector3 a,Vector3 b,float ra,float rb,Color32 paint,float flatten=1,int sides=14)
        {
            var axis=(b-a).normalized;
            var x=Vector3.Cross(Mathf.Abs(axis.z)>.94f?Vector3.up:Vector3.back,axis).normalized;
            var y=Vector3.Cross(axis,x)*flatten;
            var start=pos.Count;
            for(int i=0;i<sides;i++)
            {
                float angle=i*(2*Mathf.PI/sides);
                var radial=x*Mathf.Cos(angle)+y*Mathf.Sin(angle);
                V(a+radial*ra,paint);V(b+radial*rb,paint);
            }
            for(int i=0;i<sides;i++)
            {
                int n=start+i*2,m=start+((i+1)%sides)*2;
                Tri(n,m,m+1);Tri(n,m+1,n+1);
            }
            for(int i=0;i<2;i++)
            {
                int k=pos.Count;
                for(int j=0;j<sides;j++)V(pos[start+i+2*j],paint);
                for(int j=1;j<sides-1;j++)
                {
                    if(i==0)Tri(k,k+j+1,k+j);else Tri(k,k+j,k+j+1);
                }
            }
        }

        void Panel(float x,float y,float z,float width,float height,float depth,float cut,Color32 paint,float angle=0)
        {
            var center=P(x,y,z);
            var rot=Quaternion.AngleAxis(angle,Vector3.forward);
            float fillet=Mathf.Min(depth*.27f,cut*.5f);
            Vector3 Corner(int n,float inset,float level)
            {
                float w=width*.5f-inset,h=height*.5f-inset;
                int index=n&7;
                float signX=index==0||index>=5?1:-1;
                float signY=index<=2||index==7?1:-1;
                bool side=index==2||index==3||index==6||index==7;
                float c=cut-inset*.5f;
                return center+rot*P(signX*(side?w:w-c),signY*(side?h-c:h),level);
            }
            for(int i=0;i<8;i++)
            {
                float half=depth*.5f;
                var a=Corner(i,fillet,-half);
                var b=Corner(i+1,fillet,-half);
                var c=Corner(i+1,0,-half+fillet);
                var d=Corner(i,0,-half+fillet);
                Face(a,b,c,d,paint);
                Face(d,c,Corner(i+1,0,half),Corner(i,0,half),paint);
            }
            int top=pos.Count;
            for(int i=0;i<8;i++)V(Corner(i,fillet,-depth*.5f),paint);
            for(int i=1;i<7;i++)Tri(top,top+i+1,top+i);
        }

        void Bolt(float x,float y,float z,float radius)
        {
            Sleeve(P(x,y,z),P(x,y,z-.006f),radius*1.3f,radius*1.1f,Dark,1,10);
            Sleeve(P(x,y,z-.006f),P(x,y,z-.010f),radius,.84f*radius,Alloy,1,6);
            Panel(x,y,z-.011f,radius*1.1f,.003f,.002f,.001f,Rubber,26);
        }

        public void LeftArm()
        {
            // Sleeves run from the left elbow towards the upper right.
            Vector3 L(float t)=>P(t,t*.47f,.209f+.18f*Mathf.Abs(t));
            void Cuff(float a,float b,float ra,float rb,Color32 paint) =>
                Sleeve(L(a),L(b),ra,rb,paint,.76f,18);
            Cuff(-1.75f,-.46f,.355f,.265f,Cloth);
            for(int i=0;i<8;i++)
            {
                float t=-1.24f+i*.096f,r=.327f-i*.007f;
                Cuff(t,t+.078f,r*.98f,r+.011f,i%3==0?Linen:Cloth);
                Cuff(t+.078f,t+.096f,r+.011f,r-.008f,Web);
            }
            Cuff(-.69f,-.541f,.316f,.306f,Hide);
            Cuff(-.667f,-.566f,.321f,.314f,Gold);
            Cuff(-.637f,-.626f,.329f,.328f,Brass);
            Cuff(-.53f,-.366f,.305f,.273f,Linen);
            Cuff(-.43f,-.29f,.294f,.271f,Rubber);
            Cuff(-.406f,-.379f,.299f,.297f,Slate);
            Cuff(-.302f,.381f,.253f,.191f,Hide);
            for(int i=-1;i<=1;i+=2)
            {
                float t=i*.238f;
                Cuff(t-.083f,t+.083f,.267f,.248f,Dark);
                Cuff(t-.064f,t+.059f,.272f,.26f,Slate);
                Cuff(t-.036f,t+.013f,.278f,.268f,Rubber);
            }
            Cuff(.315f,.465f,.209f,.181f,Rubber);
            Cuff(.346f,.381f,.212f,.207f,Gold);
            Cuff(.388f,.457f,.207f,.195f,Slate);
            Cuff(.446f,.69f,.177f,.215f,Hide);
            Panel(.578f,.302f,.132f,.247f,.238f,.094f,.052f,Dark,21);
            Panel(.572f,.307f,.079f,.217f,.199f,.043f,.043f,Ivory,21);
            for(int i=0;i<3;i++)Panel(.55f+i*.03f,.301f+i*.011f,.051f,.014f,.111f,.016f,.005f,Slate,21);
            for(int j=0;j<4;j++)
            {
                var a=P(.591f-.042f*j,.144f+.088f*j,.274f);
                var b=a+P(.205f,.13f,.002f);
                var c=b+P(.085f,.029f,.117f);
                Sleeve(a,b,.055f,.05f,Rubber);
                Sleeve(b,c,.051f,.043f,Hide);
                Sleeve(c,c+P(-.036f,-.021f,.088f),.044f,.031f,Rubber);
                Sleeve(b-P(.063f,.04f,0),b,.056f,.056f,Slate);
            }
            Sleeve(P(.473f,.202f,.376f),P(.559f,.064f,.348f),.088f,.063f,Hide);
            Sleeve(P(.559f,.064f,.348f),P(.657f,.055f,.386f),.065f,.052f,Rubber);
            Sleeve(P(.657f,.055f,.386f),P(.71f,.071f,.415f),.053f,.031f,Slate);

            // Raised ceramic shoulders, metal gasket and a recessed black lens.
            Panel(0,0,.138f,.924f,.371f,.162f,.07f,Rubber);
            Panel(0,0,.076f,.965f,.357f,.103f,.061f,Slate);
            Panel(0,0,.04f,.904f,.329f,.056f,.041f,Dark);
            Panel(0,0,.024f,.815f,.266f,.044f,.031f,Alloy);
            Panel(0,0,.012f,.789f,.24f,.027f,.026f,Dark);
            Panel(0,0,.007f,.76f,.212f,.014f,.019f,Light);
            Panel(0,0,.003f,.751f,.205f,.012f,.017f,Glass);
            for(int s=-1;s<=1;s+=2)
            {
                Panel(s*.431f,0,.007f,.092f,.292f,.051f,.025f,Ivory);
                Panel(s*.445f,0,-.021f,.069f,.158f,.026f,.018f,Gold);
                Panel(s*.447f,0,-.034f,.036f,.128f,.012f,.009f,Dark);
                for(int k=-2;k<=2;k++)
                    Panel(s*.447f,.021f*k,-.041f,.018f,.012f,.005f,.003f,k==2?Amber:Light);
                for(int t=-1;t<=1;t+=2)
                {
                    Bolt(s*.434f,t*.108f,-.019f,.014f);
                    Panel(s*.303f,t*.147f,.005f,.213f,.054f,.033f,.016f,Ivory);
                    Panel(s*.297f,t*.148f,-.013f,.116f,.026f,.015f,.006f,Slate);
                    for(int j=-2;j<=2;j++)
                        Panel(s*.297f+j*.018f,t*.148f,-.021f,.008f,.017f,.005f,.003f,Dark,s*24);
                }
                Panel(0,s*.15f,.006f,.352f,.038f,.032f,.011f,Slate);
                Panel(0,s*.15f,-.011f,.238f,.019f,.008f,.005f,Dark);
                for(int j=-5;j<=5;j++)
                    Panel(j*.019f,s*.15f,-.017f,.012f,.009f,.004f,.003f,j==0?Amber:Light);
            }
        }

        public void RightHand()
        {
            // The dark pad lands at glass centre, three articulated sections
            // lead away from it. Leave a slim separation at the flex creases.
            var pad=P(.038f,.007f,-.044f);
            var dip=P(.13f,.017f,-.084f);
            var pip=P(.247f,-.006f,-.145f);
            var knuckle=P(.356f,-.091f,-.212f);
            Sleeve(P(.000f,0,-.012f),pad,.011f,.041f,Rubber);
            Sleeve(pad,dip,.041f,.046f,Rubber);
            Sleeve(dip,pip,.044f,.054f,Hide);
            Sleeve(pip,knuckle,.053f,.067f,Rubber);
            Sleeve(P(.098f,.012f,-.069f),P(.115f,.014f,-.076f),.046f,.048f,Brass);
            Sleeve(P(.129f,.017f,-.084f),P(.15f,.014f,-.095f),.048f,.048f,Dark);
            Sleeve(P(.224f,-.002f,-.133f),P(.253f,-.011f,-.149f),.057f,.058f,Dark);
            Sleeve(P(.291f,-.041f,-.172f),P(.335f,-.075f,-.199f),.063f,.068f,Slate);
            Panel(.077f,.013f,-.093f,.066f,.047f,.023f,.013f,Slate,5);
            Panel(.078f,.012f,-.106f,.034f,.009f,.006f,.003f,Light,5);
            Panel(.191f,.006f,-.149f,.083f,.064f,.032f,.018f,Ivory,-11);
            Panel(.189f,.006f,-.167f,.038f,.036f,.009f,.007f,Slate,-11);
            Panel(.188f,.006f,-.173f,.017f,.017f,.004f,.003f,Gold,-11);
            Panel(.301f,-.051f,-.232f,.092f,.064f,.034f,.018f,Slate,-35);
            Panel(.299f,-.049f,-.251f,.055f,.038f,.019f,.009f,Ivory,-35);
            for(int i=0;i<3;i++)
                Panel(.283f+i*.014f,-.038f-i*.01f,-.264f,.006f,.027f,.008f,.002f,Dark,-35);

            // Three folded fingers, broad thumb and segmented knuckle guards.
            for(int j=0;j<3;j++)
            {
                var a=P(.38f+.056f*j,-.153f-.067f*j,-.189f+.023f*j);
                var b=a+P(-.113f,-.011f,.017f);
                var c=b+P(-.049f,-.052f,.061f);
                var d=c+P(.083f,-.036f,.013f);
                Sleeve(a,b,.055f,.051f,Hide);
                Sleeve(b,c,.052f,.044f,Rubber);
                Sleeve(c,d,.044f,.034f,Hide);
                Sleeve(d,d+P(.05f,.012f,0),.035f,.023f,Rubber);
                Panel(b.x+.019f,b.y,b.z-.042f,.094f,.069f,.031f,.019f,Slate,11);
                Panel(b.x+.018f,b.y,b.z-.059f,.061f,.038f,.012f,.008f,Alloy,11);
            }
            Sleeve(P(.506f,-.123f,-.133f),P(.337f,-.053f,-.111f),.079f,.069f,Hide);
            Sleeve(P(.337f,-.053f,-.111f),P(.275f,-.087f,-.088f),.071f,.053f,Rubber);
            Sleeve(P(.36f,-.167f,-.166f),P(.56f,-.274f,-.203f),.153f,.175f,Hide,.59f);
            Panel(.456f,-.19f,-.258f,.254f,.273f,.086f,.061f,Dark,-27);
            Panel(.468f,-.196f,-.302f,.211f,.225f,.044f,.049f,Ivory,-27);
            Panel(.468f,-.196f,-.331f,.15f,.167f,.017f,.036f,Slate,-27);
            for(int j=-2;j<=2;j++)
            {
                float x=.468f+.012f*j,y=-.196f+.024f*j;
                Panel(x,y,-.342f,.085f,.011f,.008f,.004f,j==2?Amber:Dark,-27);
            }
            Bolt(.404f,-.244f,-.323f,.011f);
            Bolt(.512f,-.136f,-.323f,.011f);
            Sleeve(P(.549f,-.271f,-.185f),P(.727f,-.364f,-.207f),.171f,.196f,Rubber,.73f);
            Sleeve(P(.62f,-.309f,-.192f),P(.665f,-.333f,-.197f),.203f,.207f,Gold,.74f);
            Sleeve(P(.648f,-.324f,-.194f),P(.771f,-.385f,-.207f),.205f,.218f,Dark,.74f);
            Sleeve(P(.751f,-.375f,-.207f),P(1.34f,-.686f,-.32f),.23f,.289f,Linen,.73f);
        }

        public Mesh Bake(string name)
        {
            var m=new Mesh{name=name};
            m.SetVertices(pos);
            m.SetColors(tint);
            m.SetTriangles(idx,0);
            m.RecalculateNormals();
            m.UploadMeshData(true);
            return m;
        }
    }
}
}
