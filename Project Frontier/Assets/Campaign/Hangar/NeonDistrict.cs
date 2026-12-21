namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Night Arcade. Each pair of addresses faces a central avenue. The wide
// crossings are also fire lanes below the pedestrian bridges.
public sealed partial class ColonyWorks
{
    static readonly int[,] Addresses={
        {2,5,0,1},{4,3,7,6},{6,4,0,5},{1,2,7,0},{6,5,3,4},
        {2,7,1,3},{4,6,0,1},{-1,-1,-1,-1},{5,3,2,5},{7,1,6,4},{0,5,3,7}
    };
    static readonly Color32
        NFrame=new(47,62,95,255),NGasket=new(17,23,48,255),NBlue=new(46,189,255,38),
        NTeal=new(40,251,198,38),NPink=new(255,32,144,38),NAmber=new(255,171,54,38),
        NAlloy=new(105,119,150,110),NPaint=new(255,208,85,207);

    // Mirror alternating curves so the centerline is continuous across the
    // 50 metre boundaries. The pedestrian route and checkpoints stay level.
    static float Avenue(int n,float t)
    {
        if(n==12 || t<0 || t>=50 || n==8)return 0;
        float bend=n%2==1?-1:1;
        return bend*(n==1?4.7f:2.6f)*SmoothStep(0,1,t/7)*SmoothStep(1,0,(t-10)/11);
    }

    // Pool the small optical halos into one draw per visible section. Each
    // vertex stores its offset from the optical center in UV, in metres.
    // The depth test hides them behind walls without individual point lights.
    Material neonAir;
    readonly System.Collections.Generic.List<Vector2> flareUV=new(384);
    void Flare(Vector3 at,float radius,Color32 tint)
    {
        if(FrontierQuality.Level==0)return;
        Quad(at,Vector3.right*radius,Vector3.up*radius,tint);
        for(int i=pos.Count-4;i<pos.Count;i++)
        {
            flareUV.Add(new Vector2(pos[i].x-at.x,pos[i].y-at.y));
        }
    }

    void FinishHalos(int n)
    {
        if(flareUV.Count==0)return;
        if(!neonAir)neonAir=new Material(Resources.Load<Shader>("NeonAir")){name="Arcade | sign halos"};
        var clouds=Finish("Arcade / signs "+n,flareUV);
        clouds.sharedMaterial=neonAir;
        bridges.Add(clouds);
        flareUV.Clear();
    }

    void ShopHalos(int n,float z)
    {
        if(FrontierQuality.Level==0 || ColonyTraversal.Switchback(n))return;
        for(int b=0;b<4;b++)
        {
            int side=b%2==0?-1:1;
            float x=n==1 && b==0?-12.65f:side*11.6f;
            float street=z+(b<2?14:36);
            void Front(float lateral,float y,float depth,float radius,Color32 tint)
                =>Flare(P(x-depth*side,y,street+lateral*side),radius,tint);
            switch(Addresses[n-1,b])
            {
                case 0:
                    for(int i=0;i<4;i++)Front((1.5f-i)*1.71f,3.8f,3.16f,2.38f,NPink);
                    Front(-2.31f,1.52f,3.05f,1.46f,NBlue);
                    break;
                case 1:
                    for(int i=-1;i<=1;i++)Front(i*2.12f,2.36f,3.83f,1.95f,NAmber);
                    break;
                case 2:
                    for(int i=-1;i<=1;i++)Front(i*1.35f,2.93f,1.91f,1.65f,NPink);
                    break;
                case 3:
                    for(int k=0;k<6;k++)
                    {
                        float a=k*PI/3;
                        Front(1.7f*Cos(a),2.1f,1.7f*Sin(a),2.26f,NBlue);
                        Front(1.73f*Cos(a),4.04f,1.73f*Sin(a),2.04f,NAmber);
                    }
                    break;
                case 4:
                    for(int i=-1;i<=1;i++)Front(.53f+i*1.49f,3.54f,2.71f,2.17f,NBlue);
                    break;
                case 5:
                    for(int j=-1;j<=1;j+=2)Front(j*1.76f,4.52f,0,2.47f,NTeal);
                    break;
                case 6:
                    for(int i=-1;i<=1;i++)Front(i*1.5f,4.24f,3.73f,2.15f,new Color32(255,45,43,38));
                    break;
                case 7: Front(0,2.82f,3.16f,3.31f,NPink);break;
            }
        }
        FinishHalos(n);
    }

