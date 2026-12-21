namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// All distances here are in metres from the local landing apron. The arena,
// landing, objective pads and lift entrances stay level. The same profile
// drives the decks, the physics mesh, navigation, the actors and the camera.
public static class ColonyTraversal
{
    internal readonly struct Span
    {
        public readonly int start,top,lip,end;
        public readonly float rise;
        public readonly bool ramp;
        public Span(int start,int top,int lip,int end,float rise,bool ramp=false)
        {
            this.start=start; this.top=top; this.lip=lip; this.end=end;
            this.rise=rise; this.ramp=ramp;
        }
        public float Elevation(float z)
        {
            if (z<start || z>end) return 0;
            if (z<top) return rise * ((z-start)/(top-start));
            if (z<=lip) return rise;
            // Blend into level ground at each end of the run without
            // flattening the middle of the slide.
            float t=(z-lip)/(end-lip);
            return rise * (1 - t*(.32f+.68f*t*(3-2*t)));
        }
    }

    // One entry for each individually sited crossing, from the first stair
    // through the upper deck and the lip of the slide to its run-out.
    static readonly Span[][] spans = {
        new Span[]{ new(8,17,36,49,3.2f),new(105,117,186,198,4.2f),new(256,267,286,298,3.4f,true),new(355,367,435,448,4.6f) },
        new Span[]{ new(47,61,136,149,5.1f),new(203,217,235,248,4.4f) },
        new Span[]{ new(8,17,35,41,2.4f),new(102,116,135,141,2.2f,true),new(156,167,185,197,3.6f) },
        new Span[]{ new(8,17,35,41,2.25f),new(98,109,135,149,4.3f,true),new(158,167,185,207,3.65f),new(250,267,285,302,5.4f,true) },
        new Span[]{ new(52,67,85,91,2.35f),new(152,166,185,191,2.25f,true),new(203,217,235,249,5.45f),new(302,317,335,359,5.5f) },
        new Span[]{ new(8,17,35,41,2.2f,true),new(98,109,135,148,4),new(248,267,285,305,5.7f,true),new(358,367,385,401,3.4f) },
        new Span[]{ new(46,65,86,91,2.3f),new(147,158,185,198,3.8f,true),new(248,267,285,301,4.8f),new(408,417,435,452,3.7f) },
        new Span[]{ new(8,17,35,41,2.35f),new(52,67,85,91,2.35f,true),new(162,167,235,241,2.3f),new(298,317,335,352,5.9f),new(458,467,485,500,3.8f,true),new(505,517,535,541,2.4f) },
        System.Array.Empty<Span>(), // Rusthaven is built around a level roadway.
        System.Array.Empty<Span>(), // Helios has two overlapping, independently accessible floors.
        System.Array.Empty<Span>(), // Ferrum uses independent local gantries.
        System.Array.Empty<Span>(), // Night Arcade skywalks overlap street level.
        System.Array.Empty<Span>(), // Polar Station
        System.Array.Empty<Span>()  // Red Arsenal uses the same two-level solver.
    };
    internal static Span[] Crossings => spans[MissionTravel.Map-3];

    public static float Height(float z)
    {
        if (MissionTravel.Map<3 || z<0) return 0;
        foreach (var s in Crossings)
        {
            if (z<s.start) break;
            if (z<s.end) return s.Elevation(z);
        }
        return 0;
    }
    internal static float HalfChute => MissionTravel.Map switch {3=>4.4f,6=>5.3f,8=>3.1f,10=>3.6f,_=>3.9f};
    public static bool Slide(Vector3 world)
    {
        float z=world.z-DuneWorld.Origin;
        if (MissionTravel.Map<3 || z<0) return false;
        foreach(var s in Crossings)
        {
            if(z<s.lip) return false;
            if(z<s.end) return Abs(world.x-ColonyPath.Center(z))<=HalfChute;
        }
        return false;
    }
    internal static float Drift(Vector3 p)
    {
        float z=p.z-DuneWorld.Origin;
        float center=ColonyPath.Center(z);
        return (ColonyPath.Center(z+.5f)-ColonyPath.Center(z-.5f)) + Clamp((center-p.x)*.21f,-.5f,.5f);
    }

