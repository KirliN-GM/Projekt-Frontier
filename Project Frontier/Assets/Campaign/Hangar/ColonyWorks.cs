namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// The same local measurements drive the nav grid and the visible equipment.
// A run of barriers is batched per sector and culled beyond the next bend.
public sealed partial class ColonyWorks : MonoBehaviour
{
    readonly List<Vector3> pos=new(3600), normals=new(3600);
    readonly List<Color32> colors=new(3600);
    readonly List<int> indices=new(6000);
    readonly List<Mesh> owned=new();
    readonly List<MeshRenderer> sectors=new();
    Transform scout,bulkhead;
    BoxCollider seal;
    Material material;
    Color32 accent,plate;
    static readonly Color32 Steel=new(87,106,119,255), Dark=new(29,43,51,255), Bone=new(194,204,194,255);
    static Vector3 P(float x,float y,float z)=>new(x,y,z);

    void Quad(Vector3 p,Vector3 u,Vector3 v,Color32 paint)
    {
        int n=pos.Count;
        var normal=Vector3.Cross(u,v).normalized;
        pos.Add(p-u-v);pos.Add(p+u-v);pos.Add(p+u+v);pos.Add(p-u+v);
        for(int i=0;i<4;i++){colors.Add(paint);normals.Add(normal);}
        indices.Add(n);indices.Add(n+1);indices.Add(n+2);
        indices.Add(n);indices.Add(n+2);indices.Add(n+3);
    }
    void Box(Vector3 p,float w,float h,float d,Color32 tint,float tilt=0)
    {
        Quaternion q=Quaternion.Euler(0,0,tilt);
        Vector3 u=q*Vector3.right*(w*.5f),v=q*Vector3.up*(h*.5f),b=Vector3.forward*(d*.5f);
        Quad(p+b,u,v,tint); Quad(p-b,-u,v,tint);
        Quad(p+u,v,b,tint); Quad(p-u,-v,b,tint);
        Quad(p+v,b,u,tint); Quad(p-v,-b,u,tint);
    }
    MeshRenderer Finish(string id,List<Vector2> uv=null)
    {
        var obj=new GameObject(id,typeof(MeshFilter),typeof(MeshRenderer));
        obj.transform.SetParent(transform,false);
        var mesh=new Mesh{name=id};
        mesh.SetVertices(pos);mesh.SetNormals(normals);mesh.SetColors(colors);
        if(uv!=null)mesh.SetUVs(0,uv);
        mesh.SetTriangles(indices,0);mesh.UploadMeshData(true);
        owned.Add(mesh);
        var r=obj.GetComponent<MeshRenderer>();
        r.sharedMaterial=material;r.shadowCastingMode=ShadowCastingMode.Off;r.receiveShadows=false;
        obj.GetComponent<MeshFilter>().sharedMesh=mesh;
        pos.Clear();normals.Clear();colors.Clear();indices.Clear();
        return r;
    }
    BoxCollider Solid(Vector3 center,Vector3 size,string name="Cover",float angle=0,bool floor=false)
    {
        var g=new GameObject(name){layer=LayerMask.NameToLayer(floor?"Ground":"ArenaObstacle")};
        g.transform.SetParent(transform,false);
        g.transform.localPosition=center;
        if(angle!=0)g.transform.localRotation=Quaternion.Euler(0,angle,0);
        var box=g.AddComponent<BoxCollider>();box.size=size;
        return box;
    }
    void Cabinet(float x,float z,int style)
    {
        float top=style==1 ? 2.92f : style==2 ? 1.94f : 2.38f;
        float level=ColonyTraversal.Height(z);
        Vector3 basePoint=P(x,level,z);
        Solid(P(x,(top+level)*.5f,z),P(3.84f,top+level,2.4f));
        void Part(float a,float b,float c,float w,float h,float d,Color32 t,float r=0)
            => Box(basePoint+P(a,b,c),w,h,d,t,r);
        int map=MissionTravel.Map;
        if(CampaignRules.Indoor(map))
        {
            PowerLamp(basePoint+P(0,top,0));
            if((map==7 && style==1) || (map is 3 or 8 && style==2))
            {
                int kind=map==7?4:3;
                var basePlate=top-FerrumHeight(kind);
                Box(basePoint+P(0,basePlate*.5f,0),3.62f,basePlate,2.25f,Dark);
                FerrumMachine(basePoint+P(0,basePlate,0),kind,Mathf.RoundToInt(z*3+x));
                return;
            }
        }
        if(map>=6 && style!=1)
        {
            // Different silhouettes break up the repetitive storage aisles.
            // Full collision envelope and space behind each post stay unchanged.
            Color32 trim=Color32.Lerp(plate,Bone,.43f);
            Part(0,.22f,0,3.84f,.44f,2.39f,Dark);
            Part(0,top*.47f,0,3.67f,top*.78f,2.03f,plate);
            if(style==0){
                for(int i=-1;i<=1;i++){
                    float a=1.16f*i;
                    Part(a,top*.52f,0,1.08f,top*.94f,2.18f,Steel);
                    Part(a,top*.57f,0,.79f,top*.71f,2.22f,Dark);
                    Part(a,top*.54f,0,.46f,top*.48f,2.24f,trim);
                    Part(a,top*.54f,0,.068f,top*.42f,2.265f,accent);
                    Part(a,top-.12f,0,1.135f,.23f,2.27f,plate);
                    for(int j=0;j<2;j++)Part(a,.51f+j*1.35f,0,.92f,.11f,2.28f,plate);
                }
            }else{
                Part(0,top-.17f,0,3.81f,.24f,2.3f,Steel);
                Part(0,top*.52f,0,3.46f,top-.72f,2.1f,Dark);
                for(int i=-3;i<=3;i++)
                    Part(i*.44f,top*.52f,0,.18f,.82f,2.16f,trim,-28);
                for(int side=-1;side<=1;side+=2){
                    Part(side*1.72f,top*.5f,0,.27f,top,2.29f,plate);
                    Part(side*1.72f,top-.39f,0,.28f,.13f,2.34f,accent);
                }
                Part(0,top-.23f,0,2.6f,.054f,2.36f,accent);
            }
            return;
        }
        Part(0,.18f,0,3.83f,.34f,2.4f,Dark);
        Part(0,top*.49f,0,3.54f,top*.93f,2.11f,Steel);
        Part(0,top-.12f,0,3.79f,.24f,2.33f,plate);
        Part(0,top+.015f,0,2.44f,.043f,1.51f,Dark);
        for(int side=-1;side<=1;side+=2)
        {
            Part(side*1.65f,top*.5f,0,.26f,top+.054f,2.38f,Dark);
            Part(side*1.65f,top-.52f,0,.28f,.23f,2.39f,plate);
            Part(side*1.65f,top-.52f,0,.286f,.046f,2.4f,accent);
            Part(side*1.784f,top*.47f,0,.07f,top*.52f,1.5f,Dark);
            Part(0,top*.5f,side*1.074f,2.94f,top-.77f,.1f,Dark);
            Part(-.76f,top*.5f,side*1.13f,1.27f,top-.87f,.089f,plate);
            Part(-.76f,top*.5f,side*1.18f,.18f,top*.41f,.024f,Bone,27);
            Part(.7f,top-.58f,side*1.155f,1.28f,.078f,.044f,accent);
            for(int j=0;j<5;j++)
            {
                Part(.7f,.51f+j*(top-1.42f)*.24f,side*1.14f,1.24f,.067f,.064f,Steel);
                Part(side*1.835f,top*.5f,(j-2)*.24f,.08f,top*.4f,.12f,plate);
            }
            Part(side*.48f,top+.05f,0,.95f,.045f,.095f,accent);
        }
    }

