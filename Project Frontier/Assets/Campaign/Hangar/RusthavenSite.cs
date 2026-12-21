namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

// South is the player's entry. Keep the sequence from the settlement plan:
// canteen, highway elbow, angled blocks, workshops and the northern scrapyard.
// All geometry is in metres, relative to the same origin as the mission actors.
public sealed partial class ColonyWorks
{
    readonly List<MeshRenderer> rustRooms=new(32);
    static readonly Color32
        Paving=new(66,63,61,255), Sandstone=new(173,146,110,255),
        Tar=new(49,43,41,255), Oxide=new(156,67,44,255), Teal=new(63,104,111,255),
        Zinc=new(120,116,103,255), Pine=new(156,113,73,255), Amber=new(244,164,58,32);


    // One static R8 mask for all sectors. Only generated once per landing.
    const int StampWidth=256, PixelsPerMetre=4;
    Texture2D yardShadows;
    Material yardSoil;
    byte[] stamps;

    void StartSoil()
    {
        yardSoil=new Material(Resources.Load<Shader>("RusthavenGround")){name="Rusthaven | compacted earth"};
        yardSoil.SetTexture("_Field",Resources.Load<Texture2D>("DuneSandField"));
        yardSoil.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        StartShadowMask(yardSoil);
    }
    void StartShadowMask(Material receiver)
    {
        int h=(ColonyPath.End+22)*PixelsPerMetre;
        stamps=new byte[StampWidth*h];
        yardShadows=new Texture2D(StampWidth,h,TextureFormat.R8,false,true)
            {name=receiver.name+" | baked cover",wrapMode=TextureWrapMode.Clamp};
        receiver.SetTexture("_Shade",yardShadows);
        receiver.SetVector("_Stamp",new Vector4(PixelsPerMetre/(float)StampWidth,PixelsPerMetre/(float)h,.5f,20f*PixelsPerMetre/h));
    }
    void FinishShadowMask()
    {
        yardShadows.LoadRawTextureData(stamps);
        yardShadows.Apply(false,true);
        stamps=null;
    }
    void Shadow(Vector3 p,float yaw,float w,float d,float darkness,float feather)
    {
        float a=yaw*Deg2Rad,c=Cos(a),s=Sin(a);
        float radius=.5f*Sqrt(w*w+d*d)+feather;
        int x0=RoundToInt(StampWidth*.5f+p.x*PixelsPerMetre);
        int y0=RoundToInt((20+p.z)*PixelsPerMetre);
        int span=CeilToInt(radius*PixelsPerMetre);
        int x1=Min(x0+span,StampWidth-1),y1=Min(y0+span,stamps.Length/StampWidth-1);
        for(int y=Max(y0-span,0);y<=y1;y++)
        for(int x=Max(x0-span,0);x<=x1;x++)
        {
            float u=(x+.5f-StampWidth*.5f)/PixelsPerMetre-p.x;
            float v=(y+.5f)/PixelsPerMetre-20-p.z;
            float dist=Max(Abs(u*c-v*s)-w*.5f,Abs(u*s+v*c)-d*.5f);
            int i=y*StampWidth+x;
            stamps[i]=(byte)Max(stamps[i],RoundToInt(255*darkness*Clamp01(1-dist/feather)));
        }
    }

    void Footprint(Vector3 p,float yaw,float w,float d)
    {
        Shadow(p,yaw,w,d,.94f,.68f);
        Shadow(p+P(.59f,0,-.41f),yaw,w,d,.80f,.56f);
        Shadow(p+P(1.13f,0,-.83f),yaw,w,d,.67f,.42f);
    }