    // Half-sector survey stations. The plant's two arenas and all end
    // gates align with the fixed coordinates of the original set dressing.
    static readonly float[][] bends={
        new float[]{0,0,-10,-9,8,2,-11,-7,0,0,0,5,-11,-8,8,11,-7,-9,0},
        new float[]{0,0,-10,8,10,-10,-8,9,2,6,0},
        new float[]{0,0,9,3,-10,-6,9,2,-11,-7,0},
        new float[]{0,0,-8,-11,6,10,-10,-5,9,11,-7,5,-11,-8,0},
        new float[]{0,0,-11,3,11,-5,-11,6,11,0,-11,-8,7,10,-10,-9,0},
        new float[]{0,0,10,-9,-11,7,10,-7,8,10,-8,-10,4,10,-7,11,1,-9,0},
        new float[]{0,0,-9,8,11,3,-11,-8,7,10,-6,6,-11,-3,8,10,-8,-11,9,8,0},
        new float[]{0,0,-11,8,11,-8,-11,9,10,-10,-8,11,-7,-10,7,11,-8,-11,8,-11,10,-7,0}
    };
    internal static float Bend(float z)=>RouteBend(MissionTravel.Map,z);
    internal static float RouteBend(int map,float z)
    {
        if (map<3 || map>=11 || z<24 || z>(ColonyPath.SectorCount(map)-1)*50-2) return 0;
        var line=bends[map-3];
        int i=FloorToInt(z/25);
        float b=i==line.Length-2 || (map==3 && i==7) ? 23 : 25;
        return SmoothStep(line[i],line[i+1],Clamp01((z-25*i)/b));
    }

    // L/R pull the traveller across the entire hall through a narrow elbow.
    // S/Z double back through paired baffles. D opens both sides of the
    // machinery island. H/K are single-sided docks with a wide approach.
    static readonly string[] halls={
        "LZDRDHDSK","HSDDR","RZLDH","LKDRSDZ","RSDHKDLZ",
        "HLDRLDKSD","LHDZSDKRDH","ZRDLKDSHDRZ","LHDRHDLSDKR","KRDLHDSZDRK","HLDRKDSZDRK","LDKHDLSZDRK","KDLHDSRZDLH","RDHLKDLZHRD"
    };
    internal static char Hall(int sector)=>halls[MissionTravel.Map-3][sector-1];
    internal static bool Switchback(int n)=> n== (MissionTravel.Map switch {
        3=>2,4=>5,5=>3,6=>2,7=>7,8=>7,>=9=>8,_=>0});

    // Reach the tread top when laying out the luminous evacuation path.
    internal static float PaintHeight(float z)
    {
        foreach (var s in Crossings)
        {
            if (z<s.start) break;
            if (z>=s.top || s.ramp) continue;
            int count=s.rise/(s.top-s.start)>.375f ? 3:2;
            return s.Elevation((Floor(z*count)+.5f)/count);
        }
        return Height(z);
    }
}

// A single mobile draw per crossing. Plates, rails, chevrons and side
// girders share the region's existing metal/lighting shader.
public sealed partial class ColonyWorks
{
    void BuildTraversals()
    {
        foreach(var s in ColonyTraversal.Crossings)
        {
            BuildSpan(s);
            var draw=Finish("Transit | "+s.start+"–"+s.end);
            bridges.Add(draw);
        }
    }

