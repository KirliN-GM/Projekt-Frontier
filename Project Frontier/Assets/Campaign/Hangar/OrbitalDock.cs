namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Only present during the exterior shots. The two leaves and the runway
// lamps move independently of the combined hull and distant backdrop.
public sealed class OrbitalDock : MonoBehaviour
{
    Material material;
    Mesh mesh, port, starboard, lights;
    Transform left, right, guide;

    public static OrbitalDock Create(Vector3 origin)
    {
        var root = new GameObject("Frontier | Approach deck 07",typeof(MeshFilter),typeof(MeshRenderer));
        root.transform.position = origin;
        var dock = root.AddComponent<OrbitalDock>();
        var shader = Resources.Load<Shader>("OrbitalDock");
        if (!shader || !shader.isSupported)
        {
            Debug.LogError("Orbital dock shader unavailable");
            return dock;
        }
        dock.material = new Material(shader) {name="Frontier / transfer deck"};
        dock.material.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        dock.material.SetTexture("_Clouds",Resources.Load<Texture2D>("DuneClouds"));
        var yard = new Yard();
        dock.Attach(root,dock.mesh = yard.Build());
        dock.left = dock.Part(dock.port = yard.Leaf(-1));
        dock.right = dock.Part(dock.starboard = yard.Leaf(1));
        dock.guide = dock.Part(dock.lights = yard.Guidance());
        dock.OpenGate(0);
        return dock;
    }

    Transform Part(Mesh part)
    {
        var obj = new GameObject(part.name,typeof(MeshFilter),typeof(MeshRenderer));
        obj.transform.SetParent(transform,false);
        Attach(obj,part);
        return obj.transform;
    }

    void Attach(GameObject obj,Mesh part)
    {
        obj.GetComponent<MeshFilter>().sharedMesh = part;
        var renderer = obj.GetComponent<MeshRenderer>();
        renderer.sharedMaterial = material;
        renderer.shadowCastingMode = ShadowCastingMode.Off;
        renderer.receiveShadows = false;
        renderer.lightProbeUsage = LightProbeUsage.Off;
        renderer.reflectionProbeUsage = ReflectionProbeUsage.Off;
    }

    public void OpenGate(float progress)
    {
        if (!left) return;
        Vector3 travel = Vector3.right*(3.28f*Mathf.Clamp01(progress));
        left.localPosition = -travel;
        right.localPosition = travel;
        if (guide.gameObject.activeSelf != (progress>0)) guide.gameObject.SetActive(progress>0);
    }

    void OnDestroy()
    {
        if (mesh) Destroy(mesh);
        if (port) Destroy(port);
        if (starboard) Destroy(starboard);
        if (lights) Destroy(lights);
        if (material) Destroy(material);
    }

    sealed class Yard
    {
        readonly List<Vector3> pos = new(42000), normal = new(42000);
        readonly List<Color32> color = new(42000);
        readonly List<int> tris = new(63000);
        static readonly Vector3 X=Vector3.right, Y=Vector3.up, Z=Vector3.forward;
        static readonly Color32
            Hull=new(163,182,201,255), Armour=new(91,115,146,255), Blue=new(56,73,102,255),
            Dark=new(29,40,58,255), Enamel=new(227,233,238,255), Copper=new(220,121,59,255),
            Hazard=new(243,161,46,181), Glass=new(30,99,140,126),
            Ice=new(108,210,255,76), Turquoise=new(56,255,213,76), Amber=new(255,154,47,76),
            Beacon=new(255,48,31,34), Runway=new(105,236,255,48), Sky=new(0,0,0,0);

        static Vector3 P(float x,float y,float z) => new(x,y,z);

        void Face(Vector3 c,Vector3 u,Vector3 v,Color32 paint)
        {
            Vector3 n=Vector3.Cross(u,v).normalized;
            int k=pos.Count;
            pos.Add(c-u-v); pos.Add(c-u+v); pos.Add(c+u+v); pos.Add(c+u-v);
            for (int i=0;i<4;i++) {normal.Add(n);color.Add(paint);}
            tris.Add(k);tris.Add(k+1);tris.Add(k+2);
            tris.Add(k);tris.Add(k+2);tris.Add(k+3);
        }