    void StreetScrap(Vector3 origin,float yaw,int n)
    {
        var q=Quaternion.Euler(0,yaw,0);
        Vector3 At(float x,float y,float z)=>origin+q*P(x,y,z);
        Shadow(origin,yaw,2.4f,1.3f,.9f,.42f);
        // A broken pallet, discarded plates and a wheel worn through to its rim.
        for(int i=-3;i<=3;i++)
        {
            var a=At(i*.26f,.061f+.016f*(i%2),Cos(n+i)*.22f);
            var col=i%3==0?Zinc:i%2==0?Pine:Oxide;
            SalvageBlock(a,.23f,.09f,.89f+.13f*Abs(i),yaw+Sin(i*n)*9,col);
            SalvageBlock(a+P(0,.05f,0),.08f,.013f,.74f,yaw+Sin(i*n)*9,Tar);
        }
        SalvageBlock(At(.62f,.141f,-.21f),1.38f,.06f,.19f,yaw+16,Sandstone);
        var pivot=At(-.82f,.219f,.025f);
        for(int i=0;i<12;i++)
        {
            var rot=Quaternion.Euler(0,30*i,0);
            SalvageBlock(pivot+rot*P(0,0,.39f),.229f,.23f,.188f,30*i,i%2==0?Dark:Tar);
            SalvageBlock(pivot+rot*P(0,.044f,.274f),.151f,.11f,.058f,30*i,Zinc);
        }
        for(int i=0;i<13;i++)
        {
            var p=At(1.33f*Sin(i+n),.036f,1.16f*Cos(i*7+n));
            SalvageBlock(p,.16f,.088f,.32f,yaw+73*i,i%3==0?Sandstone:Tar);
        }
    }

    void PowerLine(Vector3 p,Vector3 dest,int number)
    {
        // Cables lie flush with the ground. Do not block a dash or a shot.
        var axis=(dest-p).normalized;
        var across=Vector3.Cross(Vector3.up,axis);
        for(int k=-1;k<=1;k++)
        {
            var prev=p;
            for(int j=1;j<=14;j++)
            {
                float t=j/14f;
                Vector3 point=Vector3.Lerp(p,dest,t)+across*(Sin(t*PI)*(.43f*k+.97f*Sin(number+t*3)));
                var v=point-prev;
                SalvageBlock((point+prev)*.5f,.081f,.056f,v.magnitude+.031f,Atan2(v.x,v.z)*Rad2Deg,k==0?Dark:Tar);
                if(j==7)SalvageBlock(point,.11f,.074f,.2f,Atan2(v.x,v.z)*Rad2Deg,Oxide);
                prev=point;
            }
        }
    }

    void ConstructRusthaven()
    {
        plate=Oxide;
        StartSoil();
        material.SetColor("_Mist",new Color(.365f,.27f,.207f));
        var rng=new System.Random(11811);
        float Next()=> (float)rng.NextDouble();
        for(int i=0;i<ColonyPath.Count;i++)
        {
            int from=i==0?-18:i*50, to=i==ColonyPath.Count-1?ColonyPath.End:(i+1)*50;
            // Shared edges avoid fissures between the walkable strip and its banks.
            for(int z=from;z<=to;z+=2)
            {
                float width=ColonyPath.Width(z);
                int row=pos.Count;
                const int cells=38;
                for(int j=0;j<=cells;j++)
                {
                    float x=width*(2f*j/cells-1),path=3.3f*Sin(z*.082f);
                    float rut=Abs(Abs(x-path)-1.26f);
                    float traffic=Clamp01(1-Abs(x-path)/5f);
                    float wear=PerlinNoise((x+44)*.14f,(z+30)*.14f);
                    float value=Clamp01(.11f+wear*.63f+traffic*.31f-.20f*Clamp01(1-rut*1.6f));
                    pos.Add(P(x,0,z));normals.Add(Vector3.up);
                    colors.Add(Color32.Lerp(new Color32(84,69,62,255),new Color32(172,142,100,255),value));
                    if(z==from || j==0)continue;
                    int c=row+j, b=c-cells-1;
                    indices.Add(b-1);indices.Add(c-1);indices.Add(c);
                    indices.Add(b-1);indices.Add(c);indices.Add(b);
                }
            }
            // Gravel clusters, flattened ruts and intermittent cobbles.
            for(int k=0;k<48;k++)
            {
                float z=from+Next()*(to-from), x=(Next()*2-1)*(ColonyPath.Width(z)-1);
                var p=P(x,.007f,z);
                for(int j=0;j<4;j++)
                {
                    float r=.035f+Next()*.10f;
                    var chip=p+P(Next()-.5f,0,Next()-.5f);
                    if(j==0)Box(chip,r*2,r*1.37f,r*2.7f,Zinc,16);
                    else Quad(chip,Vector3.forward*r,Vector3.right*r*1.26f,j==1?Sandstone:Tar);
                }
            }
            for(int j=from;j<to;j+=2)
            {
                float x=3.3f*Sin(j*.082f);
                var along=P(.27f*Cos(j*.082f),0,1);
                for(int sign=-1;sign<=1;sign+=2)
                    for(int t=0;t<3;t++)
                        Quad(P(x+sign*1.27f,.011f,j)+along*(t*.32f),along*(.045f+Next()*.05f),
                            P(.21f,0,.048f*sign),Color32.Lerp(Paving,Pine,.39f+Next()*.28f));
            }
            if(i==2)Highway();
            var ground=Finish("Rusthaven | yard "+(i+1));
            ground.sharedMaterial=yardSoil;
            deck.Add(ground);
            if(i==ColonyPath.Count-1)
            {
                ScrapRing();
                bridges.Add(Finish("Rusthaven | lifting circle"));
            }
        }
    }