    readonly System.Collections.Generic.List<MeshRenderer> bridges=new();
    void BuildSpan(ColonyTraversal.Span span)
    {
        int map=MissionTravel.Map;
        Color32 pavement=map switch {
            3=>new(117,154,159,255),4=>new(185,192,185,255),5=>new(149,158,115,255),
            6=>new(165,211,239,255),7=>new(126,99,81,255),8=>new(130,131,129,255),
            9=>new(97,95,142,255),_=>new(101,94,105,255) };
        var alternate=Color32.Lerp(pavement,Steel,.28f);
        Color32 ceramic=Color32.Lerp(pavement,Bone,.4f);
        Color32 slick=map==6 ? new(186,226,240,255):map==3 ? new(33,108,124,255):Dark;
        Color32 safety=map switch {3 or 4=>new(245,165,55,255),6=>new(32,101,178,255),_=>plate};
        float chute=ColonyTraversal.HalfChute;
        float C(float z)=>ColonyPath.Center(z);
        float W(float z)=>ColonyPath.Width(z);
        float H(float z)=>span.Elevation(z);
        void Face(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 t)
        {
            int k=pos.Count;
            var normal=Vector3.Cross(b-a,d-a).normalized;
            pos.Add(a);pos.Add(b);pos.Add(c);pos.Add(d);
            for(int i=0;i<4;i++){colors.Add(t);normals.Add(normal);}
            indices.Add(k);indices.Add(k+1);indices.Add(k+2);
            indices.Add(k);indices.Add(k+2);indices.Add(k+3);
        }

        // Continuous slope for sweeps and the camera; the visual treads
        // straddle that slope to avoid feeding steps into the eye height.
        int rings=span.end-span.start+1;
        var path=new Vector3[rings*2];
        var tri=new int[(rings-1)*6];
        for(int i=0;i<rings;i++)
        {
            int z=span.start+i;
            path[2*i]=P(C(z)-W(z)-.12f,H(z),z);
            path[2*i+1]=P(C(z)+W(z)+.12f,H(z),z);
            if(i==rings-1) break;
            int k=i*2,j=i*6;
            tri[j]=k;tri[j+1]=k+2;tri[j+2]=k+3;
            tri[j+3]=k;tri[j+4]=k+3;tri[j+5]=k+1;
        }
        var ground=new GameObject("Transit | Surface"){layer=LayerMask.NameToLayer("Ground")};
        ground.transform.SetParent(transform,false);
        var colliderMesh=new Mesh{name="Walkable incline",vertices=path,triangles=tri};
        owned.Add(colliderMesh);
        ground.AddComponent<MeshCollider>().sharedMesh=colliderMesh;

        for(int z=span.start;z<span.end;z++)
        {
            bool steps=z<span.top && !span.ramp;
            bool slide=z>=span.lip;
            float w=W(z),r=W(z+1);
            float h=H(z),f=H(z+1);
            Vector3 p=P(C(z),h,z),q=P(C(z+1),f,z+1);
            Vector3 X=Vector3.right,Y=Vector3.up;
            void Strip(float a,float b,float a1,float b1,float lift,Color32 tint)
            {
                var j=p+Y*lift;var k=q+Y*lift;
                Face(j+X*a,k+X*a1,k+X*b1,j+X*b,tint);
            }
            if(steps)
            {
                int count=span.rise/(span.top-span.start)>.375f ? 3:2;
                for(int i=0;i<count;i++)
                {
                    float d=1f/count,a=i*d,b=(i+1)*d;
                    Vector3 u=Vector3.Lerp(p,q,a),v=Vector3.Lerp(p,q,b);
                    float rise=(f-h)*d;
                    u.y+=rise*.5f;
                    v.y=u.y;
                    Vector3 l=X*Lerp(w,r,a),t=X*Lerp(w,r,b);
                    Face(u-l,v-t,v+t,u+l,(z+i)%2==0?alternate:pavement);
                    Face(u-l-Y*rise,u-l,u+l,u+l-Y*rise,Dark);
                    Face(u-l+Y*.006f,Vector3.Lerp(u-l,v-t,.13f)+Y*.006f,Vector3.Lerp(u+l,v+t,.13f)+Y*.006f,u+l+Y*.006f,safety);
                    for(int e=-1;e<=1;e+=2)
                    {
                        Vector3 marker=u+X*(e*(chute+.17f));
                        Quad(marker+P(0,-rise*.45f,-.007f),Y*(rise*.168f),X*.38f,accent);
                    }
                }
            }
            else
            {
                Strip(-w,w,-r,r,0,Dark);
                for(int col=0;col<6;col++)
                {
                    float a=col/3f-1, b=(col+1)/3f-1;
                    Strip(w*a+.023f,w*b-.023f,r*a+.023f,r*b-.023f,.009f,(col+z/3)%2==0?pavement:alternate);
                }
                if(z%3==0)
                    Face(p-X*w+Y*.012f,Vector3.Lerp(p-X*w,q-X*r,.05f)+Y*.012f,Vector3.Lerp(p+X*w,q+X*r,.05f)+Y*.012f,p+X*w+Y*.012f,Dark);
                if(slide)
                {
                    Strip(-chute,chute,-chute,chute,.019f,slick);
                    for(int j=-2;j<=2;j++)
                    {
                        float at=j*chute*.39f;
                        Strip(at-.058f,at+.058f,at-.058f,at+.058f,.024f,plate);
                    }
                }
                if((slide && z%2==0) || z==span.lip-2 || (z<span.top && z%3==0))
                {
                    for(int sign=-1;sign<=1;sign+=2)
                    {
                        Vector3 tail=Vector3.Lerp(p,q,.18f)+X*(sign*1.35f)+Y*.044f;
                        Vector3 tip=Vector3.Lerp(p,q,.73f)+Y*.044f;
                        Quad((tail+tip)*.5f,(q-p)*.091f,(tail-tip)*(.51f*sign),accent);
                    }
                }
            }
            for(int e=-1;e<=1;e+=2)
            {
                Vector3 l=p+X*(w*e),t=q+X*(r*e);
                if(e>0) Face(l-Y*(h+.2f),l,t,t-Y*(f+.2f),Steel);
                else Face(l-Y*(h+.2f),t-Y*(f+.2f),t,l,Steel);
                var axis=(t-l)*.5f;
                var mid=(t+l)*.5f;
                for(int j=0;j<2;j++)
                {
                    Vector3 bar=mid+Y*(.37f+j*.61f)-X*(.12f*e);
                    Quad(bar,axis,Y*(.071f*e),j==0?Steel:ceramic);
                    Quad(bar+Y*.071f,axis,X*.077f,ceramic);
                    Quad(bar-X*(.024f*e),axis,Y*(.018f*e),accent);
                }
                if(z%2==0){
                    Box(l+Y*.54f-X*(.12f*e),.21f,1.08f,.16f,Dark);
                    Box(l+Y*1.08f-X*(.12f*e),.21f,.09f,.16f,safety);
                }
                if(steps)continue;
                float runner=chute*e;
                Strip(runner-.23f,runner+.23f,runner-.23f,runner+.23f,.037f,slide?safety:Steel);
                Strip(runner-.055f,runner+.055f,runner-.055f,runner+.055f,.041f,slide || z%4==0?accent:Dark);
                float left=(w-.65f)*e, right=(r-.65f)*e;
                Strip(left-.45f,left+.45f,right-.45f,right+.45f,.019f,safety);
                Strip(left-.26f,left+.26f,right-.26f,right+.26f,.023f,Dark);
                if(slide){
                    float border=(chute+.19f)*e;
                    var m=(p+q)*.5f+X*border;
                    Quad(m+Y*.185f,(q-p)*.5f,Y*(.144f*e),safety);
                    Quad(m+Y*.33f,(q-p)*.5f,X*.134f,safety);
                    Quad(m+Y*.34f,(q-p)*.5f,X*.029f,accent);
                }
            }
        }
    }