        void Block(Vector3 c,Vector3 x,Vector3 y,Vector3 z,Color32 paint)
        {
            for (int s=-1;s<=1;s+=2)
            {
                Face(c+x*s,y,z*s,paint);
                Face(c+y*s,z,x*s,paint);
                Face(c+z*s,x,y*s,paint);
            }
        }

        void Box(float x,float y,float z,float w,float h,float d,Color32 paint)
            => Block(P(x,y,z),X*(w*.5f),Y*(h*.5f),Z*(d*.5f),paint);

        void Brace(Vector3 a,Vector3 b,float w,Color32 paint)
        {
            var axis=(b-a).normalized;
            var u=Vector3.Cross(axis,Mathf.Abs(axis.z)<.92f?Z:X).normalized;
            Block((a+b)*.5f,u*w*.5f,Vector3.Cross(axis,u)*w*.5f,(b-a)*.5f,paint);
        }

        void Strip(float x,float y,float z,float w,float d,Color32 paint)
            => Face(P(x,y,z),Z*(d*.5f),X*(w*.5f),paint);

        static Vector3 Dir(float angle) => P(Mathf.Sin(angle),0,Mathf.Cos(angle));

        void Pad()
        {
            Box(0,-.8f,-1,19.5f,1.48f,23,Dark);
            for (int i=-5;i<5;i++)
            for (int j=-6;j<5;j++)
            {
                float x=i*1.9f+.95f, z=j*2+1;
                var panel=(i+j)%2==0?Armour:Blue;
                if (Mathf.Abs(x)>7.8f) panel=Dark;
                Strip(x,0,z,1.883f,1.977f,panel);
                for (int k=-1;k<=1;k+=2)
                {
                    Strip(x+.77f*k,.002f,z+.79f*k,.22f,.09f,Dark);
                    Strip(x+.77f*k,.003f,z+.79f*k,.13f,.031f,Hull);
                }
            }
            const int segments=96;
            float step=2*Mathf.PI/segments;
            for (int j=0;j<segments;j++)
            {
                float a=step*(j+.5f);
                Vector3 n=Dir(a), side=Vector3.Cross(Y,n);
                void Mark(float radius,float depth,float width,float y, Color32 c)
                    => Face(n*radius+Y*y,n*depth*.5f,side*width*.5f,c);
                Mark(5.58f,.8f,.4f,.004f,Dark);
                Mark(5.39f,.30f,.338f,.008f, j%12==0 ? Enamel : Hazard);
                Mark(5.73f,.046f,.375f,.008f,Hull);
                Mark(6.10f,.14f,.38f,.008f,j%12<2?Turquoise:Armour);
                Mark(3.88f,.07f,.26f,.006f,Hull);
                if (j%3==0) Mark(4.96f,.32f,.073f,.009f,Enamel);
                if (j%12==0)
                {
                    Mark(5.87f,.095f,.30f,.011f,Ice);
                    Mark(6.39f,.38f,.066f,.01f,Amber);
                }
            }
            for (int s=-1;s<=1;s+=2)
            {
                Strip(s*7.12f,.01f,-1,.6f,22,Dark);
                Strip(s*6.72f,.011f,-1,.073f,22,Enamel);
                Strip(s*1.48f,.012f,-9,.19f,6,Enamel);
                Strip(s*1.76f,.012f,-9,.068f,6,Amber);
                for (int i=0;i<16;i++)
                {
                    float z=9.6f-i*1.38f;
                    Strip(s*7.12f,.012f,z,.18f,.74f,Runway);
                    Strip(s*7.12f,.012f,z-.48f,.24f,.08f,Hull);
                    if (i%2==0) Strip(s*8.46f,.013f,z,1.12f,.32f,Hazard);
                }
                for (int i=0;i<6;i++)
                {
                    var dir=P(.59f*s,0,.26f);
                    Face(P(.59f*s,.015f,-6.84f-i*.87f),dir,Z*.073f,i%2==0?Enamel:Turquoise);
                }
            }
        }