    // Rotate both the metalwork and the collision hull around the same pivot.
    void SalvageBlock(Vector3 p,float w,float h,float d,float yaw,Color32 paint)
    {
        var rotation=Quaternion.Euler(0,yaw,0);
        var u=rotation*P(w*.5f,0,0); var v=P(0,h*.5f,0);var b=rotation*P(0,0,d*.5f);
        Quad(p+b,u,v,paint);Quad(p-b,-u,v,paint);
        Quad(p+u,v,b,paint);Quad(p-u,-v,b,paint);
        Quad(p+v,b,u,paint);Quad(p-v,-b,u,paint);
    }

    void Highway()
    {
        // The kerb follows a tangent quarter-circle. Shallow enough to walk across.
        Vector3 Road(float step)
        {
            if(step<0)return P(2+step,0,116);
            float a=Min(PI*.5f,step/12),b=Max(0,step-6*PI);
            return P(2+12*Sin(a)+b*b*.06f,0,128-12*Cos(a)+b);
        }
        for(int i=-26;i<32;i++)
        {
            Vector3 a=Road(i),b=Road(i+1),mid=(a+b)*.5f;
            Vector3 forward=(b-a).normalized, right=Vector3.Cross(Vector3.up,forward);
            float angle=Atan2(forward.x,forward.z)*Rad2Deg;
            Quad(mid+P(0,.026f,0),forward*(.174f+Vector3.Distance(a,b)*.5f),right*3.16f,Paving);
            if((i+26)%4<2)Quad(mid+P(0,.036f,0),forward*.465f,right*.075f,Sandstone);
            for(int s=-1;s<=1;s+=2)
            {
                float length=i>=0 && i<19?1+s*.258f:Vector3.Distance(a,b);
                if(i!=0 && i!=1 && i!=2 && i!=-1 && i!=-2)
                    SalvageBlock(mid+right*(3.04f*s)+P(0,.074f,0),.26f,.148f,length*.965f,angle,i%6==0?Zinc:Sandstone);
                Quad(mid+right*(2.61f*s)+P(0,.04f,0),forward*(length*.49f),right*.05f,i%7==0?Zinc:Pine);
            }
        }
        for(int i=-3;i<=3;i++)
            Box(P(i*.56f,.038f,116),.32f,.012f,5.08f,Sandstone);
    }

