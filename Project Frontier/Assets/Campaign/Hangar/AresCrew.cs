namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;
using static ColonyMesh;

// A single vertex-coloured draw call for the whole shift. A part is a range
// of vertices in bind space. No per-worker GameObjects, materials or physics.
public sealed class AresCrew : MonoBehaviour
{
    const int Count=18;
    const float Inner=8.1f, Outer=25.65f, Lane=.36f, Floor=.093f;
    static readonly Color32
        Coal=new(29,36,49,255), Seal=new(64,78,90,255), White=new(233,231,211,255),
        Amber=new(250,177,47,255), Red=new(211,77,43,255), Blue=new(45,150,179,255),
        Glass=new(13,43,66,108), Beacon=new(85,240,246,41), Tape=new(252,207,102,41),
        Umber=new(34,39,43,255);
    static Vector3 P(float x,float y,float z)=>new(x,y,z);
    static Quaternion Tilt(float degrees)=>Quaternion.Euler(degrees,0,0);
    static Quaternion Yaw(float degrees)=>Quaternion.Euler(0,degrees,0);

    readonly struct Walk
    {
        internal readonly Vector3 position;
        internal readonly float heading, distance, pace;
        internal Walk(Vector3 p,float yaw,float travelled,float effort)
        { position=p;heading=yaw;distance=travelled;pace=effort; }
    }

    // Polar arcs, radial side trips and timed turns have a common clock, so
    // opening another panel or changing preview level never resets the shift.
    sealed class Route
    {
        const float Ramp=.24f;
        struct Segment
        {
            public float begin,end,odometer,length,a,da,r,dr,yaw,turn;
            public Vector3 centre;
        }
        readonly List<Segment> steps=new();
        readonly float speed;
        float duration,length;
        internal Route(float rate){speed=rate;}

        void Add(float a,float r,float da,float dr,float yaw,float turn,float wait=0,Vector3 centre=default)
        {
            float metres=Abs(dr)+Abs(da)*Deg2Rad*r;
            float seconds=metres>0?metres/speed+Ramp:wait;
            steps.Add(new Segment{begin=duration,end=duration+seconds,odometer=length,length=metres,
                a=a,da=da,r=r,dr=dr,yaw=yaw,turn=turn,centre=centre});
            duration+=seconds;length+=metres;
        }
        internal void Bend(float from,float to,float radius,Vector3 centre=default)
            => Add(from,radius,to-from,0,from+(to>from?90:-90),to-from,0,centre);
        internal void Stop(float a,float r,int side,float spur,float wait)
        {
            float forward=a+side*90;
            float face=a+(spur>0?180:0);
            Add(a,r,0,0,forward,DeltaAngle(forward,face),.48f);
            if(spur>0)
            {
                Add(a,r,0,-spur,face,0);
                Add(a,r-spur,0,0,face,0,wait);
                Add(a,r-spur,0,0,face,-180,.77f);
                Add(a,r-spur,0,spur,a,0);
            }
            else Add(a,r,0,0,a,0,wait);
            Add(a,r,0,0,a,side*90,.48f);
        }
        internal Walk At(float time,float fraction)
        {
            float t=Repeat(time+duration*fraction,duration);
            int i=0;
            while(i<steps.Count-1 && t>=steps[i].end)i++;
            Segment s=steps[i];
            float elapsed=t-s.begin,remaining=s.end-t,effort=0;
            float u;
            if(s.length>0)
            {
                effort=Clamp01(Min(elapsed,remaining)/Ramp);
                float travelled=elapsed<Ramp?speed*elapsed*elapsed/(2*Ramp):
                    remaining<Ramp?s.length-speed*remaining*remaining/(2*Ramp):speed*(elapsed-.5f*Ramp);
                u=Clamp01(travelled/s.length);
            }
            else u=SmoothStep(0,1,elapsed/(s.end-s.begin));
            return new Walk(s.centre+Arc(s.a+s.da*u,s.r+s.dr*u,Floor),
                s.yaw+s.turn*u,s.odometer+s.length*u,effort);
        }
    }

    static Route[] Paths()
    {
        var inside=new Route(1.09f);
        var patrol=new Route(1.31f);
        var outer=new Route(1.24f);
        for(int i=0;i<4;i++)
        {
            int a=45+90*i;
            inside.Bend(a,a+90,Inner-Lane);
            inside.Stop(a+90,Inner-Lane,1,1.82f,i%2==0?1.83f:2.86f);
            patrol.Bend(-90*i,-90*(i+1),Inner+Lane);
            patrol.Stop(-90*(i+1),Inner+Lane,-1,0,1.1f+i*.32f);
        }
        // The break at the south-west airfield is deliberate. U-turns keep
        // both foot lanes clear of the pad, even when a shuttle is landing.
        for(int i=0;i<4;i++)
        {
            int a=270+i*90;
            outer.Bend(i==0?251:a-90,a,Outer-Lane);
            outer.Stop(a,Outer-Lane,1,.91f,2.4f+i*.34f);
        }
        outer.Bend(540,559,Outer-Lane);
        outer.Bend(559+180,559,Lane,Arc(559,Outer));
        for(int i=0;i<3;i++)
        {
            int a=495-i*90;
            outer.Bend(i==0?559:a+90,a,Outer+Lane);
            outer.Stop(a,Outer+Lane,-1,0,2.3f);
        }
        outer.Bend(315,251,Outer+Lane);
        outer.Bend(251,251-180,Lane,Arc(251,Outer));
        return new[]{inside,patrol,outer};
    }
    static Walk Sample(Route[] paths,int i,float time)
    {
        if(i<4)return paths[0].At(time,.06f+i*.25f+.037f*Sin(i*4.2f));
        if(i<8)return paths[1].At(time,.13f+(i-4)*.25f+.042f*Cos(i*2.7f));
        return paths[2].At(time,.035f+(i-8)*.1f+.027f*Sin(i*3.47f));
    }