        internal Mesh Leaf(int s)
        {
            // Each rib, seal and light is baked in the moving leaf's mesh.
            Box(1.62f*s,2.52f,-12.43f,3.24f,5.04f,.17f,Blue);
            for (int i=0;i<4;i++)
            {
                float y=i*.91f+.56f;
                Box(1.59f*s,y,-12.24f,3.03f,.87f,.18f,i==2?Armour:Hull);
                Box(1.91f*s,y,-12.13f,1.65f,.13f,.052f,Dark);
                Box(.37f*s,y,-12.12f,.17f,.68f,.08f,Hazard);
                Box(1.77f*s,y,-12.097f,1.29f,.04f,.023f,i==2?Amber:Blue);
                for(int k=-1;k<=1;k+=2)
                    Box(2.93f*s,y+k*.31f,-12.139f,.083f,.083f,.045f,Dark);
            }
            Box(1.59f*s,4.28f,-12.21f,3.08f,1.03f,.15f,Armour);
            Box(.06f*s,2.22f,-12.09f,.048f,4.42f,.08f,Turquoise);
            return Bake(s<0?"Pressure door / left":"Pressure door / right");
        }

        internal Mesh Guidance()
        {
            // The runway shader sends successive light pulses toward -Z.
            for(int s=-1;s<=1;s+=2)
            for(int i=0;i<16;i++)
            {
                float z=-6.66f-i*.74f;
                Strip(s*1.25f,.023f,z,.13f,.44f,Runway);
                Strip(s*1.25f,.023f,z-.29f,.21f,.048f,Turquoise);
            }
            return Bake("Airlock | approach sequence");
        }

