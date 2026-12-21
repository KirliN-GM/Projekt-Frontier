namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Red Arsenal. All floor plans use metres from the shuttle, with Z toward the convoy.
// Render meshes share a single cutaway material. No realtime point lights per room.
public sealed partial class ColonyWorks
{
    static readonly Color32
        Enamel=new(157,27,24,226), Lintel=new(40,43,50,255), Clasp=new(64,72,81,255),
        Amber16=new(229,161,39,255), Neon16=new(54,198,255,30), Exit16=new(117,255,208,30),
        Tar16=new(78,83,91,144), Slab16=new(201,195,184,171), Tile16=new(175,172,166,193);
    Texture2D arsenalLights;
    Color32[] lamps16;

    MeshRenderer ArsenalMesh(string label)
    {
        var m=Finish("Arsenal / "+label);
        m.sharedMaterial=heliosMetal;
        return m;
    }

    // Reuse the contact-shadow stamp coordinates. Store light in a separate
    // linear RGB atlas, baked once at landing, released CPU-side after upload.
    void Spill16(float x,float z,float w,float d,Color color)
    {
        float a=StampWidth*.5f+x*PixelsPerMetre,b=(20+z)*PixelsPerMetre;
        float dx=w*PixelsPerMetre,dz=d*PixelsPerMetre;
        int right=Min(StampWidth,CeilToInt(a+dx)),top=Min(arsenalLights.height,CeilToInt(b+dz));
        for(int j=Max(0,FloorToInt(b-dz));j<top;j++)
        for(int i=Max(0,FloorToInt(a-dx));i<right;i++)
        {
            float u=(i+.5f-a)/dx,v=(j+.5f-b)/dz;
            float f=Max(0,1-u*u-v*v);
            int k=j*StampWidth+i;
            lamps16[k]=(Color)lamps16[k]+color*(f*f);
        }
    }

    void ConstructArsenal()
    {
        var mist=new Color(.012f,.02f,.034f);
        material.SetColor("_Mist",mist);
        plate=Enamel;
        heliosMetal=new Material(Resources.Load<Shader>("ArsenalSurface")){name="Arsenal / night shift"};
        heliosMetal.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        heliosMetal.SetTexture("_Grain",Resources.Load<Texture2D>("DuneSandField"));
        heliosMetal.SetFloat("_Detail",FrontierQuality.Level);
        StartShadowMask(heliosMetal);
        arsenalLights=new Texture2D(StampWidth,yardShadows.height,TextureFormat.RGBA32,false,true)
            {name="Arsenal / lamps",wrapMode=TextureWrapMode.Clamp};
        lamps16=new Color32[stamps.Length];
        heliosMetal.SetTexture("_Lights",arsenalLights);
        var orbital=GameObject.Find("OrbitalSky");
        if(orbital)orbital.SetActive(false);
        var rig=FindAnyObjectByType<HangarCamera>();
        if(rig && rig.TryGetComponent(out Camera lens))
        {
            lens.clearFlags=CameraClearFlags.SolidColor;
            lens.backgroundColor=mist;
        }
        for(int n=1;n<=ColonyPath.Count;n++)
        {
            bool arena=n==ColonyPath.Count;
            int z=(n-1)*50,start=n==1?-18:z,end=arena?ColonyPath.End:z+50;
            Quad(P(0,0,(start+end)*.5f),P(0,0,(end-start)*.5f),P(64,0,0),Tar16);
            for(int s=-1;s<=1;s+=2)
            {
                for(int t=start;t<end;t+=2)
                {
                    float a=ColonyPath.Width(t),b=ColonyPath.Width(t+2);
                    float yaw=Atan2(s*(b-a),2)*Rad2Deg;
                    var edge=P(s*((a+b)*.5f+.31f),0,t+1);
                    float len=DistanceXZ(b-a,2)+.18f;
                    Shadow(edge,yaw,1.42f,len,.94f,1.55f);
                    SalvageBlock(edge+P(0,1.6f,0),.55f,3.2f,len,yaw,Lintel);
                    SalvageBlock(edge+P(0,1.68f,0),.58f,2.52f,len-.21f,yaw,Clasp);
                    SalvageBlock(edge+P(0,3.23f,0),.63f,.12f,len,yaw,Dark);
                    if(t%8!=0)continue;
                    Box(edge+P(0,1.84f,0),.86f,3.68f,.57f,Lintel);
                    Box(edge+P(-s*.41f,3.28f,0),.33f,.175f,.42f,Neon16);
                    Spill16(edge.x-s*1.35f,t+1,4.6f,4.4f,new Color(.07f,.32f,.78f));
                }
                // Painted parking bays in the apron and the open convoy yard.
                if(n==1 || arena)for(int j=0;j<(arena?10:4);j++)
                {
                    float t=start+4.4f+j*5.7f;
                    if(n==1 && t>0 && s<0)continue;
                    Stripe16(8.8f*s,t,6.6f,.086f,Bone);
                    Stripe16(5.5f*s,t+.31f,.09f,.69f,Amber16);
                }
                if(arena)
                {
                    for(int i=0;i<4;i++)
                        Spill16(s*10,z+7+i*17,10,12,i%2==0?new Color(.47f,.54f,.75f):new Color(.81f,.24f,.09f));
                    for(int j=0;j<20;j++)Stripe16(s*3,z+1+3.4f*j,.15f,1.87f,Amber16);
                }
            }
            if(arena || n==1)
            {
                float t=arena?end:start;
                Box(P(0,1.55f,t),arena?43:30,3.1f,.45f,Lintel);
                for(int i=-3;i<=3;i++)Box(P(i*4.25f,3.08f,t),1.3f,.11f,.48f,Neon16);
            }
            deck.Add(ArsenalMesh("yard "+n));
        }
    }