    void ScrapRing()
    {
        var pivot=P(0,0,ColonyPath.Final+25);
        for(int j=0;j<48;j++)
        {
            float yaw=7.5f*j;
            Vector3 dir=Quaternion.Euler(0,yaw,0)*Vector3.forward;
            SalvageBlock(pivot+dir*13.8f+P(0,.019f,0),1.68f,.03f,.42f,yaw,j%4==0?Oxide:Zinc);
            SalvageBlock(pivot+dir*14.34f+P(0,.017f,0),1.88f,.03f,.16f,yaw,Tar);
            if(j%3==0)SalvageBlock(pivot+dir*13.24f+P(0,.02f,0),.12f,.03f,.67f,yaw,Sandstone);
        }
        // Keep the entire inner crane circle clear for the boss and extraction.
        for(int sign=-1;sign<=1;sign+=2)
        {
            Freight(P(sign*16.8f,0,ColonyPath.Final+12),sign*13,sign<0?Teal:Oxide);
            Freight(P(sign*17.4f,0,ColonyPath.Final+41),-sign*9,Zinc);
        }
    }

    void Freight(Vector3 p,float yaw,Color32 paint)
    {
        var q=Quaternion.Euler(0,yaw,0);
        void Part(float x,float y,float z,float w,float h,float d,Color32 color)
            =>SalvageBlock(p+q*P(x,y,z),w,h,d,yaw,color);
        Solid(p+P(0,1.22f,0),P(2.64f,2.44f,5.84f),"Salvage | freight",yaw);
        Part(0,1.22f,0,2.48f,2.44f,5.68f,paint);
        Footprint(p,yaw,2.64f,5.84f);
        var trim=Color32.Lerp(paint,Sandstone,.22f);
        for(int i=-7;i<=7;i++)
        {
            Part(0,2.449f,i*.36f,2.32f,.068f,.18f,trim);
            for(int s=-1;s<=1;s+=2)Part(s*1.25f,1.22f,i*.36f,.07f,2.35f,.2f,trim);
        }
        for(int s=-1;s<=1;s+=2)
        {
            Part(0,1.22f,s*2.85f,2.48f,2.4f,.065f,Dark);
            for(int k=-1;k<=1;k+=2)
            {
                Part(k*1.22f,1.22f,s*2.78f,.21f,2.5f,.23f,Tar);
                Part(k*.56f,1.22f,s*2.89f,1.055f,2.13f,.043f,paint);
                Part(k*.3f,1.22f,s*2.94f,.066f,2.14f,.06f,Zinc);
                Part(k*.8f,1.8f,s*2.937f,.51f,.28f,.04f,Sandstone);
                Part(k*1.22f,2.13f,s*2.78f,.226f,.137f,.24f,Amber);
            }
        }
    }