    void Junction(int n,float z)
    {
        char kind=ColonyTraversal.Hall(n);
        float at=z+25, center=ColonyPath.Center(at), y=ColonyTraversal.Height(at);
        bool paired=ColonyPath.Fork(n);
        if(!paired)
        {
            var foot=P(center,y,at);
            Solid(P(center,(y+3)*.5f,at),P(12,y+3,3),"Machinery island");
            ColonyMachinery.Place(transform,MissionTravel.Map,n,foot);
        }
        // On divided islands the player's first choice is genuine. Other
        // bends close one exit, sometimes reversing twice around the plant.
        if (ColonyTraversal.Switchback(n))
        {
            Switchback(z,ColonyPath.Side(n));
            return;
        }
        if (kind=='D' || paired) return;
        int exit=kind=='L' || kind=='H' || kind=='S' ? -1:1;
        Baffle(at, -exit, 5.96f, 3f, 2.7f);
        if(kind=='K' || kind=='H') return;
        int map=MissionTravel.Map;
        bool reserved=(n==1 && (map==4||map==7)) || (n==2 && (map==4||map==5)) ||
            (n==3 && map>=6 && map<9) || (n==4 && map>=9);
        if(!reserved) Baffle(z+11.8f, exit, -4.6f,1.3f,2.1f);
        if(kind=='S'||kind=='Z') Baffle(z+30, exit,-3.3f,1.1f,2.35f);
    }

