namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Decorative transfer point, in deck coordinates. The room controller owns access and travel.
[DisallowMultipleComponent]
public sealed class ShipGate : MonoBehaviour
{
    static readonly int Pulse = Shader.PropertyToID("_Pulse");
    static readonly Color32 Void = new Color32(28, 38, 51, 125);
    static readonly Color32 Steel = new Color32(88, 108, 132, 150);
    static readonly Color32 Ceramic = new Color32(185, 193, 195, 115);
    static readonly Color32 Brass = new Color32(199, 123, 44, 142);
    // FrontierScout encodes switchable amber/cyan strips in its vertex alpha.
    static readonly Color32 Strip = new Color32(255, 255, 255, 188);
    static readonly Vector3 X = Vector3.right, Y = Vector3.up, Z = Vector3.forward;
    [SerializeField, HideInInspector] bool open;
    [SerializeField, HideInInspector] Mesh frame, field, door;
    [SerializeField, HideInInspector] MeshRenderer left, right;
    [SerializeField, HideInInspector] Material metal, energy;
    [SerializeField, HideInInspector] MeshRenderer shell, projection;
    Hologram holo;

    public void SetOpen(bool value)
    {
        open = value;
        if (left && !value) PositionDoors(0);
        if (metal) metal.SetFloat(Pulse, open ? 1f : 0f);
        if (projection) projection.enabled = open && isActiveAndEnabled;
        if (open && holo != null) holo.Draw(field, Time.time);
    }

    void OnEnable()
    {
        if (!shell)
        {
            var surface = Resources.Load<Shader>("FrontierScout");
            if (!surface || !surface.isSupported) return;
            metal = new Material(surface) { name = "Transit arch" };
            frame = new Frame().Build();
            shell = Mount(frame, metal);
        }
        shell.enabled = true;
        if (!left)
        {
            door = new Frame().Shutter();
            left = Mount(door, metal);
            right = Mount(door, metal);
        }
        if (!projection)
        {
            var glow = Resources.Load<Shader>("FrontierPulse");
            if (glow && glow.isSupported)
            {
                energy = new Material(glow) { name = "Transit light" };
                field = new Mesh { name = "Transfer beacon" };
                field.MarkDynamic();
                projection = Mount(field, energy);
            }
        }
        if (field && holo == null) holo = new Hologram(field);
        SetOpen(open);
    }

    MeshRenderer Mount(Mesh mesh, Material material)
    {
        var obj = new GameObject(mesh.name, typeof(MeshFilter), typeof(MeshRenderer));
        obj.layer = gameObject.layer;
        obj.transform.SetParent(transform, false);
        obj.GetComponent<MeshFilter>().sharedMesh = mesh;
        var r = obj.GetComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.receiveShadows = false;
        r.lightProbeUsage = LightProbeUsage.Off;
        r.reflectionProbeUsage = ReflectionProbeUsage.Off;
        return r;
    }

    float opening;
    void PositionDoors(float t)
    {
        opening = Mathf.Clamp01(t);
        float shift = .78f + 1.57f * Mathf.SmoothStep(0, 1, opening);
        left.transform.localPosition = -X * shift;
        right.transform.localPosition = X * shift;
        left.enabled = right.enabled = opening < 1;
    }

    void Update()
    {
        if (!open || !metal || Time.deltaTime <= 0) return;
        if (opening < 1) PositionDoors(opening + Time.deltaTime * 3.8f);
        metal.SetFloat(Pulse, .56f + .12f * Mathf.Sin(Time.time * 4f));
        if (holo != null && projection.isVisible) holo.Draw(field, Time.time);
    }

    void OnDisable()
    {
        if (left) left.enabled = right.enabled = false;
        if (shell) shell.enabled = false;
        if (projection) projection.enabled = false;
    }

    void OnDestroy()
    {
        if (shell) Destroy(shell.gameObject);
        if (projection) Destroy(projection.gameObject);
        if (field) Destroy(field);
        if (frame) Destroy(frame);
        if (door) Destroy(door);
        if (metal) Destroy(metal);
        if (energy) Destroy(energy);
    }