    // Open-sided slatted market roofs with a cutaway above the player.
    void Stall(Vector3 p,float yaw,int style)
    {
        var q=Quaternion.Euler(0,yaw,0);
        Vector3 At(float x,float y,float z)=>p+q*P(x,y,z);
        var color=style%3==0?Oxide:style%3==1?Teal:Zinc;
        void Part(float x,float y,float z,float w,float h,float d,Color32 c)
            =>SalvageBlock(At(x,y,z),w,h,d,yaw,c);
        Shadow(p,yaw,3.88f,5.1f,.49f,.95f);
        Shadow(p+P(1.68f,0,-1.23f),yaw,4.69f,5.6f,.68f,.36f);
        for(int s=-1;s<=1;s+=2)
        {
            for(int k=-1;k<=1;k+=2)
            {
                Solid(At(s*1.89f,1.55f,k*2.31f),P(.24f,3.1f,.24f),"Market | post",yaw);
                Part(s*1.89f,1.55f,k*2.31f,.2f,3.10f,.2f,Tar);
                Part(s*1.89f,.29f,k*2.31f,.28f,.58f,.28f,color);
                Part(s*1.89f,2.56f,k*2.31f,.23f,.16f,.23f,Amber);
            }
            Part(0,3.02f,s*2.31f,4.51f,.21f,.17f,Pine);
            Part(s*.86f,2.86f,s*2.31f,1.37f,.17f,.22f,Tar);
            Part(s*.86f,2.81f,s*2.39f,1.09f,.092f,.11f,Amber);
            Part(s*1.89f,3.04f,0,.24f,.18f,5.4f,Tar);
        }
        for(int j=-7;j<=7;j++)
        {
            if(style%2==0 && j==-4)continue;
            float y=3.15f+.03f*(7-Abs(j));
            float wear=.5f+.5f*Sin(j*14.12f+p.z);
            float length=5.56f+(j%3)*.10f-.83f*Pow(wear,5);
            float shift=(5.56f-length)*.47f*Sign(j);
            var panel=Color32.Lerp(j%4==0?Pine:color,Oxide,.64f*wear*wear);
            Part(j*.31f,y,shift,.279f,.087f,length,panel);
            Part(j*.31f+.121f,y+.043f,shift,.037f,.04f,length,Color32.Lerp(Sandstone,Tar,wear*.74f));
            if(wear>.68f)Part(j*.31f,y+.049f,shift-.7f,.17f,.014f,1.71f,Color32.Lerp(panel,Tar,.43f));
        }
        var sign=style%2==0?1:-1;
        Part(sign*1.42f,.42f,0,.87f,.82f,2.83f,Pine);
        Solid(At(sign*1.42f,.42f,0),P(.87f,.84f,2.83f),"Market | counter",yaw);
        for(int k=-3;k<=3;k++)
        {
            Part(sign*1.42f,.84f,k*.41f,.98f,.078f,.39f,Sandstone);
            Part(sign*1.44f,1,k*.41f,.45f,.28f,.32f,k%2==0?Teal:Oxide);
        }
    }

    // The span and the two roof-mounted pylons are part of the market
    // batch. The sag of the lowest wire stays over five metres above the road.
    void RooftopPower(Vector3 west,Vector3 east,int district)
    {
        var line=(east-west).normalized;
        var across=Vector3.Cross(Vector3.up,line);
        float yaw=Atan2(line.x,line.z)*Rad2Deg;
        var enamel=district%2==0?Teal:Oxide;
        void Mast(Vector3 p,int sign)
        {
            void Part(float x,float y,float z,float w,float h,float d,Color32 tint)
                =>SalvageBlock(p+across*x+Vector3.up*y+line*z,w,h,d,yaw,tint);
            Part(0,4.52f,0,.19f,4.46f,.19f,Tar);
            Part(0,2.77f,0,.36f,.75f,.36f,enamel);
            Part(0,6.42f,0,1.87f,.16f,.19f,Pine);
            Part(0,5.51f,.19f*sign,.56f,.74f,.43f,enamel);
            Part(0,5.54f,.41f*sign,.42f,.5f,.046f,Dark);
            for(int j=0;j<3;j++)
                Part(0,5.36f+j*.14f,.436f*sign,.32f,.048f,.025f,j==2?Amber:Zinc);
            for(int k=-1;k<=1;k++)
            {
                Part(k*.73f,6.64f,0,.115f,.37f,.115f,Zinc);
                Part(k*.73f,6.74f,0,.208f,.084f,.208f,Sandstone);
            }
            Part(0,6.91f,0,.154f,.14f,.154f,Amber);
        }
        Mast(west,1);
        Mast(east,-1);
        for(int k=-1;k<=1;k++)
        {
            var start=west+across*(k*.73f)+Vector3.up*6.79f;
            var prev=start;
            float sag=1.09f+.29f*k+.12f*Sin(district);
            for(int j=1;j<=10;j++)
            {
                float t=j*.1f;
                var point=start+(east-west)*t-Vector3.up*(sag*4*t*(1-t));
                var mid=(point+prev)*.5f;
                var delta=(point-prev)*.502f;
                // Two crossed strips retain a silhouette from all three cameras.
                var halfWidth=across*(k==0?.052f:.033f);
                var vertical=Vector3.up*.034f;
                Quad(mid,delta,halfWidth,Tar); Quad(mid,-delta,halfWidth,Tar);
                Quad(mid,delta,vertical,Dark); Quad(mid,-delta,vertical,Dark);
                if(k==0)
                {
                    Shadow(mid+P(.68f,0,-.49f)*mid.y,yaw,.12f,delta.magnitude*2,.31f,.22f);
                    if(j==3 || j==8)
                    {
                        SalvageBlock(mid,.22f,.22f,.51f,yaw,enamel);
                        SalvageBlock(mid,.23f,.23f,.114f,yaw,Amber);
                    }
                }
                prev=point;
            }
        }
    }

