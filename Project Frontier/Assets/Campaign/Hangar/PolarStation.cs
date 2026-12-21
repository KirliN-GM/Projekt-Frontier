namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Polar Station. The broken rim follows the collision survey every two metres.
// All coordinates are local to the landing apron, including the snow shader.
public sealed partial class ColonyWorks
{
    static readonly Color32
        Powder=new(208,233,247,162), Cap=new(231,248,255,255),
        Glacier=new(95,177,204,101), PressureGlass=new(20,103,141,98),
        PolarBlue=new(39,70,94,255), PolarTrim=new(109,147,163,255),
        Rescue=new(247,102,31,255), SOS=new(255,148,49,32), IceLamp=new(89,242,252,31);

    MeshRenderer PolarMesh(string label)
    {
        var m=Finish("Polar / "+label);
        m.sharedMaterial=heliosMetal;
        return m;
    }

    // Low-poly tapered shells. Winding is the same for domes and ice spires.
    void PolarCone(Vector3 p,float bottom,float top,float height,Color32 paint,int count=12)
    {
        Vector3 Edge(int i)
        {
            float a=2*PI*i/count;
            return P(Sin(a),0,Cos(a));
        }
        for(int i=0;i<count;i++)
        {
            Vector3 a=Edge(i),b=Edge(i+1),up=Vector3.up*height;
            int k=pos.Count;
            pos.Add(p+a*bottom);pos.Add(p+b*bottom);pos.Add(p+up+b*top);pos.Add(p+up+a*top);
            Vector3 normal=Vector3.Cross(pos[k+1]-pos[k],pos[k+3]-pos[k]).normalized;
            for(int j=0;j<4;j++){normals.Add(normal);colors.Add(paint);}
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            if(top>0){indices.Add(k);indices.Add(k+2);indices.Add(k+3);}
        }
    }

    void PolarRing(Vector3 p,float radius,float thickness,int steps,Color32 paint,int stride=1)
    {
        for(int i=0;i<steps;i+=stride)
        {
            float angle=i*360f/steps;
            Vector3 r=Quaternion.Euler(0,angle,0)*Vector3.forward;
            Quad(p+r*radius,r*(thickness*.5f),P(r.z,0,-r.x)*(.986f*radius*Tan(PI/steps)),paint);
        }
    }

