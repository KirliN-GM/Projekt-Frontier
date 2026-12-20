namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;

// A floor warning belongs to one enemy, but its footprint stays at the marked
// world position. Scoring a hit, dealing damage and cancelling an attack belong
// to the encounter, not to this effect.
[DisallowMultipleComponent]
public sealed class DeckPulse : MonoBehaviour
{
    const float Spread = 2.75f;
    const float ClearHeight = 1.65f;
    const float FlashTime = .24f;
    const int Sides = 48;
    const int QuadsPerDisc = 2 + Sides + Sides/4 * 2;
    const int MaxQuads = QuadsPerDisc * 3;
    static readonly Vector3[] Circle = MakeCircle();
    readonly Vector3[] centers = new Vector3[3];
    MeshRenderer display;
    Mesh mesh;
    Material material;
    Vector3[] vertices;
    Color[] colors;
    int[] indices;
    int count, cursor;
    float radius, progress, flashEnd;
    bool warning;
    bool lane;
    Vector3 run;
    float width;
    Color hue;

    static Vector3[] MakeCircle()
    {
        var rim = new Vector3[Sides+1];
        for (int i=0; i<Sides; i++)
        {
            float a = i * (2*Mathf.PI/Sides);
            rim[i] = new Vector3(Mathf.Sin(a),0,Mathf.Cos(a));
        }
        rim[Sides] = rim[0];
        return rim;
    }

    public void Mark(Vector3 player, int phase)
    {
        lane = false;
        count = Mathf.Clamp(phase,1,3);
        radius = phase <= 0 ? 1.6f : 1.9f;
        hue = phase <= 0 ? new Color(1,.26f,.015f,0) : new Color(1,.063f,.026f,0);
        // Keep the central danger zone in every phase. Add the inward side first.
        centers[0] = new Vector3(player.x,.078f+CommandBridge.Surface(player),player.z);
        Vector3 lateral = Vector3.right * (player.x > 0 ? -Spread : Spread);
        centers[1] = centers[0] + lateral;
        centers[2] = centers[0] - lateral;
        warning = true;
        progress = flashEnd = 0;
        if (!mesh) CreateBatch();
        if (!mesh) return;
        display.transform.position = centers[0];
        mesh.bounds = new Bounds(Vector3.up*.78f,new Vector3(11,1.65f,5));
        mesh.SetIndices(indices,0,count*QuadsPerDisc*6,MeshTopology.Triangles,0,false);
        display.enabled = isActiveAndEnabled;
        Draw(0);
    }

    // Alternate lengthwise and crosswise fractures. The final phase leaves
    // a wedge open, with the exact same footprint for warning and damage.
    public void Fissure(Vector3 player, Vector3 source, int phase, int turn)
    {
        Mark(player,phase);
        Vector3 axis = Vector3.ProjectOnPlane(player-source,Vector3.up).normalized;
        if((turn & 1) != 0) axis=Vector3.Cross(axis,Vector3.up);
        centers[1]=centers[0]+axis*3.1f;
        centers[2]=centers[0]+Quaternion.Euler(0,turn%3==0?130:180,0)*axis*3.1f;
        radius=phase==1 ? 2.45f : 2.1f;
        hue=new Color(1,.035f,.25f,0);
        if(mesh) {mesh.bounds=new Bounds(Vector3.up*.78f,new Vector3(12,1.65f,12)); Draw(0);}
    }

    public void Lane(Vector3 origin,Vector3 direction,float reach,float halfWidth)
    {
        Mark(origin,0);
        if(!mesh)return;
        lane=true;
        width=halfWidth;
        run=direction*Mathf.Max(reach,.001f);
        mesh.bounds=new Bounds(run*.5f,new Vector3(Mathf.Abs(run.x)+6,14,Mathf.Abs(run.z)+6));
        Draw(0);
    }

    public void Show(float amount)
    {
        if (warning) progress = Mathf.Clamp01(amount);
    }

    public bool Contains(Vector3 player)
    {
        if (!warning || player.y-CommandBridge.Surface(player) >= ClearHeight) return false;
        for (int i=0; i<count; i++)
        {
            float x = player.x - centers[i].x, z = player.z - centers[i].z;
            if (x*x + z*z <= radius*radius) return true;
        }
        return false;
    }

