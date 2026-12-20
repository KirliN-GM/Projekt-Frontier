namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Each named group is one frustum-culled mesh sharing the same packed wear texture.
// Coordinates below are local to the desert. The machinery never runs an Update loop.
public sealed class DuneColony : MonoBehaviour
{
    Material metal;
    readonly List<Mesh> meshes = new List<Mesh>(16);

    public void Build()
    {
        if (metal) return;
        var shader = Resources.Load<Shader>("DuneMetal");
        if (!shader) throw new System.InvalidOperationException("Missing colony shader");
        metal = new Material(shader) {name="Oxidised alloy"};
        metal.SetTexture("_Wear", Resources.Load<Texture2D>("DuneMetalWear"));
        new Yard(this).Construct();
    }

    void OnDestroy()
    {
        foreach (var m in meshes) if (m) Destroy(m);
        if (metal) Destroy(metal);
    }

    sealed class Yard
    {
        readonly DuneColony site;
        readonly List<Vector3> pos = new List<Vector3>(12288), normal = new List<Vector3>(12288);
        readonly List<Vector2> uv = new List<Vector2>(12288);
        readonly List<Color32> tint = new List<Color32>(12288);
        readonly List<int> idx = new List<int>(20480);
        readonly Vector3[] rear = new Vector3[8], front = new Vector3[8];
        static readonly Vector3 X=Vector3.right, Y=Vector3.up, Z=Vector3.forward;
        static readonly Color32
            Dust = new Color32(209,191,160,255), Bone = new Color32(240,226,194,255),
            Tin = new Color32(141,142,134,255), Smoke = new Color32(92,99,104,255),
            Steel = new Color32(66,72,76,255), Graphite = new Color32(40,44,47,255),
            Dark = new Color32(22,27,30,255), Oxide = new Color32(137,63,38,255),
            Orange = new Color32(225,95,37,255), Yellow = new Color32(254,165,44,255),
            Stripe = new Color32(247,164,43,168), Glass = new Color32(23,89,108,96),
            Cyan = new Color32(20,224,234,32), Red = new Color32(252,53,22,32),
            Bulb = new Color32(249,183,87,32), Black = new Color32(8,7,9,0);
        Vector3 origin;
        Quaternion frame;
        float heading;
        static Vector3 P(float x,float y,float z) => new Vector3(x,y,z);
        static Quaternion Ry(float a) => Quaternion.Euler(0,a,0);
        static float Lane(float z) => DuneWorld.Center(z);

        internal Yard(DuneColony owner) => site=owner;

        void At(float x,float z,float yaw=0,float roll=0,float pitch=0,float height=0)
        {
            origin=P(x,height+KhepriRoute.Floor(z),z);
            heading=yaw;
            frame=Quaternion.Euler(pitch,yaw,roll);
        }

        void Park(float x,float z,float yaw)
        {
            At(x,z,yaw);
            float pitch=Mathf.Atan((KhepriRoute.Floor(z-1.6f)-KhepriRoute.Floor(z+1.6f))/3.2f)*Mathf.Rad2Deg;
            frame=Quaternion.Euler(pitch,0,0)*frame;
        }

        void Block(float rx,float rz,float h,float x=0,float z=0)
        {
            var p=origin+Ry(heading)*P(x,0,z);
            DuneWorld.Block(p.x,p.z,rx,rz,h,heading);
        }

        void Bake(string name)
        {
            var m = new Mesh {name=name};
            if(pos.Count>65534) m.indexFormat=IndexFormat.UInt32;
            m.SetVertices(pos);
            m.SetNormals(normal);
            m.SetUVs(0,uv);
            m.SetColors(tint);
            m.SetTriangles(idx,0,true);
            m.UploadMeshData(true);
            site.meshes.Add(m);
            var piece=new GameObject(name,typeof(MeshFilter),typeof(MeshRenderer));
            piece.transform.SetParent(site.transform,false);
            piece.GetComponent<MeshFilter>().sharedMesh=m;
            var r=piece.GetComponent<MeshRenderer>();
            r.sharedMaterial=site.metal;
            r.lightProbeUsage=LightProbeUsage.Off;
            r.reflectionProbeUsage=ReflectionProbeUsage.Off;
            r.shadowCastingMode=ShadowCastingMode.Off;
            r.receiveShadows=false;
            idx.Clear(); pos.Clear(); tint.Clear(); normal.Clear(); uv.Clear();
        }

        // Planar projection per face in metres, including inclined bevels and broken parts.
        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 paint,bool tri=false)
        {
            var n=Vector3.Cross(b-a,c-a).normalized;
            var axis=Mathf.Abs(n.y)>.85f ? Vector3.Cross(n,Z).normalized : Vector3.Cross(Y,n).normalized;
            axis*=.322f;
            var side=Vector3.Cross(n,axis);
            var wn=frame*n;
            int k=pos.Count;
            Append(a);Append(b);Append(c);
            idx.Add(k);idx.Add(k+1);idx.Add(k+2);
            if(!tri)
            {
                Append(d);
                idx.Add(k+2);idx.Add(k+3);idx.Add(k);
            }

            void Append(Vector3 point)
            {
                pos.Add(origin+frame*point);
                normal.Add(wn);
                uv.Add(new Vector2(Vector3.Dot(point,axis)+.17f,Vector3.Dot(point,side)+.374f));
                tint.Add(paint);
            }
        }

        void Bar(Vector3 p,Vector3 u,Vector3 v,Vector3 w,Color32 paint)
        {
            var a=p-u-v-w; var b=p+u-v-w; var c=p+u+v-w; var d=p-u+v-w;
            var e=p-u-v+w; var f=p+u-v+w; var g=p+u+v+w; var h=p-u+v+w;
            Face(d,c,b,a,paint);Face(e,f,g,h,paint);
            Face(a,b,f,e,paint);Face(b,c,g,f,paint);
            Face(c,d,h,g,paint);Face(d,a,e,h,paint);
        }
        void Box(Vector3 p,Vector3 size,Color32 paint) =>
            Bar(p,X*(size.x*.5f),Y*(size.y*.5f),Z*(size.z*.5f),paint);
        void Box(Vector3 p,Vector3 size,Color32 paint,Quaternion r) =>
            Bar(p,r*X*(size.x*.5f),r*Y*(size.y*.5f),r*Z*(size.z*.5f),paint);
        void Beam(Vector3 a,Vector3 b,float width,Color32 paint)
        {
            var w=(b-a).normalized;
            var u=Vector3.Cross(Mathf.Abs(w.y)>.85f?Z:Y,w).normalized*(width*.5f);
            Bar((a+b)*.5f,u,Vector3.Cross(w,u),(b-a)*.5f,paint);
        }