    // Two interleaved guide vanes form actual 180 degree hairpins within
    // a sector. A return never re-arms a trigger in the preceding area.
    // The tightest aisle is over three metres wide, allowing passing.
    void Switchback(float z,int exit)
    {
        float c=ColonyPath.Center(z+25), inWall=c-exit*4.25f, outWall=c-exit*.30f;
        // A service hatch bypasses both hairpins. Split the real divider
        // (including its nav footprint), never the objective or boss seals.
        const float breach=10.4f;
        Baffle(z+25,-exit,5.96f,3,2.7f,breach-ServicePassage.HalfWidth);
        Baffle(z+25,-exit,breach+ServicePassage.HalfWidth,3,2.7f);
        ServicePassage.Install(transform,P(c-exit*breach,ColonyTraversal.Height(z+25),z+25));
        Baffle(z+11.8f,exit,(inWall-ColonyPath.Center(z+11.8f))*exit-.35f,1.3f,2.1f);
        Rib(inWall,z+11.8f,z+20.2f,.70f);
        Rib(outWall,z+16.2f,z+24.3f,.78f);
        // A chain of lit pairs leads around both noses. The back edge of
        // each arrow points along the route even with the overhead camera.
        Vector3 Go(float lateral,float step)=>P(c+exit*lateral,0,z+step);
        Vector3 a=Go(-6.48f,13.4f), b=Go(-6.48f,21.8f), d=Go(-2.28f,21.8f);
        Vector3 e=Go(-2.28f,14.18f),f=Go(2.64f,14.18f);
        Arrows(a,b);Arrows(b,d);Arrows(d,e);Arrows(e,f);
        float approach=MissionTravel.Map>=8?11.5f:9;
        Arrows(f,Go(approach,16.3f));
        Arrows(Go(approach,16.3f),Go(approach,26.8f));

        void Arrows(Vector3 from,Vector3 to)
        {
            var delta=to-from;
            var axis=delta.normalized;
            var wing=Vector3.Cross(Vector3.up,axis);
            int count=CeilToInt(delta.magnitude/1.76f);
            for(int i=0;i<count;i++)
            {
                var p=from+delta*((i+.5f)/count);
                for(int sign=-1;sign<=1;sign+=2)
                {
                    var q=p+wing*(.21f*sign);
                    q.y=ColonyTraversal.PaintHeight(q.z)+(MissionTravel.Map==3?.115f:.058f);
                    var v=wing*.21f-axis*(.13f*sign);
                    var u=axis*.058f;
                    float grade=(ColonyTraversal.Height(q.z+.24f)-ColonyTraversal.Height(q.z-.24f))/.48f;
                    v.y=v.z*grade; u.y=u.z*grade;
                    Quad(q-Vector3.up*.016f,u*1.95f,v*1.12f,Dark);
                    Quad(q,u*1.24f,v,accent);
                }
            }
        }
        void Rib(float x,float first,float last,float thick)
        {
            float length=last-first, mid=(first+last)*.5f;
            float high=ColonyTraversal.Height(last)+1.82f;
            Solid(P(x,high*.5f,mid),P(thick,high,length),"Switchback");
            Box(P(x,high*.5f,mid),thick-.11f,high,length,Dark);
            var rim=RimPaint(MissionTravel.Map,plate);
            Box(P(x,high-.16f,mid),thick,.32f,length,rim);
            StationTrim(P(x,high,mid),length,thick,true);
            Box(P(x,high+.008f,mid),.18f,.035f,length,accent);
            int bays=CeilToInt(length/1.4f);
            float pitch=length/bays;
            for(int i=0;i<bays;i++)
            {
                float t=first+(i+.5f)*pitch;
                Box(P(x,high*.5f-.21f,t),thick-.025f,high-.49f,pitch-.15f,Steel);
                Box(P(x,high-.9f,t),thick,1.04f,pitch-.31f,rim);
                Box(P(x,high-.9f,t),thick+.03f,.77f,pitch-.39f,Dark);
                Box(P(x,high-.9f,t),thick+.05f,.12f,pitch-.5f,accent);
            }
            for(int i=-1;i<=1;i+=2)
            {
                float t=mid+i*(length*.5f-.07f);
                Box(P(x,high*.5f,t),thick,high,.16f,Dark);
                Box(P(x,high*.5f,t+i*.09f),thick*.63f,high-.23f,.053f,accent);
            }
        }
    }