    public void Build(Transform player)
    {
        scout=player;
        int map=MissionTravel.Map;
        var shader=Resources.Load<Shader>("ColonyWorks");
        material=new Material(shader){name="Field equipment"};
        material.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        material.SetColor("_Mist",map==3?new Color(.14f,.38f,.46f):map==4?new Color(.74f,.47f,.44f):new Color(.27f,.47f,.30f));
        accent=MissionTravel.Accent(map);accent.a=32;
        plate=map==3 ? new Color32(38,138,150,255) : map==4 ? new Color32(197,88,53,255):new Color32(112,143,69,255);
        int end=ColonyPath.End;
        if(map==16)ConstructArsenal();
        else if(map==15)ConstructPolar();
        else if(map==14)ConstructNeon();
        else if(GantryGuard.HasDecks(map))ConstructRockCut(map==13);
        else if(map==11) ConstructRusthaven();
        else if(map>=6) ConstructDeck(map);
        BuildTraversals();
        if (map==5 || map==6 || map==9) CavernPassage.Build(transform,map);
        if(map>=4) BuildSeal(ColonyPath.Final-1f);
        Solid(P(0,-.5f,(end-18)*.5f),P(78,1,end+20),"Ground",0,true);
        Solid(P(0,3,-18.48f),P(56,6,1),"Stern");
        Solid(P(0,3,end+.48f),P(56,6,1),"Apron");
        for(int sign=-1;sign<=1;sign+=2)
        {
            for(int z=-18;z<end;z+=2)
            {
                float Edge(float at)=>ColonyPath.Center(at)+sign*(ColonyPath.Width(at)+.54f);
                float left=Edge(z),right=Edge(z+2),dx=right-left;
                float high=6+ColonyTraversal.Height(z+1);
                Solid(P((left+right)*.5f,high*.5f,z+1),P(1.2f,high,Mathf.Sqrt(dx*dx+4)+.32f),
                    "Boundary",Mathf.Atan2(dx,2)*Mathf.Rad2Deg);
            }
        }
        for(int n=1;n<ColonyPath.Count;n++)
        {
            if(ColonyPath.Arena(n)){sectors.Add(null);continue;}
            float z=(n-1)*50;
            if(map==16){ArsenalBlock(n,z);continue;}
            if(map==15){PolarBlock(n,z);continue;}
            if(map==14){NeonBlock(n,z);continue;}
            if(map==13){FerrumBlock(n,z);continue;}
            if(map==12){HeliosBlock(n,z);continue;}
            if(map==11){RustDistrict(n,z);continue;}
            Junction(n,z);
            Cabinet(ColonyPath.Center(z+19)+ColonyPath.Cover(n,true),z+19,(map+n)%3);
            Cabinet(ColonyPath.Center(z+33)+ColonyPath.Cover(n,false),z+33,(map+n+2)%3);
            if(ColonyPath.Fork(n))
            {
                // Junctions have two traversable sides. A lit V indicates the fork.
                for (int k=-1;k<=1;k++) Cabinet(ColonyPath.Center(z+25)+k*3.82f,z+25,1);
                for (int j=-1;j<=1;j+=2) for (int k=-1;k<=1;k+=2)
                    Box(P(ColonyPath.Center(z+25)+j*4.05f,ColonyTraversal.Height(z+25)+1.44f+k*.33f,z+23.76f),1.25f,.144f,.06f,accent,-j*k*33);
            }
            sectors.Add(FinishStation("Station "+n));
        }
        if(map==3)
        {
            seal=Solid(P(0,3,248),P(45,6,1),"Pump lock");
            Box(P(0,2.85f,248),44,5.7f,.85f,Dark);
            for(int j=-7;j<=7;j++)
            {
                float x=j*2.88f;
                Box(P(x,2.76f,248),2.74f,5.4f,.94f,Steel);
                Box(P(x,3.41f,248),2.3f,3.1f,.98f,plate);
                Box(P(x,1.46f,248),2.67f,.09f,1.01f,accent);
            }
            bulkhead=Finish("Pump lock").transform;
        }
        FieldBays.Build(transform);
    }
    public void Open(HangarRoutes routes)
    {
        if(!seal || !seal.enabled)return;
        var b=seal.bounds;
        seal.enabled=false; routes.RefreshArea(b);
        HangarSignals.Emit(HangarSignals.Cue.Gate);
    }
    void LateUpdate()
    {
        if (seal && !seal.enabled && bulkhead && bulkhead.localPosition.y<6.45f)
            bulkhead.localPosition=Vector3.MoveTowards(bulkhead.localPosition,Vector3.up*6.45f,Time.deltaTime*6);
        if(!scout)return;
        float z=scout.position.z-DuneWorld.Origin;
        if(trains[0])MoveTrains();
        if(wings.Count!=0)CullWings();
        foreach(var room in rustRooms)
            room.enabled=Mathf.Abs(room.bounds.center.z-scout.position.z)<106;
        foreach (var b in bridges)
            b.enabled=Mathf.Abs(b.bounds.center.z-scout.position.z)<128+b.bounds.extents.z;
        for(int i=0;i<deck.Count;i++) deck[i].enabled=Mathf.Abs(z-(i*50+25))<152;
        for(int i=0;i<sectors.Count;i++)
            if(sectors[i]) sectors[i].enabled=Mathf.Abs(z-(i*50+25))<124;
    }
    void OnDestroy()
    {
        foreach(var m in owned) if(m) Destroy(m);
        if(heliosMetal)Destroy(heliosMetal);
        if(millGlow)Destroy(millGlow);
        if(neonAir)Destroy(neonAir);
        if(yardShadows)Destroy(yardShadows);
        if(arsenalLights)Destroy(arsenalLights);
        if(yardSoil)Destroy(yardSoil);
        if(material)Destroy(material);
    }
}
}