        void Gate()
        {
            // The hull wraps around a real opening through to the airlock.
            Box(0,7.35f,-14,31,4.7f,3,Dark);
            for (int s=-1;s<=1;s+=2)
            {
                Box(s*9.37f,1.85f,-14,12.26f,6.3f,3,Dark);
                for (int i=0;i<3;i++)
                {
                    float x=3.36f+i*.53f,z=-12.2f+i*.32f;
                    var paint=i==1 ? Copper : Armour;
                    Box(s*x,1.84f,z,.42f,3.8f,.47f,paint);
                    Brace(P(s*x,3.7f,z),P(s*(x-1.42f),5.12f,z),.43f,paint);
                    Box(s*(x-1.42f)*.5f,5.12f,z,x-1.42f,.42f,.47f,paint);
                    Box(s*x,1.79f,z+.247f,.12f,2.47f,.055f,i==0?Turquoise:Dark);
                }
                for (int i=0;i<6;i++)
                {
                    float x=(5.31f+i*1.62f)*s;
                    Box(x,3.15f,-12.09f,1.48f,6.51f,.72f,i%2==0?Blue:Armour);
                    Box(x,3.35f,-11.65f,.45f,5.53f,.31f,Dark);
                    Box(x,3.32f,-11.46f,.12f,4.11f,.15f,Copper);
                    Box(x,6.99f,-12.1f,1.37f,1.18f,.94f,Glass);
                    Box(x,7.53f,-11.61f,1.14f,.09f,.1f,Ice);
                }
                Box(8.43f*s,.57f,-11.3f,7.26f,1.21f,.54f,Blue);
                Box(8.43f*s,1.1f,-10.99f,7.23f,.09f,.1f,Amber);
            }
            Box(0,5.95f,-12.08f,8.94f,1.06f,.78f,Dark);
            Box(0,5.88f,-11.65f,6.42f,.12f,.16f,Ice);
            for (int i=-10;i<=10;i++)
            {
                float x=i*1.37f;
                Box(x,8.63f,-12.27f,1.25f,1.49f,1.36f,Armour);
                Box(x,8.35f,-11.57f,.84f,.14f,.1f,i%3==0?Dark:Amber);
            }
        }
        void Airlock()
        {
            // Continue the approach surface without a step at the sill.
            Box(0,-.17f,-15.5f,6.52f,.28f,7,Dark);
            Box(0,5.08f,-15.72f,6.5f,.28f,6.36f,Blue);
            Box(0,2.51f,-18.95f,6.52f,5.08f,.50f,Dark);
            Strip(0,.009f,-12.26f,6.36f,.42f,Hazard);
            for(int j=0;j<6;j++)
            {
                float z=-13.04f-j*1.04f;
                Strip(0,0,z,2.8f,1.016f,j%2==0?Armour:Blue);
                Box(0,4.76f,z,5.97f,.22f,.95f,Dark);
                Box(0,4.615f,z,2.92f,.08f,.28f,Armour);
                Box(0,4.562f,z,2.57f,.045f,.105f,j%2==0?Ice:Hull);
                for(int s=-1;s<=1;s+=2)
                {
                    Strip(2.33f*s,0,z,1.78f,1.016f,Blue);
                    Strip(1.50f*s,.008f,z,.095f,.938f,Hull);
                    Strip(1.79f*s,.01f,z,.108f,.79f,Amber);
                    for(int i=-2;i<=2;i++)
                        Strip(2.28f*s,.006f,z+i*.17f,.71f,.083f,Dark);
                    Box(3.12f*s,2.34f,z,.17f,4.68f,.95f,j%2==0?Armour:Blue);
                    Box(2.99f*s,1.89f,z,.16f,1.16f,.86f,Dark);
                    Box(2.88f*s,2.23f,z,.12f,.064f,.68f,j%2==0?Amber:Ice);
                    Box(2.81f*s,3.54f,z,.29f,1.03f,.20f,Blue);
                    Box(2.64f*s,3.51f,z,.076f,.82f,.15f,Ice);
                    float rib=z-.52f;
                    Box(2.91f*s,1.94f,rib,.36f,3.88f,.12f,Hull);
                    Brace(P(2.91f*s,3.83f,rib),P(2.01f*s,4.68f,rib),.19f,Hull);
                    Brace(P(2.91f*s,.62f,rib),P(2.56f*s,0,rib),.19f,Armour);
                    Box(2.68f*s,.88f,z,.18f,.12f,1.04f,Copper);
                }
            }
            for(int s=-1;s<=1;s+=2)
            {
                Box(3.39f*s,2.47f,-15.67f,.33f,4.98f,6.30f,Dark);
                // Inner pressure seal remains closed during the fade.
                Box(1.03f*s,1.75f,-18.665f,1.99f,3.50f,.08f,Blue);
                Box(1.03f*s,1.76f,-18.60f,1.73f,3.11f,.08f,Dark);
                Box(2.14f*s,1.79f,-18.55f,.29f,3.58f,.26f,Armour);
                Box(1.99f*s,1.78f,-18.405f,.068f,3.56f,.071f,Turquoise);
                Box(.083f*s,1.71f,-18.56f,.03f,3.32f,.048f,Ice);
                for(int i=0;i<4;i++)
                {
                    float y=.53f+i*.79f;
                    Box(1.06f*s,y,-18.53f,1.43f,.068f,.12f,Blue);
                    Box(1.78f*s,y,-18.52f,.14f,.38f,.073f,Hazard);
                }
            }
            Box(0,3.67f,-18.52f,4.57f,.26f,.31f,Armour);
            Box(0,3.565f,-18.347f,4.07f,.076f,.054f,Turquoise);
            Box(0,4.10f,-18.57f,2.63f,.088f,.1f,Amber);
        }