    sealed class Frame
    {
        readonly List<Vector3> pos = new List<Vector3>(5400);
        readonly List<Color32> colors = new List<Color32>(5400);
        readonly List<int> indices = new List<int>(8100);

        void Face(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color32 tint)
        {
            int k = pos.Count;
            pos.Add(a); pos.Add(b); pos.Add(c); pos.Add(d);
            for (int i=0; i<4; i++) colors.Add(tint);
            indices.Add(k); indices.Add(k+1); indices.Add(k+2);
            indices.Add(k); indices.Add(k+2); indices.Add(k+3);
        }

        // Half axes form a right-handed basis.
        void Block(Vector3 p, Vector3 x, Vector3 y, Vector3 z, Color32 tint)
        {
            Face(p-x-y-z, p-x+y-z, p+x+y-z, p+x-y-z, tint);
            Face(p-x-y+z, p+x-y+z, p+x+y+z, p-x+y+z, tint);
            Face(p-x-y-z, p+x-y-z, p+x-y+z, p-x-y+z, tint);
            Face(p-x+y-z, p-x+y+z, p+x+y+z, p+x+y-z, tint);
            Face(p-x-y-z, p-x-y+z, p-x+y+z, p-x+y-z, tint);
            Face(p+x-y-z, p+x+y-z, p+x+y+z, p+x-y+z, tint);
        }

        void Box(float x,float y,float z,float w,float h,float d,Color32 tint) =>
            Block(new Vector3(x,y,z), X*(w*.5f), Y*(h*.5f), Z*(d*.5f), tint);

        // Mitred, continuous arch extrusion. A 45-degree joint needs tan(22.5°) inset.
        static Vector3 Corner(int i,float offset,float z)
        {
            float s = i < 3 ? -1 : 1;
            int k = i < 3 ? i : 5-i;
            if (k == 0) return new Vector3(s*(1.79f+offset),0,z);
            if (k == 1) return new Vector3(s*(1.79f+offset),3.18f+.414214f*offset,z);
            return new Vector3(s*(.93f+.414214f*offset),4.04f+offset,z);
        }

        void Rail(float inner,float outer,float front,float rear,Color32 tint)
        {
            for(int i=0;i<5;i++)
            {
                Vector3 a=Corner(i,inner,front), b=Corner(i+1,inner,front);
                Vector3 c=Corner(i+1,outer,front), d=Corner(i,outer,front);
                Vector3 z=Z*(rear-front);
                Face(a,d,c,b,tint);
                Face(a+z,b+z,c+z,d+z,tint);
                Face(a,b,b+z,a+z,tint);
                Face(d,d+z,c+z,c,tint);
            }
        }

        public Mesh Shutter()
        {
            Box(0,1.96f,0,1.56f,3.92f,.23f,Steel);
            for (int i=0; i<5; i++)
            {
                float y = .4f + .78f*i;
                Box(0,y,0,1.47f,.71f,.26f,Void);
                Box(0,y,0,1.32f,.61f,.28f,Steel);
                Box(0,y-.21f,0,1.22f,.055f,.29f,Brass);
            }
            Box(0,1.78f,0,1.56f,.31f,.31f,Void);
            Box(0,1.78f,0,1.43f,.058f,.34f,Strip);
            Box(0,1.78f,0,.4f,.42f,.35f,Brass);
            Box(0,1.78f,0,.33f,.34f,.37f,Void);
            Box(0,1.78f,0,.22f,.065f,.39f,Strip);
            var mesh = new Mesh {name="Sliding pressure door"};
            mesh.SetVertices(pos); mesh.SetColors(colors); mesh.SetTriangles(indices,0);
            mesh.RecalculateNormals();
            mesh.UploadMeshData(true);
            return mesh;
        }