    void Stripe16(float x,float z,float w,float d,Color32 paint)
        =>Quad(P(x,.026f,z),P(0,0,d*.5f),P(w*.5f,0,0),paint);

    void Slab(float left,float right,float lo,float hi,bool tile=false)
    {
        float x=(left+right)*.5f,t=(lo+hi)*.5f;
        Quad(P(x,.015f,t),P(0,0,(hi-lo)*.5f),P((right-left)*.5f,0,0),tile?Tile16:Slab16);
        Spill16(x,t,(right-left)*.76f,(hi-lo)*.82f,tile?new Color(.47f,.59f,.86f):new Color(.94f,.82f,.67f));
    }

    // Axial red partition, with a matching obstacle for every solid span.
    void Panel16(float x,float z,float length,bool alongZ,bool backlit=false)
    {
        Vector3 At(float a,float h,float b=0)=>alongZ?P(x+b,h,z+a):P(x+a,h,z+b);
        Vector3 Size(float w,float h,float d)=>alongZ?P(d,h,w):P(w,h,d);
        void Part(float a,float h,float w,float height,float depth,Color32 paint,float b=0)
        {
            var size=Size(w,height,depth);
            Box(At(a,h,b),size.x,size.y,size.z,paint);
        }
        Solid(At(0,1.53f),Size(length,3.06f,.38f),"Arsenal partition");
        Shadow(At(0,0),alongZ?90:0,length,.62f,.98f,.84f);
        Shadow(At(0,0)+P(.43f,0,.62f),alongZ?90:0,length+.12f,1.12f,.62f,.74f);
        Part(0,1.46f,length,2.92f,.33f,Enamel);
        Part(0,.15f,length,.3f,.405f,Lintel);
        Part(0,2.91f,length,.29f,.42f,Lintel);
        Part(0,3.064f,length-.13f,.032f,.22f,Enamel);
        int posts=CeilToInt(length/3.6f);
        for(int i=0;i<=posts;i++)
        {
            float a=(length-.15f)*(i/(float)posts-.5f);
            Part(a,1.56f,.154f,3.12f,.465f,Lintel);
            Part(a,3.119f,.195f,.049f,.476f,Clasp);
            if(!backlit || i==posts)continue;
            a+=(length-.15f)/posts*.5f;
            Part(a,2.49f,.95f,.265f,.43f,Lintel);
            Part(a,2.5f,.69f,.114f,.488f,Neon16);
            Part(a,3.092f,.64f,.038f,.143f,Neon16);
            var bulb=At(a,2.5f);
            Spill16(bulb.x,bulb.z,2.7f,3.1f,new Color(.02f,.19f,.44f));
        }
    }