    void ConstructNeon()
    {
        var mist=new Color(.018f,.023f,.082f);
        material.SetColor("_Mist",mist);
        plate=NFrame;
        heliosMetal=new Material(Resources.Load<Shader>("NeonStreet")) { name="Night Arcade / street" };
        heliosMetal.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        heliosMetal.SetTexture("_Grain",Resources.Load<Texture2D>("DuneSandField"));
        var orbital=GameObject.Find("OrbitalSky");
        if(orbital)orbital.SetActive(false);
        var rig=FindAnyObjectByType<HangarCamera>();
        if(rig && rig.TryGetComponent(out Camera lens))
        {
            lens.clearFlags=CameraClearFlags.SolidColor;
            lens.backgroundColor=mist;
        }
        NeonTrain();
        for(int n=1;n<=12;n++)
        {
            float z=(n-1)*50;
            int first=n==1?-18:0,last=n==12?ColonyPath.End-550:50;
            Quad(P(0,0,z+(first+last)*.5f),P(0,0,(last-first)*.5f),P(34,0,0),new Color32(97,116,151,183));
            if(n!=12)NeonRoad(n,z,first);
            else NeonSquare(z);
            NeonSkyline(n,z,first,last);
            var section=Finish("Night Arcade / Avenue "+n);
            section.sharedMaterial=heliosMetal;
            deck.Add(section);
            FinishLight(n);
            foreach(var bulb in lamps)Flare(bulb.center,1.29f,bulb.color);
            lamps.Clear();
            FinishHalos(n);
        }
    }

    // One articulated service train on each side, sharing a small mesh.
    // The loop wraps beyond both ends of the playable route.
    readonly Transform[] trains=new Transform[2];
    int trainDetail=-1;
    void NeonTrain()
    {
        for(int i=-1;i<=1;i++)
        {
            float z=i*6.37f;
            Box(P(0,.15f,z),2.52f,1.56f,6.12f,NGasket);
            Box(P(0,.33f,z),2.61f,.69f,6.17f,new Color32(42,91,157,80));
            Box(P(0,.82f,z),2.66f,.32f,6.16f,NFrame);
            Box(P(0,.997f,z),1.79f,.21f,4.58f,NAlloy);
            Box(P(0,1.11f,z),1.43f,.04f,3.8f,NGasket);
            for(int j=-5;j<=5;j++)
                Box(P(0,1.14f,z+j*.298f),1.31f,.035f,.138f,NFrame);
            for(int s=-1;s<=1;s+=2)
            {
                Box(P(s*1.263f,-.21f,z),.1f,.137f,6.15f,i==0?NPink:NTeal);
                for(int k=-3;k<=3;k++)
                    Box(P(s*1.302f,.34f,z+k*.925f),.062f,.71f,.117f,NGasket);
                Box(P(s*.93f,-.2f,z+3.1f),.45f,.13f,.073f,NAmber);
                Box(P(s*.93f,-.2f,z-3.1f),.45f,.13f,.073f,NPink);
            }
        }
        var train=Finish("Arcade / blue line");
        train.sharedMaterial=heliosMetal;
        trains[0]=train.transform;
        trains[1]=Instantiate(train,transform,false).transform;
        trains[1].localRotation=Quaternion.Euler(0,180,0);
        MoveTrains();
    }

    // Capture the time of the power cut once, so both vehicles coast to
    // rest without jumping to a new phase when the game is paused or resumed.
    const float BrakeDuration=1.6f;
    float powerCut=-1;
    internal void BrakeTrams(){if(powerCut<0)powerCut=Time.time;}

    static float RailTime(float now,float cut)
    {
        if(cut<0)return now;
        float dt=Clamp(now-cut,0,BrakeDuration);
        return cut+dt*(1-.5f*dt/BrakeDuration);
    }

    void MoveTrains()
    {
        if(trainDetail!=FrontierQuality.Level)
        {
            trainDetail=FrontierQuality.Level;
            heliosMetal.SetFloat("_Detail",trainDetail);
        }
        float length=ColonyPath.End+212;
        float clock=RailTime(Time.time,powerCut);
        for(int i=0;i<2;i++)
        {
            float progress=Repeat(114+i*321+clock*(20+i*3),length);
            float station=i==0?progress-110:length-progress-110;
            var car=trains[i];
            car.localPosition=P(i==0?-20.7f:20.7f,8.35f,station);
            bool show=Abs(car.position.z-scout.position.z)<106;
            if(show!=car.gameObject.activeSelf)car.gameObject.SetActive(show);
            if(show && powerCut<0)FieldAudio.Tram(car);
        }
    }