    void ConstructPolar()
    {
        var sky=new Color(.38f,.58f,.72f);
        material.SetColor("_Mist",sky);
        plate=PolarBlue;
        heliosMetal=new Material(Resources.Load<Shader>("PolarIce")){name="Polar / glacial shelf"};
        heliosMetal.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        heliosMetal.SetTexture("_Grain",Resources.Load<Texture2D>("DuneSandField"));
        heliosMetal.SetFloat("_Detail",FrontierQuality.Level);
        StartShadowMask(heliosMetal);
        var orbital=GameObject.Find("OrbitalSky");
        if(orbital)orbital.SetActive(false);
        var rig=FindAnyObjectByType<HangarCamera>();
        if(rig && rig.TryGetComponent(out Camera lens))
        {
            lens.clearFlags=CameraClearFlags.SolidColor;
            lens.backgroundColor=sky;
        }
        for(int n=1;n<=ColonyPath.Count;n++)
        {
            bool arena=n==ColonyPath.Count;
            int z=(n-1)*50, start=n==1?-18:z, end=arena?ColonyPath.End:z+50;
            Quad(P(0,0,(start+end)*.5f),P(0,0,(end-start)*.5f),P(72,0,0),Powder);
            for(int s=-1;s<=1;s+=2)
            {
                for(int t=start;t<end;t+=2)
                {
                    float a=ColonyPath.Width(t),b=ColonyPath.Width(t+2);
                    float yaw=Atan2(s*(b-a),2)*Rad2Deg;
                    var edge=P(s*(a+b)*.5f,0,t+1);
                    float h=1.1f+.52f*Cos(t*.36f+s)+.32f*Sin(.72f*t);
                    float len=DistanceXZ(b-a,2)+.18f;
                    Shadow(edge+P(s*.57f,0,0),yaw,1.3f,len,.76f,.91f);
                    if(s<0)Shadow(edge+P(h*.8f,0,h*.6f),yaw,1.7f,len,.52f,.87f);
                    SalvageBlock(edge+P(s*.57f,h*.5f,0),1.2f,h,len,yaw,Glacier);
                    SalvageBlock(edge+P(s*.58f,h+.01f,0),1.27f,.17f,len,yaw,Cap);
                    if(t%8==0)
                    {
                        Box(edge+P(0,1.08f,0),.28f,2.16f,.31f,PolarBlue);
                        Box(edge+P(0,1.87f,0),.32f,.46f,.34f,SOS);
                    }
                }
                for(int t=start;t<end;t+=5)
                {
                    float h=4.2f+2.2f*Sin(.39f*t+s)+1.2f*Cos(.57f*t);
                    Vector3 p=P(s*(ColonyPath.Width(t)+4),-.65f,t+2);
                    PolarCone(p,3.8f,2,h,Glacier,7);
                    PolarCone(p+Vector3.up*h,2.08f,0,1.6f,Powder,7);
                    PolarCone(P(39*s,0,t),11,0,7+2*h,Powder,6);
                }
                if(arena)PolarCore(P(s*28,0,z+34));
                else
                {
                    var hub=P(29*s,0,z+25);
                    PolarCone(hub,7,6,6,PolarBlue);
                    PolarCone(hub+Vector3.up*6,6,6,.47f,IceLamp);
                    PolarCone(hub+Vector3.up*6.47f,6,4.2f,3.8f,Cap);
                    PolarCone(hub+Vector3.up*10.27f,4.2f,0,1.61f,Cap);
                    if((n+s)%3==0)PolarMast(hub+Vector3.up*11);
                }
            }
            if(arena)
            {
                Vector3 p=P(0,.026f,z+33);
                PolarCone(p-Vector3.up*.016f,18,0,.005f,PolarBlue,48);
                PolarRing(p,17,1.24f,48,PolarTrim);
                PolarRing(p+Vector3.up*.01f,16.75f,.19f,48,IceLamp,2);
                PolarRing(p,13,.24f,48,Rescue,2);
                PolarRing(p,7.8f,.58f,36,PressureGlass);
                PolarRing(p,7,.1f,36,IceLamp);
                for(int k=0;k<6;k++)
                {
                    float a=k*60;
                    var r=Quaternion.Euler(0,a,0)*Vector3.forward;
                    SalvageBlock(p+r*11,.28f,.01f,5.25f,a,IceLamp);
                    SalvageBlock(p+r*15,.89f,.01f,2.28f,a,Dark);
                    SalvageBlock(p+r*15+Vector3.up*.012f,.28f,.01f,1.57f,a,SOS);
                }
                PolarCore(P(0,0,end+7));
            }
            else
            {
                for(int t=start;t<end;t+=5)
                    for(int s=-1;s<=1;s+=2)
                    {
                        Quad(P(4.21f*s,.015f,t+1.6f),P(0,0,1.32f),P(.077f,0,0),PolarBlue);
                        Quad(P(4.21f*s,.016f,t+3.46f),P(0,0,.33f),P(.092f,0,0),Rescue);
                    }
                for(int k=0;k<3;k++)for(int s=-1;s<=1;s+=2)
                    Quad(P(s*.69f,.026f,z+2-k*.72f),P(-.63f*s,0,.41f),P(0,0,-.119f*s),k==0?Rescue:PolarBlue);
                if(n==11)
                {
                    var pad=P(0,.02f,z+25);
                    PolarRing(pad,6.6f,.49f,36,Rescue);
                    for(int k=-1;k<=1;k+=2)Box(pad+P(1.65f*k,0,0),.76f,.018f,6,PolarBlue);
                    Box(pad,3,.019f,.82f,PolarBlue);
                }
            }
            deck.Add(PolarMesh("shelf "+n));
        }
    }