    void Furnish(float x,float z,int kind,int side)
    {
        var p=P(x,.022f,z);
        float h=kind switch {0=>1.4f,1=>1.1f,2=>2f,3=>2.2f,4=>1.5f,5=>2.45f,6=>1.65f,_=>1.3f};
        Solid(p+P(0,h*.5f,0),P(3,h,2.2f),"Arsenal fixture");
        Shadow(p,0,2.88f,2.11f,.95f,.54f);
        Shadow(p+P(.32f,0,.28f*h),0,3.02f,2.16f,.56f,.62f);
        ArsenalProp(p,kind,RoundToInt(17*z+9*x),side);
    }

    void Freight16(float x,float z,float w)
    {
        var shell=new Color32(192,174,128,255);
        var edge=new Color32(106,94,69,255);
        var p=P(x,1.16f,z);
        Solid(p,P(w,2.32f,2),"Arsenal freight");
        Shadow(p,0,w+.12f,2.2f,.96f,.66f);
        Shadow(p+P(.64f,0,.8f),0,w,2.11f,.71f,.64f);
        Box(p,w,2.32f,1.91f,shell);
        for(float t=-w*.5f+.23f;t<w*.5f-.12f;t+=.25f)
            Box(p+P(t,.015f,0),.069f,2.34f,1.96f,new Color32(170,154,112,255));
        for(int s=-1;s<=1;s+=2)
        {
            Box(p+P(0,1.12f,.97f*s),w,.17f,.11f,edge);
            Box(p+P((w*.5f-.06f)*s,0,0),.15f,2.42f,2.01f,edge);
            for(int k=-1;k<=1;k+=2)
                Box(p+P(w*.5f*s,0,k*.46f),.2f,1.88f,.056f,Clasp);
        }
        Box(p+P(w*.35f,1.184f,0),.47f,.018f,.89f,edge);
    }

    void Cable16(float x,float z,float x1,float z1,float bend)
    {
        for(int j=0;j<3;j++)
        {
            Vector3 last=P(x,.054f,z+j*.125f);
            for(int i=1;i<=16;i++)
            {
                float t=i/16f;
                Vector3 p=P(Lerp(x,x1,t),.054f,Lerp(z,z1,t)+Sin(2*PI*t)*(bend+.11f*j)+j*.125f);
                var v=p-last;
                SalvageBlock((p+last)*.5f,.075f,.068f,v.magnitude+.016f,Atan2(v.x,v.z)*Rad2Deg,Lintel);
                last=p;
            }
        }
    }