    void NeonRoad(int n,float z,int first)
    {
        const float width=3.55f;
        var road=new Color32(55,76,108,195);
        Quad(P(0,.009f,z+25),P(0,0,3.8f),P(26,0,0),road);
        for(int i=first;i<50;i++)
        {
            float a=Avenue(n,i),b=Avenue(n,i+1);
            Vector3 at=P((a+b)*.5f,.024f,z+i+.5f),u=P((b-a)*.5f,0,.5f);
            Quad(at,u,P(width,0,0),road);
            if(i>=21 && i<29)continue;
            for(int s=-1;s<=1;s+=2)
            {
                var rim=at+P(s*width,.004f,0);
                Quad(rim,u,P(.19f,0,0),NGasket);
                Quad(rim+P(.037f*s,.008f,0),u*.988f,P(.123f,0,0),NAlloy);
                if(i%4==0)Quad(rim+P(-.08f*s,.012f,0),u*.39f,P(.037f,0,0),NPaint);
            }
        }
        // Curved street corners, interrupted for storm drains.
        for(int s=-1;s<=1;s+=2)for(int t=-1;t<=1;t+=2)
        {
            float edge=z+25+t*3.8f;
            Box(P(14.55f*s,.039f,edge),18.6f,.054f,.28f,NFrame);
            Quad(P(14.55f*s,.07f,edge),P(0,0,.033f),P(9.29f,0,0),NAlloy);
            for(int k=0;k<8;k++)
            {
                float f=(k+.5f)*PI/16;
                Vector3 p=P(s*(5.25f-1.7f*Cos(f)),.032f,edge+t*(1.7f-1.7f*Sin(f)));
                SalvageBlock(p,.33f,.068f,.352f,-s*t*f*Rad2Deg,NFrame);
                if(k%2==0)SalvageBlock(p,.16f,.09f,.074f,-s*t*f*Rad2Deg,NPaint);
            }
            for(int j=0;j<2;j++)
            {
                float x=(j==0?5.7f:15.8f)*s;
                NeonLamp(P(x,0,edge+.535f*t),n+s+t+j);
                NeonDrain(P(x-s*1.35f,.036f,edge-t*.57f),90);
            }
            if(FrontierQuality.Level>0)NeonDrain(P(10.21f*s,.017f,edge+t*.69f),0);
        }
        // Twin bars and inset yellow reflective paint, with worn edges in the shader.
        void Crossing(float x,float at,bool along)
        {
            for(int j=-3;j<=3;j++)for(int k=-1;k<=1;k+=2)
            {
                var p=P(x+(along?j*.717f:k*.677f),.048f,z+at+(along?k*.677f:j*.717f));
                Quad(p,P(0,0,along?.553f:.197f),P(along?.197f:.553f,0,0),NPaint);
            }
        }
        Crossing(-8.68f,25,false);
        Crossing(0,20.06f,true);
        if(n%2==1)Crossing(Avenue(n,7),7,true);
        else Crossing(10.8f,25,false);
        for(int s=-1;s<=1;s+=2)
        for(int i=0;i<4;i++)
        {
            float at=3+14*i,x=Avenue(n,at);
            if(Abs(x)>1 && Sign(x)==s)continue;
            NeonDrain(P(x+s*3.05f,.046f,z+at),0);
            if(i%2==1)NeonLamp(P(x+s*4.85f,0,z+at),n+i+s);
        }
    }

    void NeonDrain(Vector3 p,float yaw)
    {
        SalvageBlock(p, .63f,.033f,1.66f,yaw,NAlloy);
        SalvageBlock(p+P(0,.016f,0),.55f,.036f,1.55f,yaw,NGasket);
        if(FrontierQuality.Level==0)return;
        for(int k=-5;k<=5;k++)
            SalvageBlock(p+Quaternion.Euler(0,yaw,0)*P(0,.041f,.131f*k),.52f,.021f,.037f,yaw,NFrame);
    }