        public Mesh Build()
        {
            Rail(-.235f,.235f,-.265f,.33f,Void);
            Rail(-.284f,-.228f,-.228f,.27f,Steel);
            Rail(-.296f,-.282f,-.14f,.12f,Strip);
            Rail(-.239f,-.185f,-.323f,-.261f,Strip);
            Rail(-.14f,.153f,-.315f,-.263f,Steel);
            Rail(.188f,.244f,-.292f,.35f,Brass);
            Rail(-.231f,-.193f,.328f,.348f,Strip);

            // Thin recessed landing pad, radial docking marks and a luminous perimeter.
            Box(0,.006f,0,3.98f,.026f,2.1f,Void);
            Box(0,.022f,0,3.34f,.012f,2.025f,Steel);
            Box(0,.031f,0,2.9f,.009f,1.96f,Void);
            for (int i=0;i<48;i++)
            {
                float a=i*Mathf.PI/24;
                Vector3 radial=new Vector3(Mathf.Sin(a),0,Mathf.Cos(a));
                Vector3 side=Vector3.Cross(Y,radial);
                Block(radial*.923f+Y*.04f,side*.058f,Y*.006f,radial*.036f,i%4==0 ? Brass : Strip);
                if (i%2==0) Block(radial*.742f+Y*.04f,side*.012f,Y*.005f,radial*(i%6==0?.106f:.052f),Steel);
            }
            for(int s=-1;s<=1;s+=2)
            {
                Box(0,.024f,s*1.102f,3.42f,.048f,.119f,Steel);
                Box(0,.051f,s*1.096f,2.28f,.012f,.04f,Strip);
                Box(s*1.23f,.042f,0,.065f,.02f,1.71f,Brass);
                Box(s*1.79f,.196f,0,.61f,.39f,1.54f,Steel);
                Box(s*1.79f,.234f,-.785f,.483f,.23f,.045f,Void);
                Box(s*1.79f,.46f,0,.565f,.14f,1.1f,Brass);
                for (int i=-1;i<=1;i++) Box(s*1.79f+.123f*i,.23f,-.813f,.068f,.099f,.02f,Strip);
                for(int j=0;j<3;j++)
                {
                    float y=.965f+.856f*j;
                    Box(s*1.81f,y,0,.353f,.791f,.73f,j==1 ? Steel : Ceramic);
                    Box(s*1.81f,y,-.374f,.242f,.54f,.045f,Void);
                    for(int i=-2;i<=2;i++)
                        Box(s*1.81f,y+i*.103f,-.399f,.206f,.046f,.024f,j==1 ? Strip : Steel);
                    Box(s*1.81f,y+.337f,-.372f,.236f,.039f,.023f,Brass);
                }
                var axis=new Vector3(-s,1,0).normalized;
                var ortho=Vector3.Cross(Z,axis);
                var center=new Vector3(s*1.36f,3.61f,0);
                Block(center,axis*.494f,ortho*.157f,Z*.369f,Ceramic);
                Block(center-Z*.373f,axis*.392f,ortho*.089f,Z*.018f,Void);
                Block(center-Z*.397f,axis*.32f,ortho*.031f,Z*.011f,Strip);
                Box(s*.627f,4.04f,0,.51f,.35f,.755f,Steel);
                Box(s*.627f,4.224f,0,.381f,.024f,.121f,Strip);
                Box(s*.627f,4.042f,-.381f,.36f,.076f,.027f,Strip);
            }
            Box(0,4.054f,0,.68f,.495f,.811f,Void);
            var u=(X+Y).normalized; var v=(Y-X).normalized;
            Block(new Vector3(0,4.052f,-.405f),u*.198f,v*.198f,Z*.038f,Brass);
            Block(new Vector3(0,4.052f,-.448f),u*.136f,v*.136f,Z*.014f,Strip);
            Block(new Vector3(0,4.052f,-.467f),u*.075f,v*.075f,Z*.007f,Void);
            Mesh mesh=new Mesh {name="Transfer gate | hull and contact pad"};
            mesh.SetVertices(pos); mesh.SetColors(colors); mesh.SetTriangles(indices,0);
            mesh.RecalculateNormals();
            mesh.UploadMeshData(true);
            return mesh;
        }
    }