    // Ribbed service walls have a continuous footprint down to y=0,
    // keeping the shared 2D nav grid and 3D projectiles in agreement.
    void Baffle(float z, int side, float inset, float depth, float tall, float outer=0)
    {
        float c=ColonyPath.Center(z),w=outer>0 ? outer : ColonyPath.Width(z)+2.25f;
        float len=w-inset,mid=c+side*(w+inset)*.5f,h=ColonyTraversal.Height(z);
        float high=tall+h, top=high-.11f;
        Solid(P(mid,high*.5f,z),P(len,high,depth),"Route divider");
        Box(P(mid,high*.5f,z),len,high,depth-.08f,Dark);
        var rim=RimPaint(MissionTravel.Map,plate);
        Box(P(mid,top,z),len,.22f,depth,rim);
        StationTrim(P(mid,high,z),len,depth);
        int bays=CeilToInt(len/2.5f);
        float pitch=len/bays;
        for(int i=0;i<bays;i++)
        {
            float x=c+side*(inset+(i+.5f)*pitch);
            Box(P(x,top-.87f,z),pitch-.14f,1.42f,depth+.005f,Steel);
            Box(P(x,top-.87f,z),pitch-.32f,1.13f,depth+.04f,rim);
            Box(P(x,top-.87f,z),pitch-.53f,.78f,depth+.078f,Dark);
            if(i%3==0 || i==1)
            {
                for(int face=-1;face<=1;face+=2)
                for(int d=-1;d<=1;d+=2)
                    Box(P(x,top-.87f+.144f*d,z+face*(depth*.5f+.052f)),.63f,.117f,.023f,accent,side*d*30);
            }
            else
                Box(P(x,top-.87f,z),pitch-.61f,.07f,depth+.102f,Steel);
        }
        Box(P(c+side*(inset+.14f),top-.86f,z),.13f,1.68f,depth+.12f,accent);
    }
}
}