    void RustDistrict(int n,float z)
    {
        Vector3 west=default,east=default;
        void Home(float x,float t,int style,float yaw,float w=7.6f,float d=7.2f)
        {
            int serial=rustRooms.Count+1;
            var center=P(x,0,z+t);
            // Pick an existing corner on the street side, even on rotated huts.
            var rot=Quaternion.Euler(0,yaw,0);
            var toward=Quaternion.Inverse(rot)*P(-x,0,3*Sin(serial));
            var post=center+rot*P(Sign(toward.x)*(w*.5f-.13f),0,Sign(toward.z)*(d*.5f-.13f));
            if(x<0 && (west==default || n%3==0))west=post;
            if(x>0 && (east==default || n%3==1))east=post;
            Footprint(center,yaw,w,d);
            RustRoom(center,w,d,yaw,style,serial);
            rustRooms.Add(Finish("Rusthaven | "+n+" / "+serial));
#if UNITY_EDITOR
            rustEntries.Add(center);
#endif
        }
        // Keep the side bays, contract stations and respawn pads clear.
        switch(n)
        {
            case 1:
                Home(-12,13,0,-90);
                Home(12,13,5,90,6.8f,7);
                Home(-10.8f,34,1,0,8.5f,8);
                Home(11.25f,35,0,90,7,7);
                break;
            case 2:
                Home(12,13,0,90);
                Home(-10.2f,23,3,-90,9.3f,9.4f);
                Home(-11.9f,36,1,-90,7,6.5f);
                Home(11.8f,35,2,90);
                break;
            case 3:
                Home(-12,32,1,0,8.4f,9);
                break;
            case 4:
                Home(-12.2f,13,2,-90);
                Home(10.75f,22,3,18,8.3f,8.8f);
                Home(-12,36,5,0);
                break;
            case 5:
                Home(11.3f,14,4,125,7.3f,6.7f);
                Home(-12,13,0,-90);
                Home(-11.35f,34,4,-90,9,8);
                break;
            case 6:
                Home(-11.5f,13,5,0);
                Home(-12,35,2,-90);
                Home(11.1f,34,0,57,6.6f,7);
                break;
            case 7:
                Home(-11.6f,14,0,-90,7,8.4f);
                Home(11.4f,15,0,118,7.4f,6.7f);
                Home(-11,34,3,0,8,8.8f);
                Home(11.6f,35,1,90);
                break;
            case 8:
                Home(11.5f,36,2,90,6,6.5f);
                break;
            case 9:
                Home(-11.4f,14,1,-90,8.4f,8);
                Home(11.3f,16,2,65,6,6.5f);
                Home(11.48f,35,7,90,8.6f,6);
                break;
            case 10:
                Home(-11.4f,13,0,-90);
                Home(9.7f,23,6,0,9.9f,10.8f);
                Home(-11.6f,35,6,-90,8.9f,8.4f);
                break;
            case 11:
                Home(-11.6f,14,3,-90,8,8.4f);
                Home(11.5f,15,0,90,8.9f,6.6f);
                Home(-11,35,5,0,8.3f,8.3f);
                break;
        }
        if(west!=default && east!=default)RooftopPower(west,east,n);
        void Shed(float x,float t,float angle)=>Stall(P(x,0,z+t),angle,n);
        void Cargo(float x,float t,float angle,Color32 c)=>Freight(P(x,0,z+t),angle,c);
        switch(n)
        {
            case 1:Shed(-4.4f,22,1);Cargo(5.2f,27,-10,Teal);break;
            case 2:Shed(5,20,0);Shed(5,27,0);break;
            case 3:Cargo(-3,25,90,Oxide);Cargo(3,25,90,Oxide);Shed(5.4f,35,28);break;
            case 4:Cargo(-4,24,7,Teal);Shed(6.3f,35,-24);break;
            case 5:Shed(5.7f,29,-32);Cargo(-5,21,-4,Zinc);break;
            case 6:Cargo(0,25,90,Teal);Shed(6,15,24);Shed(-6.3f,24,0);break;
            case 7:Shed(-4,24,0);Shed(5,25,-34);break;
            case 8:
                Cargo(-3,25,90,Oxide);Cargo(3,25,90,Oxide);
                Switchback(z,ColonyPath.Side(n));
                break;
            case 9:Cargo(0,25,90,Zinc);Shed(-6,29,0);break;
            case 10:Shed(-4,19,0);Shed(-4,26,0);break;
            case 11:Shed(5.5f,29,0);Cargo(-4,22,88,Oxide);break;
        }
        if(n!=8)
        {
            int side=n%2==0?-1:1;
            StreetScrap(P(side*8.15f,0,z+8),side*23,n);
            StreetScrap(P(-side*6.66f,0,z+37),72+side*7,n+3);
            if(n!=3)
            {
                for(int s=-1;s<=1;s+=2)
                {
                    float t=(s==side?16:31);
                    PowerLine(P(s*11,.038f,z+t),P(s*3,.038f,z+25),n+s);
                }
            }
        }
        if(n==ColonyPath.Count-1)FinishShadowMask();
        sectors.Add(Finish("Rusthaven | market "+n));
    }

#if UNITY_EDITOR
    readonly List<Vector3> rustEntries=new(32);

