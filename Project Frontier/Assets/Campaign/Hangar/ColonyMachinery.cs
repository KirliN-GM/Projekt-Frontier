namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Each station is one static mesh plus a small independent moving assembly.
// The same 12 x 3 footprint is used by the mission builder's collision grid.
public sealed class ColonyMachinery : MonoBehaviour
{
    readonly List<Vector3> v=new(4096),n=new(4096);
    readonly List<int> tri=new(6200);
    readonly List<Color32> colors=new(4096);
    static readonly Color32 Void=new(19,26,34,255), Iron=new(59,73,81,255), Grey=new(109,131,140,255),
        Bone=new(205,208,198,255), Hazard=new(243,143,45,255), Lamp=new(255,185,69,34);
    Color32 strip,plate;
    Transform arm;
    Mesh housing,mechanism;
    MeshRenderer batch,rotor;
    Vector3 pivot;
    int type;
    float phase;
    Material mat;
    Transform visitor;
    float checkAt;
    static Vector3 P(float x,float y,float z)=>new(x,y,z);

    public static void Place(Transform parent,int map,int sector,Vector3 localCentre)
        => Build(parent,map,sector,localCentre,0,1);

    internal static void Build(Transform parent,int map,int sector,Vector3 localCentre,float yaw,float span)
    {
        int kind=map<=2 ? (sector-1)%5 : (sector+map*3)%5;
        string title=kind switch{0=>"Induction turbine",1=>"Magnetic loading crane",2=>"Thermal exchangers",
            3=>"Orbital relay",_=>"Ore separator"};
        var t=new GameObject(title).transform;
        t.SetParent(parent,false);t.localPosition=localCentre;
        t.localRotation=Quaternion.Euler(0,yaw,0);
        t.localScale=P(span,1,1);
        var plant=t.gameObject.AddComponent<ColonyMachinery>();
        plant.Init(map,kind,sector);
    }