    // The intake preserves the proportions of the reference. The small gaps
    // are real doors, including the two exits from the gunsmith's office.
    void Intake16()
    {
        void Hatch(float x,float z)
        {
            Box(P(x,.043f,z),.73f,.05f,.75f,Lintel);
            Box(P(x,.073f,z),.59f,.034f,.63f,Clasp);
            for(int i=-2;i<=2;i++)
                Box(P(x,.093f,z+i*.108f),.49f,.011f,.039f,Lintel);
            Shadow(P(x,0,z),0,.87f,.88f,.6f,.37f);
        }
        // Scattered casings, rubble and torn packing slips stay below the pilot's boots.
        void Debris(float x,float z,int seed,bool paper=false)
        {
            for(int i=1;i<=29;i++)
            {
                float a=i*2.39f+seed;
                float r=.095f*i;
                var p=P(x+Sin(a)*r,.042f,z+Cos(a)*r*.78f);
                float w=.035f+.016f*(i%5);
                bool page=paper && i%4==0;
                SalvageBlock(p,page?.31f:w,.022f,page?.41f:1.75f*w,71*i+seed,
                    page?new Color32(196,180,146,255):i%6==0?Amber16:Dark);
                if(page)Shadow(p,71*i+seed,.27f,.37f,.54f,.29f);
            }
        }
        Hatch(-6.43f,5.43f);Hatch(-2.87f,5.43f);Hatch(.48f,14.4f);
        Hatch(-8.66f,32.15f);Hatch(.4f,1.71f);
        Debris(-2.27f,3.5f,6);Debris(-7.93f,21.04f,11);
        Debris(.89f,35.18f,9);Debris(5.43f,40.54f,3,true);
        Debris(-10.14f,35.94f,13,true);Debris(6.14f,23.08f,2,true);
        Debris(9,4.2f,14);Debris(-11,12.5f,19);
        // Faded ground arrows lead from the truck apron into the gunsmith's aisle.
        for(int i=0;i<3;i++)for(int k=-1;k<=1;k+=2)
            SalvageBlock(P(5.9f+i*.41f,.033f,6.54f+k*.14f),.107f,.021f,.43f,-k*42,Amber16);
        Stripe16(5.2f,6.51f,.116f,1.23f,Amber16);
        Stripe16(5.57f,7.07f,.84f,.12f,Amber16);
        Spill16(7.5f,4.1f,5.2f,6.9f,new Color(.18f,.22f,.33f));
        Slab(-10,2.65f,.4f,9);
        Panel16(-5.65f,.4f,8.7f,false,true);
        Panel16(1.86f,.4f,1.58f,false);
        Panel16(-10,2.04f,3.28f,true,true);
        Panel16(-10,7.53f,2.94f,true);
        Panel16(2.65f,4.7f,8.6f,true);
        Panel16(-5.58f,9,8.84f,false);
        Furnish(-7.93f,2.17f,3,-1);
        Furnish(-4.11f,7.59f,3,1);
        Cable16(-8,2.61f,2.3f,4.7f,.63f);
        Cable16(-4,7.2f,-8,2,-1.16f);
        Spill16(-5.5f,6.8f,4,4,new Color(.84f,.28f,.04f));
        PowerLamp(P(-10,3.13f,6.12f));
        wings.Add(ArsenalMesh("intake substations"));

        Freight16(-4.02f,12.05f,4.7f);
        Freight16(-5.92f,16.17f,8.54f);
        Furnish(-3,24.77f,2,-1);
        Furnish(-10.9f,24.68f,4,-1);
        Furnish(-14,19.7f,2,-1);
        Spill16(-11.5f,14.4f,5.9f,6.1f,new Color(.16f,.26f,.58f));
        for(int j=0;j<4;j++)Stripe16(-9.8f+j*1.1f,10.05f,.68f,.117f,Amber16);
        wings.Add(ArsenalMesh("container court"));

        Slab(-1.25f,9.37f,9,27.15f);
        Panel16(-1.25f,14,10,true);
        Panel16(-1.25f,24.5f,5.3f,true);
        Panel16(9.37f,18.08f,18.16f,true,true);
        Panel16(6.01f,9,6.72f,false,true);
        Panel16(2.65f,11.4f,4.8f,true);
        Panel16(2.65f,24.6f,5.1f,true);
        Panel16(3.55f,27.15f,3.4f,false);
        Panel16(8.81f,27.15f,1.12f,false);
        Furnish(7.43f,13,1,1);
        Furnish(7.2f,16.15f,1,1);
        Furnish(7.43f,19.32f,1,1);
        Furnish(4.65f,25.45f,0,-1);
        Furnish(7.63f,25.36f,5,1);
        Spill16(4.6f,13.2f,4.7f,6.2f,new Color(.38f,.46f,.58f));
        Spill16(.6f,23,4.2f,5.9f,new Color(.73f,.52f,.35f));
        PowerLamp(P(9.36f,3.14f,27.13f));
        wings.Add(ArsenalMesh("gunsmith"));

        Slab(-13,-1.94f,27.15f,41.13f);
        Panel16(-13,34.14f,13.98f,true,true);
        Panel16(-11.46f,27.15f,3.08f,false);
        Panel16(-4.46f,27.15f,5.04f,false);
        Panel16(-7.47f,41.13f,11.06f,false);
        Panel16(-1.94f,36.57f,9.12f,true);
        Panel16(-5.24f,31.78f,9.26f,true);
        for(int s=-1;s<=1;s+=2)
            Box(P(-9.25f+s*1.21f,1.47f,40.93f),.145f,3.68f,.16f,Clasp,-s*39);
        Furnish(-10.63f,30.23f,2,-1);
        Furnish(-10.75f,39.36f,2,-1);
        Furnish(-7.24f,34.64f,4,1);
        Spill16(-9.45f,37.78f,5.24f,4.5f,new Color(.52f,.37f,.18f));
        Furnish(-4.42f,39.46f,5,1);

        Slab(-1.94f,4.58f,31.9f,37.44f,true);
        Panel16(1.32f,37.44f,6.52f,false);
        Panel16(4.58f,34.67f,5.54f,true);
        Panel16(3.39f,31.9f,2.38f,false);
        Furnish(2.68f,35.9f,7,1);
        Slab(6.38f,13,31.9f,37.44f,true);
        Panel16(9.69f,37.44f,6.62f,false);
        Panel16(13,34.67f,5.54f,true);
        Panel16(6.38f,35.66f,3.56f,true);
        Panel16(8.13f,31.9f,3.5f,false);
        Furnish(11.13f,35.71f,4,1);
        Cable16(6.46f,34.33f,11.34f,35.62f,.34f);
        Box(P(6.38f,2.62f,33.85f),.47f,.15f,.47f,Exit16);
        Furnish(4.04f,39.2f,6,1);
        Furnish(8.4f,39.2f,6,-1);
        Spill16(.5f,29.3f,10.3f,4,new Color(.67f,.55f,.39f));
        wings.Add(ArsenalMesh("stores and washroom"));
    }