        // Two chamfered cross-sections, useful for fuselages and pressurised habitats.
        void Wedge(Vector3 a,float x0,float y0,Vector3 b,float x1,float y1,Color32 paint,float bevel=.38f)
        {
            Profile(rear,a,x0,y0);
            Profile(front,b,x1,y1);
            for(int i=0;i<8;i++)
            {
                int j=(i+1)&7;
                Face(rear[i],rear[j],front[j],front[i],paint);
            }
            for(int i=1;i<7;i++)
            {
                Face(rear[0],rear[i+1],rear[i],default,paint,true);
                Face(front[0],front[i],front[i+1],default,paint,true);
            }
            void Profile(Vector3[] f,Vector3 p,float x,float y)
            {
                float e=Mathf.Min(x,y)*bevel;
                f[0]=p+P(x,-y+e,0); f[1]=p+P(x,y-e,0);
                f[2]=p+P(x-e,y,0); f[3]=p+P(-x+e,y,0);
                f[4]=p+P(-x,y-e,0); f[5]=p+P(-x,-y+e,0);
                f[6]=p+P(-x+e,-y,0); f[7]=p+P(x-e,-y,0);
            }
        }

        void Tube(Vector3 a,Vector3 b,float r,float end,Color32 paint,int count=10,bool cap=true,bool inward=false)
        {
            var w=(b-a).normalized;
            var u=Vector3.Cross(Mathf.Abs(w.y)>.8f?Z:Y,w).normalized;
            var v=Vector3.Cross(w,u);
            Vector3 radial=u;
            float angle=2*Mathf.PI/count, c=Mathf.Cos(angle), s=Mathf.Sin(angle);
            Vector3 radialStep=v;
            for(int i=0;i<count;i++)
            {
                var next=i==count-1 ? u : radial*c+radialStep*s;
                radialStep=radialStep*c-radial*s;
                var p=a+radial*r;var q=a+next*r;
                var m=b+radial*end;var n=b+next*end;
                if(inward) Face(m,n,q,p,paint);
                else Face(p,q,n,m,paint);
                if(cap)
                {
                    Face(a,q,p,default,paint,true);
                    Face(b,m,n,default,paint,true);
                }
                radial=next;
            }
        }
        void Drum(float y,float height,float r,Color32 paint,int count=16) =>
            Tube(P(0,y,0),P(0,y+height,0),r,r,paint,count);
        void Pipe(Vector3 a,Vector3 b,float r,Color32 paint,int count=7) => Tube(a,b,r,r,paint,count,false);

        void Cable(Vector3 a,Vector3 b,float sag,float thickness=.033f)
        {
            var from=a;
            for(int i=1;i<=8;i++)
            {
                float t=.125f*i;
                var to=Vector3.Lerp(a,b,t)-Y*(4*sag*t*(1-t));
                Pipe(from,to,thickness,Graphite,4);
                from=to;
            }
        }

        void Beacon(Vector3 basePoint,float size=1)
        {
            var top=basePoint+Y*size;
            Tube(basePoint,top,.09f,.048f,Tin,6,false);
            Tube(top-Y*.08f,top+Y*.165f,.107f,.097f,Red,6);
        }

        void Panels(Vector3 p,int count,float dx,float width,float depth,Color32 paint)
        {
            for(int i=0;i<count;i++)
                Box(p+X*((i-(count-1)*.5f)*dx),P(width,.07f,depth),paint);
        }


        // Split-hull survey skiff. The starboard nacelle has torn loose and the
        // access panel lies open beside the exposed power conduits.
        void Skiff()
        {
            At(-8,10,152,8,7,.04f);
            Block(2.84f,4.32f,2.4f,0,-.96f);
            Block(1.48f,1.56f,1.3f,0,4.56f);
            Wedge(P(0,1.21f,-4.75f),1.81f,.85f,P(0,1.16f,-.5f),2.02f,.98f,Steel);
            Wedge(P(0,1.16f,-.49f),2.02f,.98f,P(0,.82f,5.46f),.61f,.48f,Dust);
            Wedge(P(0,1.43f,-4.67f),1.6f,.63f,P(0,1.54f,-.65f),1.76f,.87f,Tin);
            Wedge(P(0,1.5f,4.92f),.83f,.2f,P(0,1.08f,6.12f),.58f,.17f,Smoke);
            Wedge(P(0,2.01f,-.45f),1.36f,.56f,P(0,1.78f,2.8f),.84f,.26f,Graphite);
            Wedge(P(0,2.32f,-.61f),1.3f,.46f,P(0,2,1.2f),1.16f,.48f,Bone);
            Wedge(P(0,2.17f,1.12f),1.06f,.34f,P(0,1.83f,2.73f),.82f,.24f,Glass);
            Wedge(P(0,1.84f,2.69f),.86f,.26f,P(0,1.72f,2.92f),.8f,.21f,Smoke);
            Beam(P(0,2.53f,1.1f),P(0,2.09f,2.73f),.08f,Tin);
            Wedge(P(0,1.62f,3.04f),.38f,.19f,P(0,1.33f,5.79f),.34f,.09f,Orange);
            Box(P(0,1.21f,5.62f),P(.76f,.11f,.15f),Graphite);
            Box(P(0,2.12f,-2.61f),P(1.58f,.73f,3.67f),Smoke);
            Panels(P(0,2.5f,-3.01f),8,.173f,.115f,2.14f,Graphite);
            for(int j=0;j<4;j++) Box(P(0,2.57f,-3.94f+j*.52f),P(1.66f,.09f,.09f),Tin);
            Tube(P(0,2.54f,-1.37f),P(0,2.72f,-1.37f),.71f,.64f,Graphite,12);
            Tube(P(0,2.72f,-1.37f),P(0,2.77f,-1.37f),.49f,.5f,Yellow,12);
            Box(P(0,2.79f,-1.37f),P(.69f,.04f,.1f),Steel);
            for(int s=-1;s<=1;s+=2)
            {
                Beam(P(s*1.05f,2.48f,1.16f),P(s*.81f,2.05f,2.74f),.105f,Steel);
                Beam(P(s*1.7f,1.83f,-.43f),P(s*.63f,1.21f,6.01f),.24f,Graphite);
                Beam(P(s*1.59f,1.9f,-.36f),P(s*.72f,1.35f,4.63f),.185f,Bone);
                Beam(P(s*1.84f,1.27f,-.4f),P(s*.74f,.79f,6.3f),.29f,Smoke);
                Box(P(s*.49f,1.12f,6.09f),P(.12f,.1f,.09f),Red);
                Wedge(P(s*1.78f,1.3f,-3.34f),1.45f,.34f,P(s*1.59f,1.23f,1.29f),.76f,.21f,Tin);
                for(int t=0;t<3;t++)
                {
                    float x=s*(.88f+.22f*t);
                    Pipe(P(x,2.19f,-4.5f),P(x,2.27f,-.85f),.082f,t==2?Oxide:Steel);
                    for(int i=0;i<3;i++)
                        Box(P(x,2.23f,-4.07f+i*1.3f),P(.23f,.22f,.13f),Dust);
                }
                float px=2.49f*s;
                float dy=s>0?-.47f:0;
                Wedge(P(px,1.24f+dy,-4.32f),.85f,.88f,P(px,1.42f+dy,-1.26f),.83f,.84f,Bone,.64f);
                Wedge(P(px,1.42f+dy,-1.28f),.87f,.88f,P(px,1.34f+dy,-.66f),.81f,.77f,Orange,.64f);
                Wedge(P(px,1.34f+dy,-.68f),.8f,.77f,P(px*.87f,1.25f+dy,1.4f),.42f,.41f,Smoke,.64f);
                var axis=P(px,1.2f+dy,-4.23f);
                Tube(axis-Z*1.02f,axis,.72f,.89f,Steel,12);
                Tube(axis-Z*1.39f,axis-Z*.98f,.7f,.63f,Tin,12);
                Tube(axis-Z*1.4f,axis-Z*1.39f,.55f,.52f,Dark,12);
                Tube(axis-Z*1.02f,axis-Z*.91f,.74f,.74f,Orange,12);
                Box(P(px,2.22f+dy,-2.87f),P(.69f,.18f,2.51f),Steel);
                for(int i=0;i<11;i++)
                    Box(P(px,2.36f+dy,-3.84f+i*.192f),P(.56f,.051f,.115f),i==0?Yellow:Smoke);
                if (s<0)
                {
                    Wedge(P(-3.01f,2.26f,-4.12f),.10f,1.66f,P(-3.01f,1.86f,-1.65f),.12f,.66f,Smoke);
                    Wedge(P(-3.013f,3.12f,-4.18f),.11f,.65f,P(-3.02f,2.32f,-1.71f),.11f,.12f,Orange);
                    Beam(P(-3.02f,3.96f,-4.32f),P(-3.02f,2.49f,-1.6f),.141f,Dust);
                }
                else
                {
                    Wedge(P(4.3f,1.01f,-3.46f),1.09f,.13f,P(3.21f,1.21f,-.94f),.41f,.112f,Oxide);
                    Beam(P(3.44f,1.06f,-2.38f),P(4.89f,.91f,-3.12f),.142f,Graphite);
                    Cable(P(1.51f,2.14f,-1.29f),P(3.37f,1.49f,-3.32f),1.17f,.065f);
                }
            }

            At(-5.3f,4.27f,-25,0,7);
            Wedge(P(-.38f,.16f,-.63f),.86f,.078f,P(.28f,.22f,.66f),.51f,.078f,Tin);
            Box(P(0,.32f,.33f),P(1.17f,.09f,.16f),Orange);
            DuneWorld.Shade(-5.3f,4.27f,1,.6f,.16f,-25);
        }