    void PolarCore(Vector3 at)
    {
        PolarCone(at,6,4,3,PolarBlue);
        PolarCone(at+Vector3.up*3,4,4,12,PressureGlass);
        for(int k=0;k<10;k++)
        {
            float a=k*36;
            Vector3 v=Quaternion.Euler(0,a,0)*Vector3.forward;
            SalvageBlock(at+v*4.05f+Vector3.up*9,1.2f,12,.89f,a,PolarBlue);
            SalvageBlock(at+v*4.56f+Vector3.up*9,.28f,10,.21f,a,IceLamp);
        }
        for(int k=0;k<4;k++)
        {
            Vector3 c=at+Vector3.up*(3.25f+3.9f*k);
            PolarCone(c,4.79f,4.79f,.58f,Rescue,20);
            PolarCone(c+Vector3.up*.58f,4.8f,4.51f,.27f,Cap,20);
        }
        PolarCone(at+Vector3.up*15,4.6f,0,1.4f,Cap,20);
        PolarMast(at+Vector3.up*16);
    }

    void PolarMast(Vector3 at)
    {
        for(int k=0;k<3;k++)
        {
            Box(at+P(0,1.4f+k*2.7f,0),.44f,2.73f,.44f,k%2==0?Rescue:Cap);
            Box(at+P(0,2.55f+k*2.7f,0),2.95f-.82f*k,.16f,.24f,Dark);
            for(int s=-1;s<=1;s+=2)
                Box(at+P(s*(1.34f-.41f*k),2.55f+k*2.7f,0),.16f,.66f,.18f,IceLamp);
        }
        Box(at+P(0,8.35f,0),.34f,.57f,.34f,SOS);
    }