    // Bind pose in metres, forward along +Z. Individual mechanical pieces
    // rotate around shoulders, head, hip, knee and ankle pivots.
    static void Suit(ColonyMesh m,List<int> joints,int i)
    {
        void Pivot()=>joints.Add(m.Vertices);
        Color32 paint=(i%5) switch {0=>Amber,1=>White,2=>Red,3=>Blue,_=>White};
        Color32 accent=i%5==1?Red:i%5==4?Blue:White;
        Pivot();
        m.Box(P(0,.04f,0),P(.275f,.147f,.197f),Coal);
        m.Box(P(0,.218f,0),P(.291f,.29f,.22f),paint);
        m.Box(P(0,.242f,.116f),P(.215f,.126f,.036f),Seal);
        m.Box(P(0,.253f,.138f),P(.117f,.031f,.011f),Beacon);
        m.Box(P(0,.101f,0),P(.308f,.038f,.241f),accent);
        m.Box(P(0,.232f,-.176f),P(.24f,.327f,.137f),Seal);
        m.Box(P(0,.257f,-.248f),P(.177f,.167f,.03f),accent);
        m.Box(P(0,.137f,-.248f),P(.101f,.027f,.02f),Tape);
        if(i%3==0)m.Box(P(.09f,.425f,-.173f),P(.021f,.23f,.021f),Coal);
        Pivot();
        m.Drum(P(0,0,0),.128f,.131f,.051f,Coal,8);
        m.Drum(P(0,.04f,0),.124f,.178f,.084f,accent,8);
        m.Drum(P(0,.122f,0),.178f,.158f,.124f,paint,8);
        m.Drum(P(0,.246f,0),.158f,.086f,.063f,paint,8);
        m.Box(P(0,.166f,.147f),P(.248f,.135f,.075f),Coal);
        m.Box(P(0,.173f,.189f),P(.223f,.105f,.024f),Glass);
        m.Box(P(0,.261f,.115f),P(.099f,.043f,.062f),Seal);
        m.Box(P(0,.265f,.152f),P(.072f,.025f,.019f),Beacon);
        for(int s=-1;s<=1;s+=2)
        {
            Pivot();
            m.Box(P(0,-.057f,0),P(.112f,.168f,.144f),paint);
            m.Box(P(0,-.031f,0),P(.118f,.04f,.15f),accent);
            m.Box(P(0,-.17f,.025f),P(.093f,.154f,.111f),Seal,Tilt(-18));
            m.Box(P(0,-.277f,.076f),P(.106f,.101f,.108f),Coal);
            if(s==1 && i%4==0)
            {
                m.Box(P(.03f,-.349f,.079f),P(.035f,.09f,.051f),Coal);
                m.Box(P(.03f,-.445f,.079f),P(.117f,.162f,.263f),Amber);
                m.Box(P(.03f,-.439f,.079f),P(.125f,.044f,.274f),Coal);
            }
            Pivot();
            m.Box(P(0,-.111f,0),P(.126f,.223f,.15f),paint);
            Pivot();
            m.Box(P(0,-.093f,0),P(.115f,.205f,.131f),Seal);
            m.Box(P(0,-.029f,.04f),P(.128f,.115f,.121f),accent);
            Pivot();
            m.Box(P(0,-.009f,.042f),P(.139f,.113f,.226f),Coal);
            m.Box(P(0,.004f,.103f),P(.14f,.073f,.108f),Seal);
        }
        Pivot();
        m.Drum(Vector3.zero,0,.228f,0,Umber,10);
        m.Drum(P(.16f,0,-.1f),0,.169f,0,Umber,9);
    }

    Mesh stream;
    Vector3[] source,normals,points,directions;
    Route[] routes;
    int[] ranges;
    int lastTick=int.MinValue,joint;