        void Sides()
        {
            for (int s=-1;s<=1;s+=2)
            {
                float x=s*9.67f;
                Box(x,.02f,-1,.52f,.38f,22,Armour);
                for (int i=0;i<8;i++)
                {
                    float z=-10+i*2.7f;
                    Box(x,.58f,z,.4f,1.3f,.39f,Blue);
                    Box(x,1.2f,z,.43f,.16f,.48f,i%2==0?Amber:Ice);
                    Box(x,.96f,z+1.32f,.11f,.093f,2.7f,Hull);
                    Box(x,.65f,z+1.32f,.09f,.07f,2.7f,Copper);
                    Box(x,-.64f,z+.74f,.79f,1.35f,1.91f,Blue);
                    Box(x,-.4f,z+.74f,.91f,.1f,1.58f,Ice);
                }
                // Open trussed service gantries, set outside the camera tracks.
                for (int station=0;station<3;station++)
                {
                    float z=-8+station*8.15f,h=station==0?10:station==1?7:4;
                    float a=10.93f*s;
                    Box(a,-.43f,z,3.8f,1.37f,3.2f,Blue);
                    Box(a,1,z,2.53f,2.4f,2.44f,Armour);
                    Box(a,1.15f,z,2.62f,.34f,2.52f,Hazard);
                    for (int k=-1;k<=1;k+=2)
                    {
                        Box(a,h*.5f,z+.79f*k,.32f,h,.33f,Hull);
                        Box(a-.2f*s,h*.5f,z+.79f*k,.12f,h,.09f,Copper);
                    }
                    for (int j=2;j<h;j++)
                    {
                        float dz=j%2==0?.79f:-.79f;
                        Brace(P(a,j,z+dz),P(a,j+1,z-dz),.18f,Armour);
                    }
                    Box(a,h,z,1.57f,.83f,2.34f,Dark);
                    Box(a,h+.52f,z,1.45f,.24f,2.17f,Copper);
                    Box(a-.8f*s,h,z,.1f,.42f,1.92f,Ice);
                    Box(a,h+1.19f,z,.09f,1.4f,.09f,Hull);
                    Box(a,h+1.89f,z,.17f,.26f,.17f,Beacon);
                }
                if (s==1) Box(0,-.51f,10,19.5f,.9f,.24f,Blue);
                for(int i=0;i<7;i++)
                {
                    float a=(i*1.35f+.5f)*s;
                    Box(a,.013f,9.79f,.89f,.05f,.12f,i>3?Amber:Ice);
                }
            }
        }

        void Station()
        {
            // A distant communications spine and paired arrays at camera left.
            Box(-27,-2,8,2.3f,37,2.6f,Blue);
            for (int i=-4;i<=4;i++)
            {
                float y=i*3.47f;
                Box(-27,y,8,4.6f,2.3f,4.6f,Armour);
                Box(-27,y-.73f,8,4.93f,.17f,4.91f,i%2==0?Ice:Amber);
                Box(-27,y+.7f,8,5.2f,.47f,5.2f,Dark);
            }
            Box(-27,19,8,.27f,9,.27f,Hull);
            Box(-27,23.5f,8,.45f,.73f,.45f,Beacon);
            for(int s=-1; s<=1; s+=2)
            {
                Box(-27,3,8+14*s,.86f,1.1f,26,Hull);
                for(int k=0;k<8;k++)
                {
                    float z=8+s*(4.67f+2.86f*k);
                    Box(-27,3,z,.49f,18,2.74f,Armour);
                    for (int j=-3;j<=3;j++)
                        Box(-26.69f,3+j*2.52f,z,.16f,2.31f,2.55f,Glass);
                }
            }
        }

        internal Mesh Build()
        {
            Pad();
            Gate();
            Airlock();
            Sides();
            Station();
            Block(Vector3.zero,240*X,240*Y,240*Z,Sky);
            return Bake("Frontier / open landing platform");
        }

        Mesh Bake(string name)
        {
            var mesh=new Mesh {name=name};
            if(pos.Count>65534) mesh.indexFormat=IndexFormat.UInt32;
            mesh.SetVertices(pos);
            mesh.SetNormals(normal);
            mesh.SetColors(color);
            mesh.SetTriangles(tris,0);
            mesh.UploadMeshData(true);
            pos.Clear();normal.Clear();color.Clear();tris.Clear();
            return mesh;
        }
    }
}
}
