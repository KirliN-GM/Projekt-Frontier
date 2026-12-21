namespace Frontier.Campaign
{
using UnityEngine;
using System.Collections.Generic;
using static UnityEngine.Mathf;

// Helios is cut into a basalt ridge. The north/south gantry connects the
// clean rooms around each cross-passage. Everything is expressed in metres.
public sealed partial class ColonyWorks
{
    Material heliosMetal;
    readonly List<MeshRenderer> wings=new(40);
    static readonly Color32
        Slate=new(70,80,103,255),Sealant=new(27,34,51,255),Porcelain=new(192,202,212,255),
        Icy=new(105,209,255,36),Warm=new(252,180,69,34),Critical=new(237,67,61,32),
        Exit=new(83,247,182,32),Trim12=new(144,157,175,255), Ink12=new(43,51,67,255);
    static readonly int[] leftWing={1,1,0,2,5,0,6,0,2,6,1};
    static readonly int[] rightWing={2,3,5,0,0,5,1,0,1,4,3};

    void ConstructRockCut(bool ferrum)
    {
        var mist=ferrum?new Color(.083f,.097f,.112f):new Color(.117f,.146f,.218f);
        material.SetColor("_Mist",mist);
        plate=ferrum?MillYellow:Slate;
        heliosMetal=new Material(Resources.Load<Shader>("HeliosAlloy")){name=ferrum?"Ferrum | rolled steel":"Helios | anodised steel"};
        heliosMetal.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        heliosMetal.SetTexture("_Rock",Resources.Load<Texture2D>("DuneSandField"));
        var orbital=GameObject.Find("OrbitalSky");
        if(orbital)orbital.SetActive(false);
        var c=FindAnyObjectByType<HangarCamera>();
        if(c && c.TryGetComponent(out Camera lens))
        {
            lens.clearFlags=CameraClearFlags.SolidColor;
            lens.backgroundColor=mist;
        }
        var random=new System.Random(2237);
        float R(float a,float b)=>Lerp(a,b,(float)random.NextDouble());
        var rock=ferrum?new Color32(61,62,64,155):new Color32(66,72,87,155);
        for(int i=0;i<ColonyPath.Count;i++)
        {
            float from=i==0?-18:i*50,to=i==ColonyPath.Count-1?ColonyPath.End:(i+1)*50;
            var middle=P(0,0,(from+to)*.5f);
            float z=i*50+25;
            if(ferrum) FerrumFloor(i+1,from,to);
            else
            {
                Quad(middle,Vector3.forward*((to-from)*.5f),Vector3.right*26,new Color32(82,91,117,252));
                Quad(middle+P(0,.009f,0),P(0,0,(to-from)*.5f),P(4.44f,0,0),new Color32(94,108,124,217));
                Quad(P(0,.013f,z),P(0,0,4.2f),P(23,0,0),new Color32(102,112,136,217));
            }
            for(int s=-1;s<=1;s+=2)
            {
                for(int k=0;!ferrum && k<2;k++)
                {
                    float t=i*50+(k==0?14.35f:35.65f);
                    if(i==7 || i==11) continue;
                    int type=WardType(i,s,k);
                    Color32 floor=type==0 || type==5?new Color32(184,197,208,240):
                        type==4 || type==3?new Color32(115,110,118,240):new Color32(101,114,135,240);
                    Quad(P(s*10.86f,.025f,t),P(0,0,5.5f),P(4.8f,0,0),floor);
                }
                Quad(P(s*45,-.58f,middle.z),P(0,0,(to-from)*.5f),P(24,0,0),rock);
                if(!ferrum)Box(P(s*4.29f,.015f,middle.z),.14f,.03f,to-from,Trim12);
                for(float start=from;start<to;start+=2)
                {
                    float x=ColonyPath.Width(start),x2=ColonyPath.Width(start+2);
                    var center=P(s*(x+x2)*.5f,0,start+1);
                    float yaw=Atan2(s*(x2-x),2)*Rad2Deg;
                    float length=DistanceXZ(x2-x,2);
                    SalvageBlock(center+P(s*.24f,1.58f,0),.52f,3.16f,length+.09f,yaw,Ink12);
                    SalvageBlock(center+P(s*.20f,3.14f,0),.66f,.2f,length+.09f,yaw,Trim12);
                    SalvageBlock(center+P(-s*.055f,1.73f,0),.05f,2.4f,length-.11f,yaw,Slate);
                    SalvageBlock(center+P(-s*.12f,.47f,0),.065f,.095f,length-.33f,yaw,ferrum?MillLamp:Icy);
                    if((int)start%6==0)
                    {
                        Box(center+P(-s*.24f,1.81f,0),.32f,3.62f,.34f,Trim12);
                        Box(center+P(-s*.24f,3.7f,0),.21f,.19f,.21f,Warm);
                        if(!ferrum)Box(P(s*4.16f,.034f,start),.08f,.032f,1.64f,Icy);
                    }
                    // Jagged columns and ridge line, with no geometry on the inner aisle.
                    float edge=Max(x,x2);
                    for(int j=0;j<3;j++)
                    {
                        float w=R(2.1f,4.55f)+j*1.86f, high=R(2.6f,6.1f)+j*3.1f;
                        Ridge(P(s*(edge+.74f+w+j*8.15f),-1.6f,start+R(-1,1)),w,high,j);
                    }
                }
            }
            if(i==11)
            {
                for(int k=0;k<48;k++)
                {
                    float yaw=k*7.5f;
                    Vector3 radial=Quaternion.Euler(0,yaw,0)*Vector3.forward;
                    SalvageBlock(P(0,.021f,z)+radial*14,1.742f,.031f,.64f,yaw,k%4==0?(ferrum?MillLamp:Icy):Trim12);
                    SalvageBlock(P(0,.022f,z)+radial*13.4f,1.70f,.028f,.16f,yaw,Sealant);
                }
            }
            if(i==0 || i==11)
            {
                float t=i==0?from:to;
                for(int j=-7;j<=7;j++)
                {
                    Box(P(j*3.28f,2.8f,t),3.24f,5.6f,.38f,Slate);
                    Box(P(j*3.28f,2.58f,t),2.87f,4.34f,.42f,Ink12);
                    Box(P(j*3.28f,4.88f,t),2.18f,.12f,.45f,Critical);
                }
            }
            var part=Finish((ferrum?"Ferrum | rock cut ":"Helios | rock cut ")+(i+1));
            part.sharedMaterial=heliosMetal;
            deck.Add(part);
        }

        void Ridge(Vector3 o,float w,float h,int band)
        {
            Vector3 Node(int corner,int level)
            {
                float rad=corner*PI/3;
                float r=w*(level==0?1:level==1?.86f:.60f);
                return o+P(r*Cos(rad),h*(level==0?0:level==1?.64f:.92f+.08f*Sin(rad+band)),r*Sin(rad));
            }
            void Tri(Vector3 a,Vector3 b,Vector3 c)
            {
                int j=pos.Count;
                var normal=Vector3.Cross(b-a,c-a).normalized;
                pos.Add(a);pos.Add(b);pos.Add(c);
                for(int k=0;k<3;k++){normals.Add(normal);colors.Add(rock);indices.Add(j+k);}
            }
            for(int k=0;k<6;k++)
            {
                for(int r=0;r<2;r++)
                {
                    var a=Node(k,r);var b=Node(k,r+1);var c=Node(k+1,r+1);var d=Node(k+1,r);
                    Tri(a,b,c);Tri(c,d,a);
                }
                Tri(Node(k,2),o+Vector3.up*h,Node(k+1,2));
            }
        }
    }

    static float DistanceXZ(float x,float z)=>Sqrt(x*x+z*z);
    static int WardType(int i,int s,int k)
    {
        if(i==9 && s>0)return 4;
        if(i==2 && s<0)return 0;
        return k==0 ? (s>0?rightWing:leftWing)[i] : (s>0?leftWing:rightWing)[i];
    }

    void HeliosBlock(int n,float z)
    {
        if(n==8)
        {
            // The one service shaft is a sealed floor-to-ceiling service bay.
            Solid(P(0,1.56f,z+25),P(12,3.12f,3),"Helios chiller");
            Box(P(0,1.56f,z+25),12,3.12f,3,Ink12);
            for(int i=-5;i<=5;i++)
            {
                Box(P(i,1.56f,z+25),.86f,2.82f,3.11f,Slate);
                Box(P(i,2.56f,z+25),.6f,.08f,3.16f,Icy);
                Box(P(i,3.15f,z+25),.72f,.06f,2.58f,Trim12);
            }
            Switchback(z,ColonyPath.Side(n));
        }
        else
        {
            for(int s=-1;s<=1;s+=2)
            for(int k=0;k<2;k++)
            {
                var center=P(s*10.86f,0,z+(k==0?14.35f:35.65f));
                int kind=WardType(n-1,s,k);
                WardWalls(center,kind,n+s+k);
                FurnishWard(center,kind,4*n+s+k);
                PowerLamp(center+P(-s*4.65f,3,2.3f));
                wings.Add(Finish($"Helios | ward {n}.{s}.{k}"));
            }
            Gantry(z);
        }
        sectors.Add(Finish("Helios | span "+n));
    }

    void WardWalls(Vector3 center,int kind,int seed)
    {
        bool clinic=kind==0 || kind==5;
        var panel=clinic?Porcelain:kind==4?new Color32(150,122,103,255):Trim12;
        var light=clinic?Icy:kind==6?Exit:Warm;
        for(int s=-1;s<=1;s+=2)for(int axis=0;axis<2;axis++)
        {
            bool across=axis==1;
            var along=across?Vector3.right:Vector3.forward;
            var outwards=(across?Vector3.forward:Vector3.right)*s;
            float w=across?4.8f:5.5f;
            Vector3 origin=center+outwards*((across?5.5f:4.8f)-.15f);
            Vector3 Size(float width,float height,float depth)=>across?P(width,height,depth):P(depth,height,width);
            void Plate(float x,float y,float inset,float a,float b,float d,Color32 col)
            {
                var v=Size(a,b,d);
                Box(origin+along*x+Vector3.up*y+outwards*inset,v.x,v.y,v.z,col);
            }
            float span=w-1.46f, h=2.92f;
            for(int side=-1;side<=1;side+=2)
            {
                float at=side*(w-span*.5f);
                Solid(origin+along*at+Vector3.up*(h*.5f),Size(span,h,.33f),"Ward bulkhead");
                Plate(at,h*.5f,0,span,h,.32f,Sealant);
                Plate(at,.21f,0,span,.31f,.39f,Slate);
                Plate(at,2.67f,0,span,.22f,.39f,Trim12);
                Plate(at,2.905f,0,span-.04f,.092f,.42f,Ink12);
                Plate(at,.048f,0,span,.027f,.98f,Ink12);
                for(int j=0;j<3;j++)
                {
                    float x=at+span*(j-1)/3;
                    bool glass=j==1 && ((seed+axis)&1)==0;
                    Plate(x,1.49f,0,span/3-.058f,2.02f,.35f,glass?Slate:panel);
                    Plate(x,1.96f,0,span/3-.043f,.088f,.357f,glass?Icy:Ink12);
                    if(glass)Plate(x,1.44f,0,span/3-.22f,.7f,.36f,Ink12);
                    Plate(x,2.963f,0,span/3-.09f,.055f,.32f,panel);
                }
                Plate(side*1.55f,1.54f,0,.24f,3.08f,.52f,Ink12);
                Plate(side*1.54f,1.7f,0,.105f,1.55f,.54f,light);
                Plate(side*1.73f,1.18f,.26f,.36f,.51f,.18f,Sealant);
                Plate(side*1.73f,1.21f,.36f,.24f,.27f,.045f,side*s<0?Exit:Critical);
            }
            Plate(0,.031f,0,2.92f,.048f,.63f,Ink12);
            Plate(0,.057f,0,1.8f,.014f,.081f,light);
            for(int k=-3;k<=3;k++)Plate(.37f*k,.058f,.21f,.17f,.015f,.088f,Sandstone);
        }
    }

    void Gantry(float z)
    {
        const float h=GantryGuard.Rise,half=GantryGuard.Half;
        // A thin, solid double-sided deck, not a single-valued height map.
        // On the central crossing the clearance below the plate is 4.25 m.
        void Span(float a,float b,float y0,float y1)
        {
            float length=DistanceXZ(b-a,y1-y0);
            float pitch=-Atan2(y1-y0,b-a)*Rad2Deg;
            Quaternion q=Quaternion.Euler(pitch,0,0);
            Vector3 center=P(0,(y0+y1)*.5f,z+(a+b)*.5f);
            Vector3 At(float x,float y,float t)=>center+q*P(x,y,t);
            void Part(float x,float y,float t,float w,float height,float depth,Color32 col)
            {
                var p=At(x,y,t);
                var u=P(w*.5f,0,0);var v=q*P(0,height*.5f,0);var f=q*P(0,0,depth*.5f);
                Quad(p+f,u,v,col);Quad(p-f,-u,v,col);Quad(p+u,v,f,col);
                Quad(p-u,-v,f,col);Quad(p+v,f,u,col);Quad(p-v,-f,u,col);
            }
            Solid(At(0,-.125f,0),P(half*2,.25f,length),"Gantry | grating",0,true).transform.localRotation=q;
            Part(0,-.135f,0,half*2,.21f,length,Ink12);
            int steps=CeilToInt(length/.25f);
            for(int i=0;i<steps;i++)
            {
                float t=length*((i+.5f)/steps-.5f);
                Part(0,-.014f,t,4.76f,.044f,.137f,i%8==0?Trim12:Steel);
            }
            for(int i=-5;i<=5;i++)
                Part(i*.435f,.008f,0,i==0?.098f:.045f,.021f,length,Slate);
            for(int s=-1;s<=1;s+=2)
            {
                Part(s*2.52f,-.069f,0,.37f,.32f,length,Slate);
                Part(s*2.37f,.059f,0,.069f,.087f,length,Icy);
                Part(s*2.66f,-.2f,0,.067f,.107f,length,Trim12);
                int count=CeilToInt(length/2.5f);
                for(int j=0;j<count;j++)
                {
                    float t=(j+.5f)*length/count-length*.5f;
                    Part(s*2.54f,.11f,t,.19f,.048f,length/count-.36f,Sealant);
                    Part(s*2.56f,.465f,t,.113f,.90f,.14f,Trim12);
                    Part(s*2.56f,.894f,t,.16f,.14f,.22f,Warm);
                    Part(s*1.30f,-.239f,t,1.26f,.047f,.099f,Icy);
                }
                // Deliberate gap in the middle for shooting and dropping down.
                if(y0!=y1)
                {
                    Part(s*2.56f,.85f,0,.109f,.105f,length,Sandstone);
                    Part(s*2.56f,.48f,0,.057f,.058f,length,Steel);
                }
                else for(int t=-1;t<=1;t+=2)
                    Part(s*2.56f,.85f,5.67f*t,.109f,.105f,6.64f,Sandstone);
            }
        }
        Span(7,16,0,h);Span(16,34,h,h);Span(34,43,h,0);
        for(int s=-1;s<=1;s+=2)for(int t=-1;t<=1;t+=2)
        {
            var p=P(s*2.45f,0,z+25+t*7.7f);
            Solid(p+P(0,2.1f,0),P(.55f,4.2f,.74f),"Gantry support");
            Box(p+P(0,2.12f,0),.5f,4.24f,.68f,Ink12);
            Box(p+P(0,2.12f,0),.55f,3.8f,.42f,Trim12);
            Box(p+P(0,1.7f,0),.57f,1.93f,.084f,Warm);
            Box(p+P(0,.27f,0),.66f,.54f,.76f,Slate);
            Box(p+P(0,4.08f,0),.76f,.28f,.86f,Slate);
        }
    }

    void CullWings()
    {
        foreach(var room in wings)
            room.enabled=Abs(room.bounds.center.z-scout.position.z)<84;
    }

#if UNITY_EDITOR
    internal void CheckGantries(int map)
    {
        void Test(bool ok,string context)
        {
            if(!ok)throw new System.InvalidOperationException("Frontier / "+MissionTravel.Name(map)+" / "+context);
        }
        if(map==16)CheckArsenal();
        else if(map==15)CheckPolar();
        else if(map==14)CheckNeon();
        else if(map==13)CheckFerrum();
        else Test(wings.Count==40 && ColonyPath.Count==12,"wards");
        int crossings=0;
        // Exercise the same sweeps as a real walking player, above AND below.
        Vector3 Traverse(Vector3 begin, Vector3 velocity, int ticks)
        {
            var mover=new global::FrontierMotion();
            for(int i=0;i<ticks;i++)
                begin=mover.Tick(begin,velocity,1,.7f,DuneWorld.Origin+650,CommandBridge.Surface,i/50d,.02f);
            return begin;
        }
        for(int i=0;i<11;i++)
        {
            if(!GantryGuard.HasBridge(map,i+1))continue;
            crossings++;
            float z=i*50;
            var top=Traverse(ColonyPath.Point(z+6),Vector3.forward*5,190);
            Test(Abs(top.y-5.5f)<.09f && Abs(top.z-DuneWorld.Origin-z-25)<.2f,"ramp up "+i+" "+top);
            if(map==16)for(int side=-1;side<=1;side+=2)
            {
                var across=Traverse(top,Vector3.right*(side*5),80);
                Test(Abs(across.x-side*8)<.2f && Abs(across.y-5.5f)<.1f,"side gallery "+i+" "+across);
                var below=Traverse(ColonyPath.Point(z+25,side*4),Vector3.right*(side*5),40);
                Test(Abs(below.x-side*8)<.2f && Abs(below.y-1)<.1f,"under gallery "+i+" "+below);
            }
            var exit=Traverse(top,Vector3.forward*5,190);
            Test(Abs(exit.y-1)<.09f && Abs(exit.z-DuneWorld.Origin-z-44)<.2f,"ramp down "+i+" "+exit);
            var under=Traverse(ColonyPath.Point(z+25,-4),Vector3.right*5,80);
            Test(Abs(under.x-4)<.12f && Abs(under.y-1)<.06f,"lower crossing "+i+" "+under);
            Test(Physics.Linecast(ColonyPath.Point(z+25),top,LayerMask.GetMask("Ground")),"solid grating "+i);
        }
        Test(crossings==(map==16?5:map==15?4:map==14?5:map==13?3:10),"gantry count");
        Debug.Log($"Frontier / {MissionTravel.Name(map)} / OK / {wings.Count} bays, {crossings} gantries, ramps, lower crossings and shot barriers");
    }
#endif
}
}