    public void Clear(bool flash)
    {
        if (flash && !warning) return;
        warning = false;
        flashEnd = flash ? Time.time + FlashTime : 0;
        if (display) display.enabled = flash && isActiveAndEnabled;
    }

    void LateUpdate()
    {
        if (!display || !display.enabled) return;
        if (warning) Draw(0);
        else if (Time.time < flashEnd) Draw(Mathf.Clamp01((flashEnd-Time.time)/FlashTime));
        else display.enabled = false;
    }

    // One dynamic, additive mesh. The UVs and index buffer are reused across
    // phases. No per-frame objects, particles, lights, raycasts or colliders.
    void CreateBatch()
    {
        var shader = Resources.Load<Shader>("FrontierPulse");
        if (!shader || !shader.isSupported) return;
        var obj = new GameObject("Deck warning",typeof(MeshFilter),typeof(MeshRenderer));
        if (obj.scene != gameObject.scene)
            UnityEngine.SceneManagement.SceneManager.MoveGameObjectToScene(obj,gameObject.scene);
        display = obj.GetComponent<MeshRenderer>();
        display.shadowCastingMode = ShadowCastingMode.Off;
        display.receiveShadows = false;
        display.lightProbeUsage = LightProbeUsage.Off;
        display.reflectionProbeUsage = ReflectionProbeUsage.Off;
        material = new Material(shader) {name="Deck warning"};
        display.sharedMaterial = material;
        mesh = new Mesh {name="Deck warning zones"};
        obj.GetComponent<MeshFilter>().sharedMesh = mesh;
        mesh.MarkDynamic();
        vertices = new Vector3[MaxQuads*4];
        colors = new Color[MaxQuads*4];
        indices = new int[MaxQuads*6];
        var uv = new Vector3[MaxQuads*4];
        for (int i=0; i<MaxQuads; i++)
        {
            int k = i*4, j = i*6, slot = i%QuadsPerDisc;
            // FrontierPulse mode 2 is a hollow ring, mode 3 a soft ellipse.
            float kind = slot == 1 ? 2 : 3;
            float u = slot >= 2 && slot < 2+Sides ? 0 : 1;
            uv[k] = new Vector3(-u,-1,kind); uv[k+1] = new Vector3(u,-1,kind);
            uv[k+2] = new Vector3(u,1,kind); uv[k+3] = new Vector3(-u,1,kind);
            indices[j] = k; indices[j+1] = k+1; indices[j+2] = k+2;
            indices[j+3] = k; indices[j+4] = k+2; indices[j+5] = k+3;
        }
        mesh.vertices = vertices;
        mesh.SetUVs(0,uv);
        mesh.bounds = new Bounds(Vector3.up*.78f,new Vector3(10.3f,1.65f,4.7f));
    }