    void Init(int map,int kind,int seed)
    {
        type=kind;phase=seed*1.873f;
        mat=new Material(Resources.Load<Shader>("ColonyWorks")){name="Service machinery"};
        mat.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        strip=MissionTravel.Accent(map);
        mat.SetColor("_Mist",Color.Lerp(new Color(.07f,.13f,.19f),strip,.28f));
        strip.a=35;
        plate=map switch{1=>new(107,137,156,255),2=>new(198,137,86,255),3=>new(42,122,142,255),
            4=>new(220,210,185,255),5=>new(103,131,77,255),6=>new(164,198,214,255),
            7=>new(194,76,43,255),8=>new(199,152,58,255),9=>new(120,116,162,255),_=>new(147,66,92,255)};
        Box(0,.15f,0,11.98f,.30f,2.97f,Void);
        Box(0,.37f,0,11.77f,.18f,2.82f,Grey);
        Box(0,1.43f,0,11.72f,2.22f,2,Iron);
        for(int s=-1;s<=1;s+=2){
            float x=s*5.45f;
            Box(x,1.58f,0,1.04f,2.95f,2.88f,plate);
            Box(x,2.96f,0,1.10f,.16f,2.94f,Bone);
            Box(x,.65f,0,1.09f,.64f,2.93f,Void);
            for(int j=0;j<3;j++)Box(x+(j-1)*.27f,.64f,0,.13f,.56f,2.96f,Hazard,-18);
            Box(x,2.56f,0,.77f,.12f,2.91f,strip);
            for(int j=0;j<6;j++)Box(x,1.24f+.16f*j,0,.68f,.08f,2.93f,Iron);
            Box(0,.44f,s*1.429f,9.85f,.046f,.06f,strip);
            Box(0,2.87f,s*.79f,10,.21f,.31f,plate);
            for(int j=-4;j<=4;j++)Box(j*1.05f,2.9f,s*.8f,.14f,.29f,.42f,Iron);
            Box(s*5.97f,1.86f,0,.055f,.53f,2.29f,Void);
            for(int j=-2;j<=2;j++)Box(s*6,1.9f,j*.37f,.03f,.21f,.19f,j%2==0?strip:Grey);
        }
        switch(kind){
            case 0:
                for(int j=-1;j<=1;j++){
                    float x=j*3.23f;
                    Box(x,1.63f,0,3.15f,2.56f,2.18f,Void);
                    Ring(x,1.64f,1.18f,.18f,2.57f,plate,24);
                    Ring(x,1.64f,1.066f,.047f,2.62f,strip,24);
                    for(int i=0;i<8;i++){
                        float a=i*Mathf.PI/4;
                        Box(x+1.195f*Mathf.Cos(a),1.64f+1.195f*Mathf.Sin(a),0,.09f,.085f,2.64f,Bone);
                    }
                }
                // Drive shaft through the centre and two fixed screened intakes.
                for(int s=-1;s<=1;s+=2)for(int j=-3;j<=3;j++)
                    Box(s*3.23f+.269f*j,1.64f,0,.073f,1.97f-Mathf.Abs(j*j)*.082f,2.4f,Grey,18*s);
                pivot=P(0,1.64f,0);
                break;
            case 1:
                for(int i=-3;i<=3;i++){
                    float x=i*1.36f;
                    Box(x,1.32f,0,1.3f,1.67f,2.56f,plate);
                    Box(x,1.35f,0,1.07f,1.31f,2.64f,Void);
                    for(int j=-1;j<=1;j++)Box(x+j*.31f,1.36f,0,.21f,1.21f,2.68f,Iron);
                    Box(x,1.86f,0,.67f,.14f,2.71f,i%3==0?Lamp:Bone);
                }
                for(int s=-1;s<=1;s+=2){
                    Box(4.65f*s,3.7f,0,.4f,2.84f,1.12f,Hazard);
                    Box(4.58f*s,4.27f,0,.18f,1.59f,1.16f,Iron);
                    Box(4.07f*s,4.39f,0,.23f,1.50f,1.07f,Grey,-49*s);
                    Box(4.66f*s,5.25f,0,.26f,.24f,.44f,Lamp);
                }
                Box(0,4.99f,0,9.9f,.42f,1.15f,Hazard);
                Box(0,4.88f,0,9.88f,.11f,1.16f,Void);
                for(int j=-11;j<=11;j++)Box(j*.373f,5.04f,0,.15f,.23f,1.17f,Iron,-29);
                pivot=P(0,4.97f,0);
                break;
            case 2:
                for(int i=-2;i<=2;i++){
                    float x=i*1.94f;
                    float h=2.84f+(2-Mathf.Abs(i))*.51f;
                    Box(x,h*.5f,0,1.64f,h,2.08f,plate);
                    Box(x,h*.50f,0,1.31f,h-.38f,2.28f,Iron);
                    Box(x,h*.51f,0,.8f,h-.62f,2.48f,Void);
                    for(int s=-1;s<=1;s+=2)Box(x+s*.50f,h*.51f,0,.075f,h-.9f,2.49f,strip);
                    for(int j=0;j<6;j++)Box(x,.8f+j*.32f,0,1.62f,.095f,2.64f,Grey);
                    Box(x,h,0,1.74f,.25f,2.38f,Bone);
                    Box(x,h+.18f,0,.91f,.19f,1.1f,Void);
                }
                pivot=P(0,1.55f,0);
                break;
            case 3:
                for(int i=-2;i<=2;i++){
                    float x=i*1.89f;
                    Box(x,1.61f,0,1.81f,2.32f,2.11f,plate);
                    Box(x,1.6f,0,1.49f,1.75f,2.22f,Void);
                    for(int j=-2;j<=2;j++)Box(x+j*.26f,1.28f,0,.15f,.46f+.32f*Mathf.Sin(i+j),2.27f,strip);
                    Box(x,2.21f,0,1.12f,.09f,2.26f,strip);
                }
                Box(0,3.48f,0,.55f,1.64f,.66f,Grey);
                Box(0,3.69f,0,.61f,.13f,.72f,Lamp);
                pivot=P(0,4.46f,0);break;
            default:
                for(int s=-1;s<=1;s+=2){
                    Box(s*2.83f,1.7f,0,3.87f,2.32f,2.32f,plate);
                    Box(s*2.93f,1.64f,0,2.95f,1.82f,2.47f,Void);
                    for(int j=-2;j<=2;j++)Box(s*2.94f+j*.54f,1.6f,0,.26f,1.52f,2.59f,Grey,s*24);
                    Box(s*3.35f,2.63f,0,2.2f,.09f,2.49f,Lamp);
                    Box(s*3.09f,3.15f,0,2.0f,.84f,1.81f,Iron,22*s);
                }
                Ring(0,1.74f,1.34f,.20f,2.74f,Hazard,18);
                pivot=P(0,1.74f,0);break;
        }
        housing=Finish("Hull",Vector3.zero,out batch);
        if(kind==0 || kind==4){
            int blades=kind==0?8:12;
            for(int j=0;j<blades;j++){
                float angle=j*360f/blades, r=angle*Mathf.Deg2Rad;
                float x=.608f*Mathf.Cos(r),y=.608f*Mathf.Sin(r);
                Box(x,y,0,.84f,kind==0?.26f:.39f,2.34f,j%2==0?Grey:plate,angle+22);
                Box(x*1.51f,y*1.51f,0,.084f,.221f,2.38f,kind==0?Bone:Lamp,angle+22);
            }
            Ring(0,0,.201f,.23f,2.53f,Iron,10);
            Ring(0,0,.213f,.052f,2.6f,strip,12);
            Box(0,0,0,.19f,.19f,2.64f,Grey);
        }else if(kind==1){
            Box(0,0,0,1.78f,.59f,1.32f,Iron);
            Box(0,.04f,0,1.62f,.14f,1.38f,strip);
            for(int s=-1;s<=1;s+=2){
                Box(s*.56f,-.5f,0,.079f,1,.75f,Grey);
                Box(s*.91f,-1.47f,0,.15f,.8f,1.28f,Hazard);
                Box(s*.79f,-1.87f,0,.4f,.12f,1.3f,Hazard);
            }
            Box(0,-1.03f,0,2,.19f,1.31f,Void);
            Box(0,-1.50f,0,1.61f,.78f,1.21f,Bone);
            Box(0,-1.52f,0,.56f,.76f,1.25f,Iron);
            Box(0,-1.33f,0,.33f,.06f,1.27f,strip);
        }else if(kind==2){
            for(int j=-2;j<=2;j++)Box(1.94f*j,0,0,.61f,.14f,2.51f,strip);
        }else {
            for(int i=-4;i<=4;i++){
                float dx=i*.42f;
                Box(dx,0,-.18f*dx*dx,.39f,.94f,.105f,Bone);
                Box(dx,.01f,-.18f*dx*dx-.065f,.33f,.45f,.037f,Iron);
            }
            Box(0,0,-.5f,.14f,.14f,1.16f,Iron);
            Box(0,0,-1.05f,.24f,.24f,.24f,Lamp);
        }
        mechanism=Finish("Drive",pivot,out rotor);
        arm=rotor.transform;
        var player=FindAnyObjectByType<PlayerMovement>();if(player)visitor=player.transform;
        v.TrimExcess();n.TrimExcess();tri.TrimExcess();colors.TrimExcess();
    }
    void LateUpdate()
    {
        if(visitor && Time.time>=checkAt){
            checkAt=Time.time+.31f;
            var gap=(visitor.position-transform.position).sqrMagnitude;
            float limit=LocalGameSettings.Quality==0?45:76;
            batch.enabled=rotor.enabled=gap<limit*limit;
        }
        if(!rotor.enabled || Time.timeScale<=0)return;
        float t=IndustrialPower.MotorTime+phase;
        switch(type){
            case 0:case 4:arm.localRotation=Quaternion.Euler(0,0,t*(type==0?118:-48));break;
            case 1:arm.localPosition=pivot+P(3.21f*Mathf.Sin(.71f*t),0,0);break;
            case 2:arm.localPosition=pivot+P(0,.61f*Mathf.Sin(2.1f*t),0);break;
            default:arm.localRotation=Quaternion.Euler(0,t*44,9);break;
        }
    }
    void Ring(float x,float y,float r,float w,float depth,Color32 tint,int pieces)
    {
        for(int i=0;i<pieces;i++){
            float a=360f*i/pieces;
            Box(x+r*Mathf.Cos(a*Mathf.Deg2Rad),y+r*Mathf.Sin(a*Mathf.Deg2Rad),0,w,
                (r+.5f*w)*2*Mathf.Tan(Mathf.PI/pieces)+.008f,depth,tint,a);
        }
    }
    void Box(float x,float y,float z,float w,float h,float d,Color32 tint,float tilt=0)
    {
        Quaternion rot=Quaternion.Euler(0,0,tilt);
        Vector3 u=rot*Vector3.right*(.5f*w),b=Vector3.forward*(d*.5f),a=rot*Vector3.up*(.5f*h);
        var p=P(x,y,z);
        Quad(p+b,u,a,tint);Quad(p-b,-u,a,tint);
        Quad(p+u,a,b,tint);Quad(p-u,-a,b,tint);
        Quad(p+a,b,u,tint);Quad(p-a,-b,u,tint);
    }
    void Quad(Vector3 p,Vector3 a,Vector3 b,Color32 tint)
    {
        int i=v.Count;
        v.Add(p-a-b);v.Add(p+a-b);v.Add(p+a+b);v.Add(p-a+b);
        var normal=Vector3.Cross(a,b).normalized;
        for(int k=0;k<4;k++){n.Add(normal);colors.Add(tint);}
        tri.Add(i);tri.Add(i+1);tri.Add(i+2);tri.Add(i);tri.Add(i+2);tri.Add(i+3);
    }
    Mesh Finish(string label,Vector3 pos,out MeshRenderer draw)
    {
        var g=new GameObject(label,typeof(MeshFilter),typeof(MeshRenderer));
        g.transform.SetParent(transform,false);
        g.transform.localPosition=pos;
        var m=new Mesh{name=label};
        m.SetVertices(v);m.SetNormals(n);m.SetColors(colors);m.SetTriangles(tri,0);
        m.UploadMeshData(true);
        g.GetComponent<MeshFilter>().sharedMesh=m;
        draw=g.GetComponent<MeshRenderer>();draw.sharedMaterial=mat;
        draw.shadowCastingMode=ShadowCastingMode.Off;draw.receiveShadows=false;
        v.Clear();n.Clear();tri.Clear();colors.Clear();return m;
    }
    void OnDestroy(){if(housing)Destroy(housing);if(mechanism)Destroy(mechanism);if(mat)Destroy(mat);}
}
}
