using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using UnityEngine;
using Frontier.Campaign;
using static UnityEngine.Mathf;

// KhepriRoute, ColonyPath and ColonyTraversal are compiled from the source game.
// Every point here is measured on the local deck in metres, not at character pivot.
static partial class ColonyBake
{
    static int Map=>MissionTravel.Map;
    static float Lane(float z)=>Map==2?DuneWorld.Center(z):ColonyPath.Center(z);
    static float FloorAt(float z)=>Map==2?KhepriRoute.Floor(z):ColonyTraversal.Height(z);
    static float Width(float z)=>Map==2?DuneWorld.HalfWidth(z):ColonyPath.Width(z);
    static Vector3 Point(float z,float side=0)=>new(Lane(z)+side,FloorAt(z),z);
    static int Sector(float z)=>Map==2?z<44?0:z<94?1:z<155?2:z<207?3:4:
        Clamp(FloorToInt(z/50),0,ColonyPath.Count-1);

    readonly record struct Solid(Vector3 At,Vector3 Size,float Yaw,float Pitch,bool Ground,string Label="")
    {
        public bool Touch(Vector3 p,float radius)
        {
            if(Abs(At.z-p.z)>Size.z+Size.x+2 || p.y+1.98f<At.y-Size.y/2 && Pitch==0)return false;
            Vector3 local=Quaternion.Inverse(Quaternion.Euler(-Pitch,Yaw,0))*(p+Vector3.up-At);
            Vector3 d=new(Max(0,Abs(local.x)-Size.x/2),Max(0,Abs(local.y)-Size.y/2),Max(0,Abs(local.z)-Size.z/2));
            return d.sqrMagnitude<radius*radius;
        }
    }

    static List<Solid> Survey()
    {
        var list=new List<Solid>();
        foreach(var c in GameObject.Components.OfType<BoxCollider>())
        {
            if(c.gameObject.name is "Security lock" or "Pump lock")continue; // the mission owns the movable door
            var p=c.transform.TransformPoint(c.center)-Vector3.forward*DuneWorld.Origin;
            var forward=c.transform.forward;
            float yaw=Atan2(forward.x,forward.z)*Rad2Deg;
            float pitch=MathF.Asin(Clamp(forward.y,-1,1))*Rad2Deg;
            list.Add(new(p,c.size,yaw,pitch,c.gameObject.layer==2,c.gameObject.name));
        }
        // Box sweeps also work on mobile with runtime triangle cooking disabled.
        // Match every consecutive pair of metre stations from the collision ribbon.
        foreach(var surface in GameObject.Components.OfType<MeshCollider>())
        {
            var v=surface.sharedMesh.vertices;
            for(int i=0;i<v.Length-2;i+=2)
            {
                float from=v[i].z,to=v[i+2].z;
                float z=(from+to)/2, h=(v[i].y+v[i+2].y)/2, dy=v[i+2].y-v[i].y;
                float pitch=Atan2(dy,to-from);
                if(Map!=2&&h==0&&dy==0)continue;
                // Continue under the side banks, where a curve changes width.
                list.Add(new(new(0,h-Cos(pitch)*.12f,z+Sin(pitch)*.12f),
                    new(78,.24f,Sqrt((to-from)*(to-from)+dy*dy)+.01f),0,pitch*Rad2Deg,true));
            }
        }
        return list;
    }

    readonly record struct Objective(Vector3 At,string Label,string English,float Seconds);
    static List<Objective> mains;
    static List<Vector3> optional;