    void Draw(float flash)
    {
        cursor = 0;
        float p = warning ? progress : 1;
        float fade = warning ? 1 : flash*flash;
        float wave = .5f+.5f*Mathf.Sin(Time.time*6+p*p*6);
        float fill = .145f+.19f*p+.05f*wave+flash*1.65f;
        Color warm = Color.Lerp(hue,new Color(1,.48f,.075f,.035f),.39f*p+.56f*flash);
        if(lane)
        {
            var forward=run.normalized;
            var across=Vector3.Cross(Vector3.up,forward);
            var orange=new Color(1,.12f,.012f,0)*fade;
            Sprite(run*.5f,across*width,run*.5f,orange*(fill+.2f));
            float halo=width/.8544004f;
            Sprite(run,across*halo,forward*halo,orange*.38f);
            // Match the swept contact radius with a rounded cap at each end.
            // Stay within the 48 strip slots of the first preallocated disc.
            for (int j=0;j<Sides;j++)
            {
                var a=Circle[j]; var b=Circle[j+1];
                Vector3 cap=j<Sides/2 ? run : Vector3.zero;
                Vector3 da=forward*a.x+across*a.z, db=forward*b.x+across*b.z;
                Quad(cap+da*(width-.055f),cap+db*(width-.055f),
                    cap+db*(width+.055f),cap+da*(width+.055f),orange*(.94f+.59f*p));
            }
            for(int i=0;i<2;i++)
            {
                var edge=run*.5f+across*(i==0?-width:width);
                Sprite(edge,across*.064f,run*.59f,orange*(1.16f+.68f*p));
                Sprite(edge+Vector3.up*.1f,Vector3.up*.1f,run*.5f,orange*.29f);
            }
            int arrows=width>2 ? 8:4;
            for(int i=0;i<arrows;i++)
            {
                Vector3 peak=run*((i+.88f)/arrows);
                for(int s=-1;s<=1;s+=2)
                {
                    Vector3 wing=across*(width*.38f*s)-forward*(width*.21f);
                    var c=Color.Lerp(orange,new Color(1,.75f,.2f,0)*fade,Mathf.Clamp01(p*arrows-i));
                    Sprite(peak+wing*.5f,wing*.5f,forward*.066f,c);
                }
            }
            mesh.SetIndices(indices,0,cursor/4*6,MeshTopology.Triangles,0,false);
            mesh.SetVertices(vertices,0,vertices.Length,MeshUpdateFlags.DontRecalculateBounds);
            mesh.SetColors(colors);
            return;
        }
        float inner = Mathf.Lerp(.11f,radius,p);
        float thickness = .036f+.034f*p+.14f*flash;
        for (int i=0; i<count; i++)
        {
            Vector3 center = centers[i]-centers[0];
            Sprite(center,Vector3.right*radius,Vector3.forward*radius,hue*(fill*fade));
            // The ring shader's peak is at dot(uv,uv) == .73, not at the quad edge.
            float outer = radius / .8544004f;
            Sprite(center,Vector3.right*outer,Vector3.forward*outer,hue*((.92f+wave*.32f+flash)*fade));
            for (int j=0; j<Sides; j++)
            {
                Vector3 a=Circle[j], b=Circle[j+1];
                Color light = warm*((j%6==5 ? .27f : 1.19f)*fade);
                Quad(center+a*(inner-thickness), center+b*(inner-thickness),
                    center+b*(inner+thickness), center+a*(inner+thickness), light);
            }
            for (int j=0; j<Sides; j+=4)
            {
                Vector3 outwards=Circle[j];
                Vector3 tangent=new Vector3(outwards.z,0,-outwards.x);
                Vector3 edge=center+outwards*radius;
                float glow = (p*12 >= j/4+1 ? 1.6f : .52f)+.23f*wave;
                Sprite(edge-outwards*.11f,tangent*.055f,outwards*.15f,warm*(glow*fade));
                // A few raised light traces keep the danger readable when the
                // immediate floor is outside the first-person field of view.
                Vector3 rise = Vector3.up*(.43f+.125f*p+.06f*wave+.15f*flash);
                Sprite(edge+rise,tangent*.046f,rise,hue*((.41f+glow*.42f+flash)*fade));
            }
        }
        // The index count changes by phase, but UVs keep their full three-disc layout.
        mesh.SetVertices(vertices,0,vertices.Length,MeshUpdateFlags.DontRecalculateBounds);
        mesh.SetColors(colors);
    }

    void Sprite(Vector3 p,Vector3 x,Vector3 y,Color color) =>
        Quad(p-x-y,p+x-y,p+x+y,p-x+y,color);

    void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color color)
    {
        if(lane || MissionTravel.Planet || centers[0].x>=26)
        {
            float origin=centers[0].y-.078f;
            a.y+=CommandBridge.Surface(centers[0]+a)-origin;
            b.y+=CommandBridge.Surface(centers[0]+b)-origin;
            c.y+=CommandBridge.Surface(centers[0]+c)-origin;
            d.y+=CommandBridge.Surface(centers[0]+d)-origin;
        }
        vertices[cursor]=a; vertices[cursor+1]=b; vertices[cursor+2]=c; vertices[cursor+3]=d;
        colors[cursor]=colors[cursor+1]=colors[cursor+2]=colors[cursor+3]=color;
        cursor+=4;
    }

    void OnDisable() => Clear(false);

    void OnDestroy()
    {
        if (display) Destroy(display.gameObject);
        if (mesh) Destroy(mesh);
        if (material) Destroy(material);
    }
}
}