        // Two articulated axles and one trailing axle carry a utility rig.
        void Rover(float x,float z,float yaw,Color32 livery,bool hauler)
        {
            Park(x,z,yaw);
            Block(1.53f,2.46f,2.04f);
            Wedge(P(0,.74f,-2.42f),1.14f,.38f,P(0,.76f,2.39f),1.08f,.36f,Steel);
            Wedge(P(0,1.12f,-2.27f),1.29f,.31f,P(0,1.11f,2.5f),1.19f,.29f,livery);
            Wedge(P(0,1.67f,.54f),1.06f,.69f,P(0,1.46f,2.36f),.92f,.37f,Dust);
            Wedge(P(0,1.87f,1.02f),1.05f,.4f,P(0,1.64f,2.31f),.93f,.25f,Glass);
            Wedge(P(0,2.11f,.21f),1.18f,.34f,P(0,2.1f,1.36f),1.15f,.12f,Steel);
            Box(P(0,2.48f,.64f),P(1.91f,.12f,.97f),livery);
            Beam(P(0,2.21f,1.31f),P(0,1.83f,2.37f),.077f,Tin);
            Box(P(0,1.11f,2.51f),P(1.23f,.41f,.13f),Dark);
            for(int i=0;i<5;i++) Box(P(0,.96f+.079f*i,2.6f),P(1.11f,.036f,.07f),Smoke);
            Box(P(0,1.14f,-2.38f),P(1.53f,.31f,.16f),Stripe);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(s*.89f,1.16f,2.48f),P(.35f,.2f,.19f),Bulb);
                Box(P(s*.94f,1.22f,-2.37f),P(.28f,.17f,.17f),Oxide);
                Beam(P(s*.95f,2.26f,1.28f),P(s*.86f,1.88f,2.28f),.085f,Tin);
                Box(P(s*1.31f,1.31f,-.06f),P(.55f,.22f,4.59f),Tin);
                Box(P(s*1.31f,1.45f,-1.02f),P(.4f,.12f,1.39f),Steel);
                for(int j=0;j<3;j++)
                {
                    float dz=-1.67f+1.67f*j;
                    var axle=P(s*1.18f,.596f,dz);
                    Tube(axle-X*(s*.29f),axle+X*(s*.36f),.61f,.61f,Graphite,12);
                    Tube(axle+X*(s*.36f),axle+X*(s*.41f),.46f,.38f,Steel,10);
                    Tube(axle+X*(s*.41f),axle+X*(s*.45f),.24f,.2f,livery,8);
                    for(int k=0;k<12;k++)
                    {
                        var r=Quaternion.AngleAxis(30*k+15,X);
                        Box(axle+r*Y*.593f,P(.66f,.085f,.154f),Dark,r);
                    }
                }
            }
            if (hauler)
            {
                var a=P(0,2.01f,-2.16f);var b=P(0,2.01f,-.02f);
                Tube(a,b,.86f,.86f,Dust,12);
                Tube(a-Z*.24f,a,.58f,.85f,Smoke,12);
                for(int i=0;i<3;i++)
                    Tube(a+Z*(.12f+.85f*i),a+Z*(.28f+.85f*i),.899f,.899f,i==1?Orange:Steel,12,false);
                Tube(a+Z*1.01f+Y*.77f,a+Z*1.01f+Y*1.11f,.31f,.26f,Steel,8);
            }
            else
            {
                Box(P(0,1.72f,-1.07f),P(1.85f,.84f,2.21f),Steel);
                for(int i=0;i<5;i++) Box(P(0,2.15f,-1.99f+i*.43f),P(1.8f,.15f,.29f),Smoke);
                for(int s=-1;s<=1;s+=2)
                {
                    Beam(P(s*.81f,1.86f,-1.97f),P(s*.81f,2.79f,-.49f),.24f,livery);
                    Beam(P(s*.81f,2.79f,-.49f),P(s*.81f,2.52f,-2.37f),.21f,Dust);
                }
                Box(P(0,2.44f,-2.33f),P(1.85f,.42f,.4f),Stripe);
            }
            Beacon(P(.83f,2.38f,.42f),hauler?.68f:1.55f);
        }


        void Canister(float x,float z,float yaw,Color32 paint,bool open=false)
        {
            Park(x,z,yaw);
            Block(1.3f,2.1f,2.31f);
            Wedge(P(0,1.14f,-2),1.22f,1.18f,P(0,1.14f,2),1.22f,1.18f,paint,.17f);
            for (int s=-1;s<=1;s+=2)
            {
                for(int k=0;k<8;k++)
                    Box(P(1.24f*s,1.16f,-1.7f+k*.48f),P(.07f,1.91f,.22f),paint);
                for (int j=-1;j<=1;j+=2)
                {
                    Box(P(1.11f*s,1.19f,j*1.94f),P(.28f,2.39f,.17f),Steel);
                    Box(P(1.13f*s,1.17f+j*1.13f,0),P(.28f,.22f,3.98f),Smoke);
                }
                Box(P(0,1.14f,s*2.013f),P(1.94f,2.06f,.06f),s<0&&open ? Dark : Smoke);
                Box(P(0,2.21f,s*2.06f),P(2.16f,.19f,.11f),Stripe);
                Box(P(s*.5f,1.1f,2.07f),P(.9f,1.88f,.1f),paint);
                Box(P(s*.32f,1.1f,2.17f),P(.067f,1.95f,.06f),Steel);
                if(open)
                {
                    Box(P(1.28f*s,1.39f,-1.84f),P(.54f,1.76f,.76f),Steel,Ry(25*s));
                    Box(P(s*.89f,1.14f,-2.14f),P(.23f,2.03f,.38f),Graphite);
                }
                else Box(P(s*.41f,1.24f,-2.076f),P(.67f,.14f,.08f),Dust);
            }
            Panels(P(0,2.341f,0),8,.23f,.12f,3.67f,paint);
        }

        void Silo(float x,float z,float r,float h,Color32 livery)
        {
            At(x,z);
            Block(r*.94f,r*.94f,h);
            Drum(-.3f,.62f,r*1.14f,Steel);
            Tube(Y*.26f,Y*.88f,r*1.085f,r,livery,16,false);
            Drum(.84f,h-1.42f,r,Tin);
            Drum(1.02f,.27f,r*1.015f,Graphite);
            Drum(h*.58f,.75f,r*1.012f,livery);
            Drum(h*.58f+.83f,.14f,r*1.011f,Dust);
            Drum(h-.85f,.25f,r*1.07f,Steel);
            Tube(Y*(h-.62f),Y*h,r*1.019f,r*.79f,Dust,16);
            Drum(h,.17f,r*.49f,Graphite);
            Drum(h+.17f,.11f,r*.41f,livery);
            for(int i=0;i<8;i++)
            {
                var outwards=Ry(45*i+22.5f)*Z;
                Beam(outwards*(r*1.03f)+Y*.17f,outwards*(r*1.03f)+Y*1.54f,.24f,Smoke);
                Beam(outwards*(r*1.015f)+Y*(h-.66f),outwards*(r*.69f)+Y*h,.107f,Steel);
                Box(outwards*r+Y*(h-.67f),P(.39f,.16f,.25f),i==1?Cyan:Yellow,Ry(45*i+22.5f));
            }
            for(int s=-1;s<=1;s+=2)
            {
                var a=P(s*.29f,.08f,-r-.14f);
                Pipe(a,a+Y*(h+.56f),.055f,Dark,5);
                Pipe(a+Y*(h+.56f),a+Y*(h+.56f)+Z*.5f,.055f,Dark,5);
                Pipe(a+Y*(h+.56f)+Z*.5f,a+Y*h+Z*.5f,.055f,Dark,5);
                var b=P(s*(r+.18f),.08f,0);
                Pipe(b,b+Y*(h-.34f),.139f,Smoke);
                Pipe(b+Y*(h-.34f),b+Y*(h-.34f)-X*s*.55f,.143f,Orange);
                for(int i=0;i<3;i++)
                    Box(b+Y*(1.15f+i*.32f*h),P(.4f,.12f,.4f),Graphite);
            }
            for (float j=.27f;j<h+.14f;j+=.36f)
                Box(P(0,j,-r-.14f),P(.65f,.06f,.06f),Tin);
            Beacon(P(.3f,h,r*.7f));
        }

        // Parabolic dish with a separate rear shell and three collector stays.
        void Dish(Vector3 foot,float yaw,float radius)
        {
            Tube(foot,foot+Y*1.71f,.49f,.31f,Smoke,10);
            var centre=foot+Y*1.72f;
            var pivot=Ry(yaw)*Quaternion.Euler(37,0,0);
            var axis=pivot*Vector3.back;
            var edge=centre+axis*(.39f*radius);
            Tube(edge,centre,radius,.16f*radius,Bone,20,false,true);
            Tube(centre-axis*.15f,edge,.24f*radius,radius,Tin,20,false);
            Tube(centre+axis*.02f,centre+axis*.14f,radius*.23f,radius*.17f,Steel,10);
            var focus=centre+axis*(radius*.95f);
            for(int i=0;i<12;i++)
            {
                var spoke=pivot*Quaternion.AngleAxis(i*30,Z)*Y;
                Beam(edge+spoke*(.99f*radius),centre+spoke*(.21f*radius)-axis*.14f,.048f,Smoke);
                if(i%4==0)
                    Pipe(edge+spoke*radius,focus,.045f,Steel,5);
            }
            Tube(focus-axis*.21f,focus+axis*.19f,.16f,.125f,Orange,8);
            Tube(focus+axis*.19f,focus+axis*.235f,.096f,.086f,Cyan,8);
        }

        void Relay(float x,float z,float h,float yaw,bool radio=false)
        {
            At(x,z,yaw);
            Block(1.59f,1.59f,h);
            Drum(-1f,1.6f,1.86f,Steel,8);
            Tube(Y*.55f,Y*1.89f,1.66f,1.29f,Smoke,8);
            Drum(1.38f,.34f,1.5f,Stripe,8);
            Drum(1.86f,.29f,1.46f,Graphite,8);
            const int tiers=4;
            for(int j=0;j<4;j++)
            {
                var side=Ry(j*90);
                var a=side*P(1.02f,1.92f,1.02f);
                var b=side*P(.53f,h,.53f);
                Beam(a,b,.15f,j<2 ? Oxide : Tin);
                for(int t=0;t<tiers;t++)
                {
                    var q=Vector3.Lerp(a,b,t*.25f);
                    var next=Vector3.Lerp(a,b,(t+1)*.25f);
                    Beam(q,Ry(90)*q,.099f,Steel);
                    if(((t+j)&1)==0) Beam(q,Ry(90)*next,.084f,Tin);
                    else Beam(Ry(90)*q,next,.084f,Smoke);
                }
            }
            Tube(Y*1.95f,Y*h,.37f,.2f,Steel,8);
            Box(Y*(h-.31f),P(2.08f,.23f,2.08f),Orange);
            Box(Y*h,P(2.46f,.42f,2.46f),Smoke);
            if(radio) Dish(Y*h,yaw+12,1.92f);
            else
            {
                Drum(h+.2f,.86f,.85f,Cyan,8);
                Drum(h+1.06f,.11f,1.01f,Steel,8);
                Drum(h+1.17f,.37f,.72f,Dust,8);
                for(int i=0;i<4;i++)
                {
                    var angle=Ry(i*90);
                    Box(angle*P(.69f,h+.64f,.69f),P(.12f,1.13f,.12f),Steel);
                    Box(angle*P(0,h-.84f,1.2f),P(1.36f,.25f,.19f),Bulb,angle);
                }
                Beacon(Y*(h+1.54f),1.2f);
            }
            for(int j=-1;j<=1;j+=2)
            {
                Box(P(j*1.21f,h*.69f,.06f),P(.36f,2.03f,.56f),j==1 ? Dust : Yellow);
                Beam(P(j*1.21f,h*.64f,.06f),P(j*.26f,h*.64f,.06f),.14f,Steel);
                Beacon(P(j*.94f,h,.94f),j<0 ? 1.16f : 2.71f);
            }
        }

        void Number(Vector3 p,int digit,float scale)
        {
            const int segments=7;
            int bits = digit==7?7:digit==4?102:digit==2?91:digit==3?79:digit==5?109:digit==6?125:digit==8?127:63;
            for(int i=0;i<segments;i++)
            {
                if((bits & (1<<i))==0) continue;
                bool bar=i==0 || i==3 || i==6;
                float px=bar ? 0 : i<3?.299f:-.299f;
                float py=i==6?0:i==0?.62f:i==3?-.62f:i==1||i==5?.31f:-.31f;
                Box(p+P(px,py,0)*scale, (bar?P(.665f,.112f,.035f):P(.112f,.583f,.035f))*scale,Bone);
            }
        }

        void Habitat(float x,float z,float yaw,Color32 stripe,int serial,bool relay=false)
        {
            At(x,z,yaw);
            Block(3.92f,3.48f,5.94f);
            Wedge(P(0,1.13f,-3.18f),4.09f,1.31f,P(0,1.13f,3.16f),4.09f,1.31f,Steel);
            Wedge(P(0,3.31f,-3.22f),3.94f,2.63f,P(0,3.31f,3.22f),3.94f,2.63f,Dust,.42f);
            Wedge(P(0,3.18f,-3.32f),3.79f,2.59f,P(0,3.18f,-3.19f),3.79f,2.59f,Tin);
            Wedge(P(0,3.37f,3.20f),3.78f,2.41f,P(0,3.37f,3.39f),3.78f,2.41f,Smoke);
            Box(P(0,2.16f,-3.38f),P(3.51f,4.23f,.4f),Graphite);
            Box(P(0,3.82f,-3.78f),P(4.21f,.31f,1.54f),Steel);
            Box(P(0,3.51f,-3.63f),P(2.03f,.13f,.165f),Cyan);
            Box(P(0,3.77f,-4.57f),P(3.68f,.19f,.09f),Stripe);
            Box(P(0,4.59f,-3.38f),P(6.6f,.68f,.3f),Steel);
            Box(P(0,4.59f,3.44f),P(6.6f,.68f,.27f),Graphite);
            for(int i=-2;i<=2;i++)
            {
                Box(P(i*1.25f,4.62f,-3.557f),P(1.1f,.45f,.13f),Glass);
                Box(P(i*1.25f,4.62f,3.589f),P(1.07f,.45f,.17f),i==-2?Bulb:Glass);
            }
            Box(P(2.58f,2.82f,-3.45f),P(1.35f,2.06f,.36f),stripe);
            Number(P(2.58f,2.9f,-3.66f),serial,1.05f);
            Box(P(-2.51f,2.29f,-3.44f),P(1.34f,1.58f,.34f),Graphite);
            for(int i=0;i<7;i++)
                Box(P(-2.51f,1.69f+.18f*i,-3.62f),P(1.12f,.09f,.11f),Tin);
            for (int s=-1;s<=1;s+=2)
            {
                Box(P(s*.73f,1.61f,-3.614f),P(1.39f,3.11f,.11f),Smoke);
                Box(P(s*.73f,2.28f,-3.71f),P(.96f,.53f,.11f),Dark);
                Box(P(s*.73f,.97f,-3.71f),P(1.36f,.33f,.08f),stripe);
                Box(P(s*1.71f,1.91f,-3.82f),P(.41f,4.05f,.43f),Steel);
                Box(P(s*1.72f,2.53f,-4.064f),P(.11f,.87f,.11f),Bulb);
                Box(P(s*3.93f,2.53f,0),P(.31f,.68f,6.42f),stripe);
                Box(P(s*3.94f,3.85f,0),P(.32f,.71f,5.78f),Glass);
                for(int t=-1;t<=1;t++)
                {
                    var strutX=4.36f*s;
                    Box(P(strutX,.42f,t*2.68f),P(1.06f,.97f,.88f),Graphite);
                    Beam(P(strutX,.5f,t*2.68f),P(3.95f*s,4.75f,t*2.68f),.46f,Smoke);
                    Beam(P(3.95f*s,4.75f,t*2.68f),P(2.8f*s,6.01f,t*2.68f),.44f,Steel);
                    Box(P(strutX,1.12f,t*2.68f),P(.62f,.34f,.78f),Yellow);
                }
                Block(.49f,2.99f,3.51f,s*4.25f);
                Box(P(2.71f*s,6.07f,0),P(.46f,.39f,5.94f),Steel);
                Pipe(P(1.98f*s,6.34f,-2.73f),P(1.98f*s,6.34f,2.76f),.17f,Oxide);
                Pipe(P(1.98f*s,6.34f,2.76f),P(1.98f*s,4.21f,3.59f),.17f,Oxide);
                Pipe(P(1.98f*s,4.21f,3.59f),P(1.98f*s,.38f,3.59f),.17f,Oxide);
            }
            Block(1.94f,.35f,3.4f,0,-3.78f);
            Box(P(0,6.17f,1.06f),P(3.17f,.5f,2.93f),Graphite);
            Panels(P(0,6.43f,1.16f),12,.238f,.139f,2.34f,Tin);
            Box(P(0,6.16f,-1.71f),P(3.17f,.36f,1.66f),stripe);
            if (relay) Dish(P(0,6.34f,1.14f),-yaw-36,2.21f);
            Beacon(P(-2.48f,6.22f,-2.49f),1.44f);
        }


        void Headframe(float x,float z)
        {
            At(x,z);
            Block(4.45f,4.45f,1.88f);
            Block(2.42f,5.29f,1.21f);Block(5.29f,2.42f,1.21f);
            Drum(.022f,.045f,3.55f,Black,32);

            // The concentric lift guides step inward to an unlit throat just above
            // the sand. No cut in the ground mesh or invisible fall volume is needed.
            void Rim(float y,float a,float h,float b,Color32 tint) =>
                Tube(Y*y,Y*h,a,b,tint,32,false,h<y);
            Rim(-.13f,5.14f,.38f,5.14f,Smoke);
            Rim(.38f,5.14f,.56f,4.83f,Tin);
            Rim(.56f,4.83f,.578f,3.97f,Steel);
            Rim(.578f,3.97f,1.59f,3.39f,Smoke);
            Rim(1.59f,3.39f,1.65f,3.1f,Yellow);
            Rim(1.65f,3.1f,1.649f,2.69f,Steel);
            Rim(1.649f,2.69f,1.27f,2.63f,Graphite);
            Rim(1.27f,2.63f,1.221f,2.41f,Oxide);
            Rim(1.221f,2.41f,.75f,2.39f,Dark);
            Rim(.75f,2.39f,.724f,2.23f,Graphite);
            Rim(.724f,2.23f,.061f,2.22f,Black);
            for (int i=0;i<16;i++)
            {
                var a=Ry(i*22.5f);
                Box(a*P(0,.63f,4.47f),P(1.63f,.19f,.81f),i%4==0 ? Stripe : Dust,a);
                Box(a*P(0,1.74f,3.16f),P(.96f,.23f,.71f),i%2==0?Smoke:Graphite,a);
                Box(a*P(0,1.86f,3.16f),P(.47f,.035f,.09f),i%2==0?Red:Yellow,a);
                if (i%2==0)
                {
                    Box(a*P(0,.61f,4.21f),P(1.36f,1.21f,2.21f),Steel,a);
                    Box(a*P(0,1.36f,4.12f),P(1.01f,.31f,1.62f),Tin,a);
                    Box(a*P(0,1.59f,3.95f),P(.76f,.27f,.88f),Orange,a);
                    Box(a*P(0,1.63f,4.57f),P(.61f,.07f,.1f),Bulb,a);
                }
            }

            // Counterweighted ore crane on the far side.
            var foot=P(.8f,0,6.42f);
            Block(1.28f,1.29f,7.37f,foot.x,foot.z);
            Tube(foot,foot+Y*1.41f,1.49f,1.1f,Steel,10);
            Tube(foot+Y*1.41f,foot+Y*7.42f,.96f,.67f,Yellow,10);
            Tube(foot+Y*7.26f,foot+Y*7.71f,1.21f,1.23f,Graphite,10);
            for(int i=0;i<7;i++)
                Box(foot+Y*(1.55f+.77f*i),P(1.78f-.077f*i,.12f,1.78f-.077f*i),Smoke);
            var boom=P(0,7.81f,2.44f);
            Box(boom,P(.98f,.39f,14.73f),Oxide);
            Box(boom+Y*.88f,P(.31f,.23f,14.73f),Orange);
            Box(boom+Z*6.38f,P(1.55f,2.06f,2.04f),Smoke);
            for(int s=-1;s<=1;s+=2)
            {
                for(int i=0;i<18;i++)
                {
                    var p=boom+P(0,0,i*.8f-7.22f);
                    var a=P(s*.377f,.12f,0); var b=P(s*.131f,.83f,0);
                    Beam(p+((i&1)==0?a:b),p+Z*.8f+((i&1)==0?b:a),.104f,Yellow);
                }
                Beam(foot+Y*7.76f,foot+P(.25f*s,11.86f,.75f*s),.27f,Smoke);
                Cable(foot+P(.25f*s,11.8f,.75f*s),boom+P(0,.86f,7.22f*s),.23f,.045f);
                Pipe(boom+Z*(-3.12f)+X*(s*.38f),P(.38f*s,2.76f,-.68f),.048f,Dark,5);
            }
            Box(P(0,2.72f,-.68f),P(1.42f,.44f,1.39f),Stripe);
            Box(boom+P(-.93f,.74f,3.42f),P(1.86f,1.71f,1.79f),Dust);
            Box(boom+P(-.93f,.93f,3.4f),P(1.92f,.65f,1.91f),Glass);
            Beacon(foot+Y*11.86f);
        }

        void Viaduct(float z,int sector,Color32 glow)
        {
            At(Lane(z),z);
            // Existing piers mark the old road. The widened shoulders are
            // outside them, leaving both telegraph cables and posts in place.
            float span=Mathf.Min(DuneWorld.LegacyWidth(z)-2.4f,11.5f);
            for(int s=-1;s<=1;s+=2)
            {
                float x=s*span;
                Block(1.24f,1.69f,6.5f,x);
                Box(P(x,.62f,0),P(2.51f,1.4f,3.58f),Steel);
                Box(P(x,3.84f,0),P(1.74f,5.34f,2.51f),Tin);
                Box(P(x,1.91f,0),P(1.77f,.58f,2.57f),Orange);
                Beam(P(x,3.33f,0),P(x*.68f,6.31f,0),.61f,Graphite);
                Box(P(x,6.48f,0),P(2.33f,.92f,3.35f),Steel);
                Box(P(x,6.58f,-1.69f),P(1.96f,.31f,.09f),Bulb);
                Beacon(P(x+s*.87f,6.8f,-1));
                var ridge=P(0,7.37f,.61f*s);
                Tube(ridge-X*span,ridge+X*span,.47f,.47f,s<0?Orange:Smoke,10);
                for(int j=-4;j<=4;j++)
                {
                    var p=ridge+X*(span*j*.24f);
                    Tube(p-X*.12f,p+X*.12f,.583f,.583f,Tin);
                }
                Cable(P(-span,6.4f,1.3f*s),P(span,6.4f,1.3f*s),s<0?1.67f:1.04f,.046f);
            }
            Box(P(0,6.54f,0),P(span*2,.61f,2.66f),Graphite);
            for(int i=-2;i<=2;i++)
            {
                Box(P(i*span*.43f,6.59f,-1.37f),P(span*.397f,.41f,.12f),i==0?Stripe:Dust);
                Box(P(i*span*.43f,6.21f,-.83f),P(.96f,.19f,.16f),glow);
            }
            // Front panel for eye-level cameras, twin route arrows above the pipes.
            Box(P(0,6.68f,-1.54f),P(4.52f,1.96f,.19f),Graphite);
            Box(P(0,7.58f,-1.66f),P(4.37f,.087f,.08f),glow);
            Box(P(0,8.01f,0),P(4.52f,.16f,2.69f),Graphite);
            Number(P(-.49f,6.68f,-1.68f),0,1.14f);
            Number(P(.49f,6.68f,-1.68f),sector,1.14f);
            for(int side=-1;side<=1;side+=2)
            {
                float x=side*1.9f;
                for(int j=-1;j<=1;j+=2)
                    Beam(P(x,6.68f+j*.42f,-1.68f),P(side*1.39f,6.68f,-1.68f),.12f,glow);
                for(int j=0;j<2;j++)
                    Beam(P(x,8.12f,-.95f+j*.90f),P(0,8.12f,-.31f+j*.90f),.13f,glow);
            }
        }

        void Vault()
        {
            At(0,260);
            Block(8.7f,3.14f,10.62f);
            Wedge(P(0,5.11f,-3.04f),8.43f,5.29f,P(0,5.11f,3.75f),9.76f,5.29f,Smoke,.48f);
            Box(P(0,4.22f,-3.1f),P(8.86f,8.48f,.44f),Dark);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(2.05f*s,4.17f,-3.39f),P(3.96f,8.26f,.49f),Steel);
                Box(P(s*.18f,4.17f,-3.71f),P(.063f,8.28f,.1f),Cyan);
                Box(P(4.89f*s,4.04f,-3.58f),P(1.41f,8.67f,1.86f),Dust);
                Box(P(4.89f*s,3.21f,-4.55f),P(.99f,5.44f,.14f),Orange);
                Box(P(4.89f*s,6.94f,-4.57f),P(.87f,.82f,.19f),Graphite);
                Number(P(4.89f*s,6.94f,-4.71f),7,.51f);
                Beam(P(7.86f*s,.25f,-4.43f),P(5.76f*s,8.54f,-4.07f),.84f,Steel);
                for(int i=0;i<4;i++)
                    Box(P(2.18f*s,1.15f+1.84f*i,-3.75f),P(3.65f,.4f,.22f),Smoke);
                Beacon(P(5.26f*s,10.23f,-2.16f),2.36f);
            }
            Block(6.09f,.76f,8.66f,0,-3.92f);
            Box(P(0,8.96f,-3.56f),P(13.71f,1.16f,2.41f),Graphite);
            Box(P(0,8.91f,-4.83f),P(11.45f,.13f,.19f),Cyan);
            for(int j=-4;j<=4;j++)
                Box(P(j*1.35f,9.66f,-3.49f),P(.98f,.6f,1.54f),Tin);
            var c=P(0,5.37f,-3.92f);
            Tube(c,c-Z*.47f,2.01f,1.87f,Graphite,16);
            Tube(c-Z*.48f,c-Z*.61f,1.55f,1.55f,Cyan,16);
            Tube(c-Z*.62f,c-Z*.86f,1.46f,1.31f,Smoke,16);
            Tube(c-Z*.88f,c-Z*1.01f,.86f,.76f,Dark,8);
            for(int i=0;i<3;i++)
                Box(c-Z*1.06f+P(0,.34f-.32f*i,0),P(1.04f-.24f*i,.105f,.09f),Cyan);
            Dish(P(0,10.4f,-.36f),24,3.9f);
        }

        void Trunk(float x0,float z0,float x1,float z1,float y)
        {
            At(0,0);
            float a=y+KhepriRoute.Floor(z0), b=y+KhepriRoute.Floor(z1);
            Cable(P(x0,a,z0),P(x1,b,z1),y*.29f,.057f);
            Cable(P(x0+.31f,a-.19f,z0),P(x1+.31f,b-.29f,z1),y*.23f,.034f);
        }

        // The mine has two open ore runners. Both have a broad steel skid bed,
        // a sand shoulder that can be walked uphill, and flush guide strips.
        // Nothing above ankle height is placed across the slide exits.
        void Runner(int start,int end,float lane,float half,Color32 guide)
        {
            At(0,0);
            Vector3 Track(float x,float z,float lift)=>P(lane+x,KhepriRoute.Floor(z)+lift,z);
            void Panel(float x0,float x1,float z0,float z1,float y,Color32 colour)
            {
                Face(Track(x0,z0,y),Track(x0,z1,y),Track(x1,z1,y),Track(x1,z0,y),colour);
            }
            for(int z=start;z<end;z++)
            {
                Panel(-half,half,z,z+1,.017f,Graphite);
                for(int s=-1;s<=1;s+=2)
                {
                    float x=s*half;
                    float mid=s*(half-.34f)*.5f;
                    float w=(half-.44f)*.5f;
                    Panel(mid-w,mid+w,z+.014f,z+.986f,.026f,Smoke);
                    Panel(x-.33f*s-.09f,x-.33f*s+.09f,z,z+1,.033f,Yellow);
                    Panel(x-.13f,x+.13f,z,z+1,.082f,Steel);
                    Panel(x-.055f,x+.055f,z+.06f,z+.94f,.099f,z%3==0?Stripe:guide);
                    Panel(x*.55f-.042f,x*.55f+.042f,z,z+1,.035f,Tin);
                    if(z%3==0)
                    {
                        Vector3 a=Track(s*1.12f,z+.16f,.059f);
                        Vector3 b=Track(0,z+.77f,.059f);
                        var notch=P(0,0,.13f);
                        if(s>0) Face(a,b,b+notch,a+notch,guide);
                        else Face(a+notch,b+notch,b,a,guide);
                    }
                }
            }
            for(int s=-1;s<=1;s+=2)
            {
                float x=s*half;
                var p=Track(x,start,.01f);
                Box(p+Y*.23f,P(.31f,.55f,.42f),Steel);
                Box(p+Y*.48f,P(.35f,.13f,.46f),guide);
                for(int j=0;j<3;j++)
                    Panel(.65f*x-.25f,.65f*x+.25f,start-1.6f+j*.52f,start-1.31f+j*.52f,.032f,Stripe);
            }
        }

        void Steps(int start,int end)
        {
            int n=(end-start)*3;
            for(int j=0;j<n;j++)
            {
                float z=start+(j+.5f)/3;
                At(Lane(z),z);
                Box(P(0,-.074f,0),P(4.5f,.213f,.34f),j%4==0?Steel:Smoke);
                Box(P(0,.021f,-.147f),P(4.51f,.044f,.054f),j%3==0?Yellow:Tin);
                for(int s=-1;s<=1;s+=2)
                    Box(P(2.14f*s,.04f,0),P(.18f,.035f,.26f),j%2==0?Oxide:Bulb);
            }
        }

        // Braced ore deflectors close the straight line through the canyon.
        // Inset chevrons point to the open side as the bend comes into view.
        void Deflector(float x,float z,float half,float depth,int sign)
        {
            At(x,z);
            Block(half,depth,2.25f);
            Box(P(0,.83f,0),P(2*half,2.48f,depth*1.69f),Smoke);
            Box(P(0,1.22f,-depth*.85f),P(2*half-.19f,1.29f,.08f),Graphite);
            for(int i=-3;i<=3;i++)
            {
                float dx=i*half*.266f;
                for(int s=-1;s<=1;s+=2)
                    Beam(P(dx-sign*.24f,1.22f+s*.43f,-depth*.94f),
                         P(dx+sign*.25f,1.22f,-depth*.94f),.125f,i%2==0?Bulb:Orange);
            }
            Box(P(0,2.11f,0),P(2*half,.21f,2*depth),Tin);
            Box(P(0,2.232f,0),P(2*half-.44f,.055f,depth*1.2f),Stripe);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(s*(half-.24f),1,0),P(.45f,2.54f,depth*2),Oxide);
                Beacon(P(s*(half-.24f),2.27f,0),.38f);
            }
        }

        void Machinery(float x,float z,int kind)
        {
            ColonyMachinery.Place(site.transform,2,kind,P(x,KhepriRoute.Floor(z),z));
            DuneWorld.Block(x,z,6,1.5f,3.04f);
        }

        internal void Construct()
        {
            Skiff();
            Canister(-10,-2,72,Oxide,true);
            Bake("Kestrel · torn starboard nacelle");

            Silo(10.95f,14.78f,2.8f,5.12f,Orange);
            Relay(8.14f,8.4f,8.92f,-24);
            Silo(12.92f,4.15f,1.46f,3.42f,Dust);
            Canister(7.84f,-3.04f,-15,Smoke);
            Bake("Distress beacon");

            // The wreckyard shortcut rejoins the trail before the convoy,
            // leaving both original shoulders open on an intact barricade.
            const float wing=(6.6f-ServicePassage.HalfWidth)*.5f;
            Deflector(-3.4f-ServicePassage.HalfWidth-wing,22.75f,wing,.68f,1);
            Deflector(-3.4f+ServicePassage.HalfWidth+wing,22.75f,wing,.68f,1);
            ServicePassage.Install(site.transform,P(-3.4f,KhepriRoute.Floor(22.75f),22.75f));
            Steps(30,34);
            Rover(Lane(25)+7,25,-20,Yellow,true);
            Silo(Lane(27)-10,27,2.04f,4.74f,Oxide);
            Rover(Lane(36)-7,36,8,Oxide,false);
            Canister(Lane(34)+8,34,32,Dust,true);
            Bake("Surface convoy");

            Deflector(4.1f,43,4.9f,.64f,-1);
            Viaduct(46,2,Cyan);
            Relay(Lane(51)-8,51,7.43f,22);
            Trunk(Lane(46)-Mathf.Min(DuneWorld.LegacyWidth(46)-2.4f,11.5f),46,Lane(51)-8,51,6.47f);
            Bake("Steam ducts");
            Runner(KhepriRoute.WestStart,KhepriRoute.WestEnd,KhepriRoute.WestX,KhepriRoute.WestHalf,Cyan);
            Rover(Lane(68)+6,68,35,Dust,false);
            Canister(Lane(77)-8,77,-19,Orange,true);
            Bake("Dry wash");

            Relay(Lane(90)+8,90,11.37f,32,true);
            Beacon(P(-.69f,11.95f,0),2.14f);
            Viaduct(98,3,Bulb);
            Bake("Relay gap");

            Machinery(6,103.3f,1);
            Habitat(Lane(111)-10,111,-59,Orange,7,true);
            Silo(Lane(111)+10,111,3.14f,7.67f,Dust);
            Relay(Lane(121)+9,121,9.65f,-22);
            Trunk(Lane(111)+10,111,Lane(121)+9,121,7.29f);
            Bake("Station 07 · survey office");

            Machinery(-2,124.15f,2);
            Steps(116,121);
            Canister(Lane(119)-9,119,24,Yellow);
            Rover(Lane(133)+8,133,6,Orange,true);
            Habitat(Lane(130)-11,130,-74,Oxide,4);
            Bake("Station 04 · vehicle bay");

            Deflector(1.35f,140.2f,5.75f,.68f,-1);
            Habitat(Lane(146)+10.8f,146,69,Steel,2,true);
            Silo(Lane(149)-9,149,2.74f,6.33f,Orange);
            Canister(Lane(155)+8,155,-35,Tin);
            Bake("Station 02 · communications");

            Deflector(-5.9f,159.42f,6.7f,.74f,1);
            Viaduct(162,4,Yellow);
            Silo(Lane(169)-10,169,3.48f,10.73f,Oxide);
            Silo(Lane(177)-13,177,2.99f,7.73f,Yellow);
            Bake("Separation plant");

            Headframe(Lane(177)+10,177);
            Bake("Disused shaft and ore crane");
            Runner(KhepriRoute.EastStart,KhepriRoute.EastEnd,KhepriRoute.EastX,KhepriRoute.EastHalf,Bulb);
            Rover(Lane(191)-8,191,-10,Yellow,true);
            Relay(Lane(193)+11,193,10.11f,18);
            Canister(Lane(200)+9,200,-7,Graphite);
            Bake("Mine exit");

            for(int s=-1;s<=1;s+=2)
            {
                Silo(15*s,214,3.01f,s<0?7.34f:9.31f,Tin);
                Relay(18.47f*s,228,12.41f,19*s);
                Silo(19*s,241,2.12f,6.52f,Oxide);
                Silo(14*s,254,3.84f,10.4f,Orange);
                Trunk(15*s,214,18.47f*s,228,7.17f);
                Trunk(18.47f*s,228,19*s,241,6.27f);
                Trunk(19*s,241,14*s,254,6.32f);
                Bake(s<0?"Refinery · west":"Refinery · east");
            }
            Vault();
            Bake("Sealed colony vault");
        }
    }
}
}