    // Only the active gate updates its small additive batch. Its UVs and index buffer
    // are fixed. No textures, light sources, particle systems or per-frame allocations.
    sealed class Hologram
    {
        const int Motes=26, Count=2+2+6+Motes;
        readonly Vector3[] points=new Vector3[Count*4];
        readonly Color[] tints=new Color[Count*4];
        int n;

        public Hologram(Mesh mesh)
        {
            var uv=new Vector3[Count*4];
            var triangles=new int[Count*6];
            for(int i=0;i<Count;i++)
            {
                int k=i*4, j=i*6;
                float kind=i<2 ? 2 : 3;
                uv[k]=new Vector3(-1,-1,kind); uv[k+1]=new Vector3(1,-1,kind);
                uv[k+2]=new Vector3(1,1,kind); uv[k+3]=new Vector3(-1,1,kind);
                triangles[j]=k; triangles[j+1]=k+1; triangles[j+2]=k+2;
                triangles[j+3]=k; triangles[j+4]=k+2; triangles[j+5]=k+3;
            }
            mesh.vertices=points; mesh.SetUVs(0,uv); mesh.triangles=triangles;
            mesh.bounds=new Bounds(new Vector3(0,2.1f,0), new Vector3(4.2f,4.2f,2.4f));
        }

        void Sprite(Vector3 p,Vector3 u,Vector3 v,Color color)
        {
            points[n]=p-u-v; points[n+1]=p+u-v; points[n+2]=p+u+v; points[n+3]=p-u+v;
            tints[n]=tints[n+1]=tints[n+2]=tints[n+3]=color;
            n+=4;
        }

        public void Draw(Mesh mesh,float t)
        {
            n=0;
            var cyan=new Color(.014f,.92f,1.66f,0);
            var aqua=new Color(.18f,1.51f,2.06f,.54f);
            for(int i=0;i<2;i++)
            {
                float phase=Mathf.Repeat(.7f*t+i*.5f,1);
                float r=.88f-.24f*phase;
                Sprite(Y*(.06f+.69f*phase),X*r,Z*r,cyan*((1-phase)*.82f));
            }
            for(int s=-1;s<=1;s+=2)
                Sprite(X*(s*1.486f)+Y*1.65f-Z*.165f,X*.37f,Y*1.65f,cyan*.58f);
            // Sloped double-sided chevrons read as forward in the top camera and up in the low cameras.
            for(int i=0;i<3;i++)
            {
                float phase=4.8f*t-i*1.09f;
                Vector3 center=new Vector3(0,1.08f+.396f*i+.08f*Mathf.Sin(3*t),-.38f+.21f*i);
                for(int s=-1;s<=1;s+=2)
                {
                    Vector3 wing=X*(s*.244f)-Y*.14f-Z*.10f;
                    Vector3 normal=X*(s*.068f)+Y*.078f+Z*.056f;
                    Sprite(center+wing,wing*1.27f,normal,aqua*(.78f+.37f*Mathf.Sin(phase)));
                }
            }
            for(int i=0;i<Motes;i++)
            {
                float x=Mathf.Repeat(i*.618034f,1)*2.65f-1.325f;
                float p=Mathf.Repeat(i*.4387f+t*(.28f+.087f*(i%5)),1);
                float z=Mathf.Repeat(i*.3543f,1)*1.15f-.575f;
                Sprite(new Vector3(x,.13f+p*3.3f,z),X*(.012f+.006f*(i%3)),Y*(.066f+.045f*(i%4)),
                    cyan*(4.4f*p*(1-p)));
            }
            mesh.SetVertices(points,0,n,MeshUpdateFlags.DontRecalculateBounds);
            mesh.SetColors(tints);
        }
    }
}
}