    internal static void Build(Transform root,Material alloy,int[] levels)
    {
        var bind=new ColonyMesh(15500);
        var parts=new List<int>(Count*11+1);
        for(int i=0;i<Count;i++)Suit(bind,parts,i);
        parts.Add(bind.Vertices);
        var group=bind.Bake(root,"Ares / surface crews",alloy,true);
        var crew=group.gameObject.AddComponent<AresCrew>();
        var mesh=group.GetComponent<MeshFilter>().sharedMesh;
        mesh.MarkDynamic();
        mesh.bounds=new Bounds(P(0,.8f,0),P(54,2,54));
        crew.stream=mesh;
        crew.source=mesh.vertices;
        crew.normals=mesh.normals;
        crew.points=new Vector3[mesh.vertexCount];
        crew.directions=new Vector3[mesh.vertexCount];
        crew.ranges=parts.ToArray();
        crew.routes=Paths();
        crew.Update();
    }

    void Part(Vector3 anchor,Quaternion rotation)
    {
        int begin=ranges[joint],end=ranges[++joint];
        var matrix=Matrix4x4.TRS(anchor,rotation,Vector3.one);
        for(int j=begin;j<end;j++)
        {
            points[j]=matrix.MultiplyPoint3x4(source[j]);
            directions[j]=matrix.MultiplyVector(normals[j]);
        }
    }

    void Pose(Walk walk,int i,float now)
    {
        float effort=walk.pace;
        float phase=walk.distance*(2*PI/.8f)+i*1.393f;
        float stride=Sin(phase)*effort;
        float sway=Cos(phase)*effort;
        float lift=.51f+.013f*(effort-2*stride*stride);
        var yaw=Yaw(walk.heading);
        Vector3 floor=walk.position;
        Vector3 hips=floor+yaw*P(sway*.018f,lift,0);
        var chest=yaw*Quaternion.Euler(4f*effort,-6*stride,-2*sway);
        Part(hips,chest);
        float gaze=(19-14*effort)*Sin(now*1.7f+i*5.31f);
        Part(hips+chest*P(0,.355f,0),yaw*Yaw(gaze));
        for(int s=-1;s<=1;s+=2)
        {
            float arm=s*stride*(s>0 && i%4==0?7:29);
            Part(hips+chest*P(s*.208f,.317f,0),yaw*Tilt(arm));
            // Solve equal-length upper and lower legs to a level boot.
            // Only the advancing foot leaves the pavement.
            const float leg=.246f;
            float dz=s*.196f*stride;
            float high=Max(0,s*sway);
            float ankle=.068f+.114f*high*high;
            float drop=lift-ankle;
            float line=-Atan2(dz,drop)*Rad2Deg;
            float bend=Acos(Clamp01(Sqrt(drop*drop+dz*dz)/(2*leg)))*Rad2Deg;
            Vector3 socket=hips+yaw*P(s*.079f,0,0);
            Quaternion thigh=yaw*Tilt(line-bend);
            Part(socket,thigh);
            Part(socket+thigh*P(0,-leg,0),yaw*Tilt(line+bend));
            Part(socket+yaw*P(0,-drop,dz),yaw);
        }
        Part(floor,Quaternion.identity);
    }
    void Update()
    {
        float time=AresTime.Now;
        int tick=FloorToInt(time*24);
        if(tick==lastTick)return;
        lastTick=tick;
        joint=0;
        for(int i=0;i<Count;i++)Pose(Sample(routes,i,time),i,time);
        const MeshUpdateFlags flags=MeshUpdateFlags.DontRecalculateBounds;
        stream.SetVertices(points,0,points.Length,flags);
        stream.SetNormals(directions,0,directions.Length,flags);
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        var paths=Paths();
        var mesh=new ColonyMesh(15500);
        var parts=new List<int>();
        var poses=new Walk[Count];
        var travelled=new float[Count];
        var stopped=new bool[Count];
        for(int i=0;i<Count;i++)Suit(mesh,parts,i);
        mesh.Check("Ares / crew");
        if(parts.Count!=Count*11)throw new System.InvalidOperationException("Crew / pose ranges");
        for(int tick=0;tick<=3200;tick++)
        for(int i=0;i<Count;i++)
        {
            Walk w=Sample(paths,i,tick*.1f);
            float r=w.position.magnitude;
            float angle=Repeat(Atan2(w.position.x,w.position.z)*Rad2Deg,360);
            if(i<8 ? r<5.7f || r>8.6f : r<24.2f || r>26.2f || (angle>202 && angle<248))
                throw new System.InvalidOperationException("Crew / route "+i);
            if(tick>0)
            {
                float d=Vector3.Distance(w.position,poses[i].position);
                if(d>.14f)throw new System.InvalidOperationException("Crew / speed "+i);
                travelled[i]+=d;
                if(d<.0001f)stopped[i]=true;
            }
            for(int j=0;j<i;j++)
                if((poses[j].position-w.position).sqrMagnitude<.36f)
                    throw new System.InvalidOperationException("Crew / spacing "+i+" & "+j);
            poses[i]=w;
        }
        for(int i=0;i<Count;i++)if(travelled[i]<160 || !stopped[i])
            throw new System.InvalidOperationException("Crew / activity "+i);
        Debug.Log("Frontier / Crew / OK / "+Count+" workers, sidewalks, pauses and clearances over 320 s");
    }
#endif
}
}