    static void WriteRoutes(BinaryWriter w,List<Solid> geometry)
    {
        var posts=new List<Vector3>();
        mains=new();
        optional=new();
        var obstacles=geometry.Where(s=>!s.Ground).ToArray();
        bool Blocked(Vector3 p,float radius)
        {
            if(Abs(p.x-Lane(p.z))>=Width(p.z)-radius)return true;
            if(GantryGuard.HasBridge(Map,Sector(p.z)+1)&&Abs(p.x)<GantryGuard.Half+radius)
            {
                float depth=p.z%50;
                if(depth>6&&depth<13 || depth>37&&depth<44)return true;
            }
            return obstacles.Any(o=>o.Touch(p,radius));
        }
        // Port of FieldJobs.ClearSite, additionally rejecting approaches inside a ramp.
        Vector3 Site(float z,float x)
        {
            for(int pass=0;pass<2;pass++)
            for(int i=0;i<8;i++)
            for(int j=0;j<7;j++)
            {
                float side=(x+Sign(x)*((i+1)/2)*(i%2==0?1.32f:-1.32f))*(pass==0?1:-1);
                if(Abs(side)<2.45f || Abs(side)>8.95f)continue;
                Vector3 p=Point(z+((j+1)/2)*(j%2==0?1.24f:-1.24f),side);
                if(Blocked(p,1.02f)||Blocked(p-Vector3.forward*2.15f,.76f))continue;
                if(Map==2 && AmbushLayout.Canyon.Any(at=>(at-new Vector2(p.x,p.z)).sqrMagnitude<5.29f))continue;
                if(mains.Any(t=>(t.At-p).sqrMagnitude<4))continue;
                return p;
            }
            throw new InvalidDataException($"No clear site at {Map} / {x}, {z}");
        }
        var scene=source.Split("case "+Map+":")[1].Split("break;")[0];
        if(Map==2||Map==3)
        {
            var title=Regex.Match(scene,"pl=\"([^\"]+)\",en=\"([^\"]+)\"");
            if(!title.Success)throw new InvalidDataException("Missing combat job");
            mains.Add(new(Map==2?Site(168,-5):Point(225),title.Groups[1].Value,title.Groups[2].Value,.8f));
            optional.Add(Map==2?Site(55,5):Site(61,-7));
            optional.Add(Map==2?Site(104,-6):Site(143,7));
        }
        else
        {
            var tasks=Regex.Matches(scene,"(Task|Add)\\(K\\.(\\w+),([\\d.]+)f?,(?:([-\\d.]+)f?,)?\"([^\"]+)\",\"([^\"]+)\"(?:,(-?\\d+))?(?:,(\\d+))?");
            foreach(Match m in tasks)
            {
                var fields=m.Groups;
                bool explicitPosition=fields[1].Value=="Add";
                float sector=float.Parse(fields[3].Value);
                float z=explicitPosition?sector:sector*50-7;
                float x=explicitPosition?float.Parse(fields[4].Value):(mains.Count%2==0?7.45f:-7.45f)*(Map>=6&&(Map+sector)%4==2?-1:1);
                float hold=fields[8].Success?float.Parse(fields[8].Value):fields[7].Success?1.5f:.8f;
                Vector3 at=Map==16&&(z==72.6f||z==525)?Point(z,x)+Vector3.up*GantryGuard.Rise:
                    Map>=11?Site(z,x):Point(z,x);
                if(at.y==0&&Blocked(at,.58f))at=Site(z,x);
                mains.Add(new(at,fields[5].Value,fields[6].Value,hold));
            }
            float meeting=Map switch {14=>74,5=>31,6=>58,7=>12,8=>54,9=>85,10=>71,>=11=>66,_=>11};
            float lateral=Map switch {14=>-7.9f,5=>-9.2f,6=>-7.5f,7=>6.9f,8=>-8,9=>-8,10=>-8.8f,>=11=>-7.55f,_=>-5.7f};
            optional.Add(Site(meeting,lateral));
            optional.Add(Site(Map<=5?64:Map<9?111:161,7.85f));
            if(Map>=8)optional.Add(Site(Map==8?78:106,-8.25f));
            optional.Add(optional[0]);
        }
        int expected=new[]{1,1,2,3,4,5,6,7,8,9,10,11,12,13,14}[Map-2];
        if(mains.Count!=expected)throw new InvalidDataException($"Map {Map} tasks {mains.Count}/{expected}");

        if(Map==2)
        {
            foreach(var p in AmbushLayout.Canyon)posts.Add(new(p.x,KhepriRoute.Floor(p.y),p.y));
        }
        else for(int n=1;n<ColonyPath.Count;n++)
        {
            if(ColonyPath.Arena(n))continue;
            int sign=ColonyPath.Side(n), layout=(Map+n*3)%5;
            float start=(n-1)*50;
            var local=new List<Vector3>();
            // ColonyMission.Deploy. The first pair guards an upper crossing.
            void Post(float forward,float lateral)
            {
                for(int attempt=0;attempt<11;attempt++)
                {
                    float d=lateral*sign+((attempt+1)/2)*2.35f*(attempt%2==0?1:-1);
                    Vector3 p=Point(start+forward,d);
                    if(Abs(d)>Width(p.z)-1.4f||Blocked(p,.88f))continue;
                    if(local.Any(q=>(q-p).sqrMagnitude<2.83f*2.83f))continue;
                    if(mains.Any(t=>(t.At-p).sqrMagnitude<4)||optional.Any(t=>(t-p).sqrMagnitude<4))continue;
                    local.Add(p);return;
                }
            }
            Post(n==1?16:9+layout,layout==1?8:layout-2);
            Post(21.8f,layout==0?-9.2f:Abs(ColonyPath.Cover(n,true)));
            Post(28.6f,layout==2?-1.5f:layout%2==0?8.2f:-8.3f);
            Post(35.9f,-Abs(ColonyPath.Cover(n,false)));
            if(n>1)Post(39,layout==2?1:8.6f);
            if(n>2)Post(44,-3.2f);
            if(ColonyPath.Fork(n))Post(29,0);
            local.Sort((a,b)=>a.z.CompareTo(b.z));
            if(local.Count<3)throw new InvalidDataException($"Map {Map}, sector {n} has too few clear guard posts");
            if(GantryGuard.HasBridge(Map,n))
            {
                local[0]=Point(start+20.5f,-1.42f)+Vector3.up*GantryGuard.Rise;
                local[1]=Point(start+29.5f,1.42f)+Vector3.up*GantryGuard.Rise;
            }
            posts.AddRange(local);
        }

        // FCR5: compact binary rows in UE centimetres. Heights/centres are
        // sampled every half metre to avoid reimplementing Unity's curves in UE.
        int last=Map==2?264:ColonyPath.End;
        w.Write(ColonyPath.Count);w.Write(last*2+1);
        for(int i=0;i<=last*2;i++)
        {
            w.Write((short)RoundToInt(100*Lane(i*.5f)));
            w.Write((short)RoundToInt(100*FloorAt(i*.5f)));
        }
        void V(Vector3 p){w.Write(p.z*100);w.Write(p.x*100);w.Write(p.y*100);}
        void Text(string s){var b=Encoding.UTF8.GetBytes(s);w.Write(b.Length);w.Write(b);}
        w.Write(mains.Count);
        foreach(var job in mains){V(job.At);Text(job.Label);Text(job.English);w.Write(job.Seconds);}
        w.Write(optional.Count);foreach(var p in optional)V(p);
        w.Write(posts.Count);foreach(var p in posts)V(p);
        Console.Write($"Map {Map,2} | {mains.Count,2} jobs | {posts.Count,2} posts | ");
    }
}