    readonly System.Collections.Generic.List<(Vector3 center,Color32 color)> lamps=new(16);
    void NeonLamp(Vector3 p,int seed)
    {
        int id=(seed+32)%4;
        Color32 lit=id==0?NPink:id==1?NTeal:id==2?NBlue:NAmber;
        var tint=new Color32((byte)(lit.r*lit.r/1100),(byte)(lit.g*lit.g/1190),(byte)(lit.b*lit.b/935),0);
        float dir=-Sign(p.x);
        lamps.Add((p+P(.55f*dir,2.43f,0),lit));
        Box(p+P(0,.13f,0),.46f,.26f,.48f,NFrame);
        Box(p+P(0,1.13f,0),.163f,2.26f,.201f,NGasket);
        Box(p+P(0,1.68f,0),.222f,.073f,.25f,NAlloy);
        Box(p+P(.318f*dir,2.25f,0),.95f,.233f,.311f,NFrame);
        Box(p+P(.55f*dir,2.25f,0),.39f,.154f,.328f,lit);
        Box(p+P(.49f*dir,2.38f,0),.475f,.04f,.144f,lit);
        FerrumPool(p+P(dir*.64f,0,0),P(3.41f,0,2.71f),tint);
        FerrumPool(p+P(dir*.15f,0,0),P(.55f,0,.54f),new Color32(0,0,0,167));
    }

    void NeonSkyline(int n,float z,int first,int last)
    {
        var rng=new System.Random(1471+n);
        for(int s=-1;s<=1;s+=2)
        {
            for(int i=first;i<last;i+=2)
            {
                float a=ColonyPath.Width(z+i),b=ColonyPath.Width(z+i+2);
                var p=P(s*((a+b)*.5f+.41f),0,z+i+1);
                float yaw=Atan2(s*(b-a),2)*Rad2Deg;
                float length=Sqrt(4+(a-b)*(a-b));
                SalvageBlock(p+P(0,1.83f,0),.86f,3.7f,length+.14f,yaw,NGasket);
                SalvageBlock(p+P(0,3.67f,0),1.04f,.21f,length+.18f,yaw,NFrame);
                SalvageBlock(p+P(0,3.38f,0),.95f,.1f,length,yaw,((i+96)/12+n)%2==0?NPink:NBlue);
                SalvageBlock(p+P(0,1.74f,0),.91f,2.52f,length-.11f,yaw,NFrame);
                if(i%6==0)
                {
                    Box(p+P(0,2.23f,0),1.18f,4.52f,.29f,NAlloy);
                    Box(p+P(0,3.97f,0),1.21f,.31f,.31f,NAmber);
                }
            }
            float mid=z+(first+last)*.5f;
            for(int j=-1;j<=1;j+=2)
                Box(P(20.7f*s+j*.86f,7.53f,mid),.18f,.25f,last-first,NAlloy);
            for(int k=first;k<last;k+=5)
            {
                Box(P(22.68f*s,7.32f,z+k),6.47f,.18f,.24f,NFrame);
                Box(P(19.51f*s,7.48f,z+k),.126f,.126f,.28f,NTeal);
            }
            // Two rows of terraced high-rises. Windows are evaluated by the
            // street shader in metres instead of allocating meshes per pane.
            for(int j=0;j<2;j++)for(int i=first;i<last;i+=7)
            {
                float h=rng.Next(7,15)+j*11;
                var at=P((26+j*10+rng.Next(3))*s,0,z+i+3.46f);
                Box(at+P(0,h*.5f,0),6.31f,h,6.94f,new Color32(40,51,83,225));
                Box(at+P(0,h+.198f,0),6.56f,.396f,7.01f,NFrame);
                Box(at+P(0,h+1.31f,0),4.09f,2.41f,4.87f,NGasket);
                Box(at+P(0,h+1.91f,0),4.15f,.082f,4.95f,i%2==0?NBlue:NPink);
            }
        }
        if(n==1 || n==12)
        {
            float end=n==1?first:z+last;
            for(int j=-4;j<=4;j++)
            {
                Box(P(j*5,3.8f,end),4.99f,7.62f,.72f,new Color32(28,37,59,225));
                Box(P(j*5,4.21f,end),4.66f,.28f,.86f,j%2==0?NTeal:NPink);
            }
        }
    }