    // Probe the actual world after mission objects, destructibles and the
    // locked service hatch have been installed. Never open a seal for this test.
    internal void CheckRusthaven()
    {
        if(ColonyPath.Count!=ColonyPath.SectorCount(10) || rustEntries.Count!=32)
            throw new System.InvalidOperationException("Rusthaven | invalid size or building count");
        const int stride=105,mid=52;
        int layers=ColonyPath.End*2;
        var seen=new byte[stride*layers];
        var open=new Queue<int>();
        int mask=LayerMask.GetMask("ArenaObstacle");
        int Cell(Vector3 pos)=>RoundToInt(pos.z*2)*stride+RoundToInt(pos.x*2)+mid;
        void Visit(int cell)
        {
            if(cell<0 || cell>=seen.Length || seen[cell]!=0)return;
            seen[cell]=1;
            float x=(cell%stride-mid)*.5f, z=(cell/stride)*.5f;
            if(Abs(x)>ColonyPath.Width(z)-.4f)return;
            var at=transform.position+P(x,0,z);
            if(Physics.CheckCapsule(at+Vector3.up*.48f,at+Vector3.up*1.41f,.43f,mask,QueryTriggerInteraction.Ignore))return;
            seen[cell]=2;
            open.Enqueue(cell);
        }
        void Explore(Vector3 start)
        {
            Visit(Cell(start));
            while(open.Count>0)
            {
                int cell=open.Dequeue();
                Visit(cell-1);Visit(cell+1);Visit(cell-stride);Visit(cell+stride);
            }
        }
        void RequireAccess(Vector3 target)
        {
            if(seen[Cell(target)]!=2)throw new System.InvalidOperationException("Rusthaven | no walkable route to "+target);
        }
        Explore(P(0,0,6));
        foreach(var room in rustEntries)RequireAccess(room);
        for(int i=1;i<ColonyPath.Count;i++)RequireAccess(P(0,0,i*50-3));
        Explore(P(0,0,ColonyPath.Final+2));
        RequireAccess(P(0,0,ColonyPath.Final+25));
        RequireAccess(P(0,0,ColonyPath.End-6));
        Debug.Log($"Frontier / Rusthaven / OK / {rustEntries.Count} interiors, 12 sectors, gate and apron");
    }
#endif
}
}