    // Leave the objective lane and the perimeter flank open. Each utility
    // island has a solid plinth plus a low projecting shelter on one end.
    void PolarIsland(int n,int bay,Vector3 c)
    {
        int side=bay%2==0?-1:1, reverse=bay<2?-1:1;
        int kind=n is 9 or 10?3:n==1 && bay==0?4:(n+bay)%3;
        float h=kind==1?1.48f:kind==3?2.45f:3.18f;
        void Part(float x,float y,float z,float w,float height,float d,Color32 paint,float tilt=0)
            =>Box(c+P(side*x,y,reverse*z),w,height,d,paint,tilt*side);
        Shadow(c,0,4.29f,5.91f,.92f,.86f);
        Shadow(c+P(side*2.84f,0,2.38f*reverse),0,1.6f,1.15f,.78f,.7f);
        for(int k=1;k<=4;k++)
            Shadow(c+P(.19f*k*h,0,.165f*k*h),0,4.26f,5.8f,.69f-.031f*k,.43f);
        if(kind==4)Shadow(c+P(5.1f,0,4.5f),49,.41f,7.36f,.59f,.27f);
        Solid(c+P(0,h*.5f,0),P(4.2f,h,5.8f),"Polar equipment");
        Solid(c+P(side*2.84f,.72f,2.38f*reverse),P(1.48f,1.44f,.98f),"Polar wing");
        Part(0,.15f,0,4.35f,.3f,5.95f,Dark);
        Part(2.84f,.72f,2.38f,1.48f,1.44f,.98f,PolarBlue);
        Part(2.84f,1.44f,2.38f,1.52f,.12f,1,Cap);
        Part(2.85f,1.19f,2.38f,1.53f,.12f,1.03f,Rescue);
        if(kind==3)
        {
            // Three capsules per rack. Reserve racks face the occupied ones.
            Part(.87f,1.28f,0,2.42f,2.08f,5.74f,PolarBlue);
            for(int j=-1;j<=1;j++)
            {
                float t=j*1.86f;
                Part(-1.07f,1.23f,t,1.95f,1.96f,1.66f,Dark);
                Part(-1.51f,1.5f,t,1.24f,1.58f,1.31f,PressureGlass);
                Part(-1.58f,1.57f,t,1.2f,1.57f,.86f,Glacier);
                Part(-2.01f,.43f,t,.31f,.64f,1.58f,Cap);
                Part(-2.18f,1.13f,t,.07f,.13f,.61f,IceLamp);
                Part(-1.46f,2.38f,t,1.42f,.09f,.69f,IceLamp);
            }
            Part(.82f,2.4f,0,2.54f,.22f,5.78f,Cap);
            Part(.82f,2.53f,0,.49f,.04f,1.88f,Rescue);
            Part(.82f,2.53f,0,1.84f,.04f,.47f,Rescue);
        }
        else if(kind==2)
        {
            for(int k=-1;k<=1;k+=2)
            {
                var tank=c+P(0,.28f,k*1.4f);
                PolarCone(tank,1.39f,1.39f,2.45f,PolarTrim);
                PolarCone(tank+Vector3.up*2.45f,1.39f,0,.46f,Cap);
                for(int j=0;j<3;j++)
                    PolarCone(tank+Vector3.up*(.19f+j),1.43f,1.43f,.16f,j==1?IceLamp:Dark);
                Part(1.79f,1.28f,k*1.45f,.52f,2.18f,2.69f,Rescue);
                Part(-1.79f,1.24f,k*1.45f,.46f,2.07f,.46f,Dark);
                Part(-1.79f,2.31f,k*1.45f,.48f,.23f,.48f,SOS);
            }
            Part(0,1.96f,0,4.15f,.31f,.29f,PolarBlue);
        }
        else
        {
            Part(0,h*.5f,0,4.16f,h-.09f,5.63f,kind==1?Rescue:PolarBlue);
            for(int j=-2;j<=2;j++)
            {
                Part(-2.06f,h*.58f,j*1.09f,.14f,h*.54f,.97f,Dark);
                Part(-2.14f,h*.6f,j*1.09f,.06f,h*.36f,.81f,kind==1?PolarTrim:PressureGlass);
                Part(-2.17f,h*.77f,j*1.09f,.08f,.1f,.77f,kind==1?Cap:SOS);
                Part(0,h,j*1.09f,4.25f,.19f,1.03f,Cap);
            }
            for(int s=-1;s<=1;s+=2)
            {
                Part(s*1.77f,h*.5f,0,.39f,h,5.84f,PolarTrim);
                Part(s*1.77f,h+.11f,0,.24f,.05f,5.85f,Dark);
                Part(0,h*.5f,s*2.84f,2.64f,h*.83f,.1f,Dark);
                for(int j=0;j<5;j++)
                    Part(0,h*(.2f+j*.14f),s*2.92f,2.4f,h*.081f,.08f,j==4?IceLamp:PolarTrim);
            }
            if(kind==4)
            {
                PolarMast(c+Vector3.up*h);
                for(int s=-1;s<=1;s+=2)
                    Part(0,h+.18f,s*1.94f,2.95f,.07f,.53f,Rescue);
            }
            else if(kind==0)
            {
                for(int k=-1;k<=1;k+=2)
                {
                    Vector3 fan=c+P(0,h+.16f,k*1.29f);
                    PolarCone(fan,1.1f,0,.08f,PolarBlue);
                    PolarRing(fan+Vector3.up*.11f,1.01f,.17f,16,PolarTrim);
                    for(int j=0;j<4;j++)SalvageBlock(fan+Vector3.up*.12f,1.77f,.04f,.23f,45*j,Dark);
                }
            }
        }
        wings.Add(PolarMesh("equipment "+n+"."+bay));
    }