    // Stagger the doors between rooms. Leave a cross aisle through the
    // centre and free space at both ends for contracts, field bays and patrols.
    void Wing16(int n,int bay,float z)
    {
        int side=(bay%2==0?-1:1),sign=bay<2?-1:1;
        float t=z+25+sign*11.35f;
        int code=n*5+bay*3,kind=code%8;
        float x=11.2f*side;
        if(kind==2 || kind==6)
        {
            Freight16(x,t+sign*3.14f,6.66f);
            Furnish(12.6f*side,t-sign*2.15f,kind,side);
            Stripe16(x,t,8.84f,.11f,Amber16);
            Spill16(x,t,6.2f,7.8f,new Color(.27f,.33f,.54f));
        }
        else
        {
            Slab(x-4.68f,x+4.68f,t-6.1f,t+6.1f,kind==7 || kind==3);
            Panel16(side*15.88f,t,12.2f,true,true);
            Panel16(x,t+sign*6.1f,9.36f,false);
            Panel16(side*6.52f,t+sign*3.91f,4.38f,true);
            Panel16(side*6.52f,t-sign*3.91f,4.38f,true);
            if(code%3!=0)Panel16(side*12.98f,t-sign*6.1f,5.8f,false);
            Furnish(side*13.85f,t+sign*3.41f,kind,side);
            Furnish(side*13.85f,t-sign*2.28f,kind==1?1:(kind+3)%8,side);
            if(kind==3)Cable16(x,t-3,side*14,t+3,.92f);
        }
        PowerLamp(P(side*13.07f,kind==2 || kind==6?2.36f:3.13f,t+sign*(kind==2 || kind==6?3.14f:6.1f)));
        wings.Add(ArsenalMesh("bay "+n+"."+bay));
    }