    void NeonSquare(float z)
    {
        for(int k=0;k<64;k++)
        {
            float yaw=360f*k/64;
            var u=Quaternion.Euler(0,yaw,0)*Vector3.forward;
            var center=P(0,0,z+25);
            SalvageBlock(center+u*14,.1f+1.28f,.04f,.53f,yaw,NGasket);
            SalvageBlock(center+u*14,1.18f,.061f,.19f,yaw,k%4==0?NAmber:NBlue);
            SalvageBlock(center+u*12.98f,.15f,.048f,k%4==0?.93f:.42f,yaw,NPaint);
            if(k%8==0)FerrumPool(center+u*14,P(4,0,4),new Color32(6,25,60,0));
        }
    }

    void NeonBlock(int n,float z)
    {
        if(ColonyTraversal.Switchback(n))
        {
            Solid(P(0,1.56f,z+25),P(12,3.12f,3),"Tram substation");
            Box(P(0,1.56f,z+25),12,3.12f,3,NGasket);
            for(int j=-6;j<=6;j++)
            {
                Box(P(j*.908f,1.54f,z+25),.821f,2.76f,3.08f,NFrame);
                Box(P(j*.908f,1.99f,z+25),.759f,.181f,3.17f,j%2==0?NAmber:NPink);
            }
            Switchback(z,ColonyPath.Side(n));
        }
        else
        {
            for(int bay=0;bay<4;bay++)
            {
                int side=bay%2==0?-1:1;
                float at=bay<2?14:36;
                float x=n==1 && bay==0?-12.65f:side*11.6f;
                NeonShop(P(x,0,z+at),Addresses[n-1,bay],4*n+bay);
                var room=Finish("Night Arcade / "+n+"."+bay);
                room.sharedMaterial=heliosMetal;
                wings.Add(room);
            }
            if(GantryGuard.HasBridge(14,n))
            {
                Gantry(z);
                for(int s=-1;s<=1;s+=2)
                {
                    Box(P(s*2.612f,4.44f,z+25),.28f,.157f,17.92f,s==1?NTeal:NPink);
                }
                FerrumPool(P(0,0,z+25),P(3.4f,0,12.42f),new Color32(0,0,0,135));
            }
            else
            {
                // Junction signs back the smaller paving strips.
                Box(P(0,.021f,z+29.52f),3.48f,.039f,.53f,NGasket);
                for(int k=-6;k<=6;k++)
                    Quad(P(k*.243f,.046f,z+29.52f),P(.077f,0,.229f),P(.055f,0,0),k%2==0?NPaint:NAlloy);
            }
        }
        var span=Finish("Night Arcade / crossing "+n);
        span.sharedMaterial=heliosMetal;
        sectors.Add(span);
        FinishLight(n);
        ShopHalos(n,z);
    }
#if UNITY_EDITOR
    void CheckNeon()
    {
        if((FrontierQuality.Level!=0 && (!neonAir || !neonAir.shader.isSupported)) || !heliosMetal || !heliosMetal.shader.isSupported || deck.Count!=12 ||
           wings.Count!=40 || ColonyPath.Count!=ColonyPath.SectorCount(10) || CampaignRules.Indoor(14) ||
           Physics.CheckSphere(ColonyPath.Point(6),.56f,LayerMask.GetMask("ArenaObstacle"),QueryTriggerInteraction.Ignore))
            throw new System.InvalidOperationException("Night Arcade / deployment or material");
        if(!trains[0] || !trains[1] || !Approximately(RailTime(10,-1),10) ||
           !Approximately(RailTime(10,10),10) || !Approximately(RailTime(10.8f,10),10.6f) ||
           !Approximately(RailTime(12,10),10.8f) || !Approximately(RailTime(120,10),10.8f))
            throw new System.InvalidOperationException("Night Arcade / tram brakes");
        int count=0;
        foreach(var room in wings)
        {
            var mesh=room.GetComponent<MeshFilter>().sharedMesh;
            if(!mesh || mesh.vertexCount<400 || mesh.vertexCount>=65000 || room.sharedMaterial!=heliosMetal)
                throw new System.InvalidOperationException("Night Arcade / shop assembly");
            count+=mesh.vertexCount;
        }
        Debug.Log($"Frontier / Night Arcade / OK / {wings.Count} addresses, {count} shop vertices, {deck.Count} sectors");
    }
#endif
}
}