    void PolarBlock(int n,float z)
    {
        if(ColonyTraversal.Switchback(n))
        {
            Shadow(P(1,0,z+26),0,13,4.8f,.74f,.72f);
            Solid(P(0,1.56f,z+25),P(12,3.12f,3),"Polar exchanger");
            Box(P(0,1.56f,z+25),12,3.12f,3,PolarBlue);
            for(int i=-5;i<=5;i++)
            {
                Box(P(i*1.07f,1.49f,z+25),.68f,2.61f,3.08f,PolarTrim);
                Box(P(i*1.07f,2.32f,z+25),.54f,.21f,3.15f,IceLamp);
                Box(P(i*1.07f,3.16f,z+25),.94f,.22f,3.14f,Cap);
            }
            Switchback(z,ColonyPath.Side(n));
        }
        else
        {
            for(int bay=0;bay<4;bay++)
                PolarIsland(n,bay,P((bay%2==0?-1:1)*11.89f,0,z+(bay<2?14:36)));
            if(GantryGuard.HasBridge(15,n))
            {
                Gantry(z);
                Shadow(P(3.2f,0,z+27.9f),0,5.45f,18.75f,.63f,.44f);
                Shadow(P(0,0,z+25),0,5.74f,34,.43f,1.34f);
                for(int s=-1;s<=1;s+=2)
                    Shadow(P(1.64f,0,z+25+13.2f*s+1.4f),-s*19,5.31f,s==1?7.3f:12.95f,.6f,.63f);
                for(int s=-1;s<=1;s+=2)
                {
                    Box(P(s*2.61f,4.42f,z+25),.24f,.16f,17.92f,Rescue);
                    for(int j=-4;j<=4;j++)
                        Box(P(s*2.61f,4.52f,z+25+j*2),.22f,.054f,1.05f,IceLamp);
                }
            }
            else
            {
                for(int s=-1;s<=1;s+=2)
                {
                    var p=P(5.82f*s,.65f,z+25+s*(n==11?-3.1f:3.1f));
                    Shadow(p+P(.46f,0,.52f),0,3.8f,1.93f,.72f,.42f);
                    Solid(p,P(3.14f,1.3f,1.02f),"Polar barrier");
                    Box(p,3.14f,1.3f,1.02f,PolarBlue);
                    Box(p+P(0,.65f,0),3.16f,.12f,1.04f,Cap);
                    for(int j=-2;j<=2;j++)
                        Box(p+P(j*.56f,.06f,0),.34f,.78f,1.06f,Rescue,-24);
                }
            }
        }
        if(n==ColonyPath.Count-1)FinishShadowMask();
        sectors.Add(PolarMesh("crossing "+n));
    }

#if UNITY_EDITOR
    void CheckPolar()
    {
        if(!yardShadows || stamps!=null || !heliosMetal || !heliosMetal.shader.isSupported || deck.Count!=12 ||
           wings.Count!=40 || sectors.Count!=11 || CampaignRules.Indoor(15) ||
           Physics.CheckSphere(ColonyPath.Point(6),.56f,LayerMask.GetMask("ArenaObstacle"),QueryTriggerInteraction.Ignore))
            throw new System.InvalidOperationException("Polar Station / deployment");
        int count=0;
        void Check(MeshRenderer r)
        {
            var mesh=r.GetComponent<MeshFilter>().sharedMesh;
            if(!mesh || mesh.vertexCount<100 || mesh.vertexCount>=65000 || r.sharedMaterial!=heliosMetal)
                throw new System.InvalidOperationException("Polar Station / mesh "+r.name);
            count+=mesh.vertexCount;
        }
        foreach(var room in wings)Check(room);
        foreach(var span in sectors)Check(span);
        foreach(var surface in deck)Check(surface);
        Debug.Log($"Frontier / Polar Station / OK / {wings.Count} bays, {count} vertices, {deck.Count} sectors");
    }
#endif
}
}