    void Galleries16(float z)
    {
        Gantry(z);
        const float h=GantryGuard.Rise,start=GantryGuard.Half,end=GantryGuard.GalleryEnd;
        const float half=GantryGuard.GalleryDepth,w=end-start;
        Shadow(P(0,0,z+25),0,5.63f,34,.59f,1.74f);
        Shadow(P(0,0,z+25),0,2*end,2*half,.69f,1.4f);
        for(int s=-1;s<=1;s+=2)
        {
            float x=s*(start+end)*.5f;
            Vector3 p=P(x,h-.125f,z+25);
            Solid(p,P(w,.25f,2*half),"Gantry | side deck",0,true);
            Box(p,w,.24f,2*half,Lintel);
            for(int j=0;j<32;j++)
                Box(p+P((j-15.5f)*w/32,.122f,0),.186f,.043f,2*half-.08f,Clasp);
            for(int j=-1;j<=1;j+=2)
            {
                Box(p+P(0,-.02f,j*half),w,.35f,.131f,Enamel);
                Box(p+P(0,.177f,j*half),w,.048f,.072f,Neon16);
                for(int k=-2;k<=2;k++)
                    Box(p+P(k*1.97f,.61f,j*half),.095f,.96f,.12f,Lintel);
                Box(p+P(0,1.1f,j*half),w,.088f,.1f,Amber16);
            }
            Box(p+P(s*(w*.5f-.11f),.149f,0),.138f,.054f,2*half,Exit16);
            Spill16(x,z+25,6.8f,6.2f,new Color(.18f,.49f,.95f));
            for(int k=-1;k<=1;k+=2)
                Spill16(s*2.12f,z+25+k*13,5.23f,9.6f,new Color(.57f,.44f,.24f));
        }
    }

    void ArsenalBlock(int n,float z)
    {
        if(ColonyTraversal.Switchback(n))
        {
            Shadow(P(1,0,z+26),0,13,4.8f,.74f,.72f);
            Solid(P(0,1.56f,z+25),P(12,3.12f,3),"Arsenal press");
            Box(P(0,1.56f,z+25),12,3.12f,3,Enamel);
            for(int i=-5;i<=5;i++)
            {
                Box(P(i*1.07f,1.49f,z+25),.68f,2.61f,3.08f,Lintel);
                Box(P(i*1.07f,2.32f,z+25),.54f,.21f,3.15f,Neon16);
                Box(P(i*1.07f,3.16f,z+25),.94f,.22f,3.14f,Clasp);
            }
            Switchback(z,ColonyPath.Side(n));
        }
        else
        {
            if(n==1)Intake16();
            else for(int bay=0;bay<4;bay++)Wing16(n,bay,z);
            if(GantryGuard.HasBridge(16,n))Galleries16(z);
            else for(int s=-1;s<=1;s+=2)
            {
                if(n!=1)Furnish(5.2f*s,z+25+2.7f*s,n%2==0?4:2,s);
                for(int j=-2;j<=2;j++)Stripe16(s*2.76f+j*.52f,z+46,.27f,.49f,Amber16);
                Box(P(s*4.4f,.038f,z+46),.32f,.048f,.82f,Exit16);
                Spill16(s*4.4f,z+46,5.2f,4.5f,new Color(.12f,.42f,.48f));
            }
        }
        sectors.Add(ArsenalMesh("crossing "+n));
        if(n==ColonyPath.Count-1)
        {
            FinishShadowMask();
            arsenalLights.SetPixels32(lamps16);
            arsenalLights.Apply(false,true);
            lamps16=null;
        }
    }

#if UNITY_EDITOR
    void CheckArsenal()
    {
        if(!yardShadows || stamps!=null || lamps16!=null || !arsenalLights || !heliosMetal ||
           !heliosMetal.shader.isSupported || deck.Count!=12 || wings.Count!=40 || sectors.Count!=11 ||
           !CampaignRules.Indoor(16) || Physics.CheckSphere(ColonyPath.Point(6),.56f,
               LayerMask.GetMask("ArenaObstacle"),QueryTriggerInteraction.Ignore))
            throw new System.InvalidOperationException("Red Arsenal / deployment");
        int count=0;
        void Check(MeshRenderer r)
        {
            var mesh=r.GetComponent<MeshFilter>().sharedMesh;
            if(!mesh || mesh.vertexCount<80 || mesh.vertexCount>=65000 || r.sharedMaterial!=heliosMetal)
                throw new System.InvalidOperationException("Red Arsenal / mesh "+r.name);
            count+=mesh.vertexCount;
        }
        foreach(var room in wings)Check(room);
        foreach(var span in sectors)Check(span);
        foreach(var surface in deck)Check(surface);
        Debug.Log($"Frontier / Red Arsenal / OK / {wings.Count} bays, {count} vertices, {deck.Count} sectors");
    }
#endif
}
}
