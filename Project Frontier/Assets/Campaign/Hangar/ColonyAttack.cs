namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Each scout has one attack queue. Share its one warning mesh across the
// patrol rather than maintaining a mesh and renderer for every ambush post.
[DisallowMultipleComponent]
public sealed partial class ColonyAttack : MonoBehaviour
{
    enum Move
    {
        Wake, Dive, Induction, Arc, Seeds, Piston, Breaker, Sluice, Cross, Crown, Roots, Arms, Heart,
        ChargeTrack, Fracture, Forge, Salvage, Spores, Verdict
    }
    enum Shape { Disc, Lane, Fan, Flood, Diamond, Annulus }

    struct Zone
    {
        public Shape shape;
        public Vector3 origin, axis;
        public float reach, half;

        public bool Contains(Vector3 point)
        {
            Vector3 offset = point-origin;
            offset.y = 0;
            float along = Vector3.Dot(offset,axis);
            if (shape == Shape.Lane)
                return along>=0 && along<=reach && Abs(offset.x*axis.z-offset.z*axis.x)<=half;
            if (shape == Shape.Diamond)
                return Abs(along)/reach+Abs(offset.x*axis.z-offset.z*axis.x)/half<=1;
            if (offset.sqrMagnitude>reach*reach) return false;
            if (shape==Shape.Annulus) return offset.sqrMagnitude>=half*half;
            if (shape==Shape.Flood) return (offset-axis).sqrMagnitude>half*half;
            return shape==Shape.Disc || along>=offset.magnitude*Cos(half*Deg2Rad);
        }
    }

    // Nothing here follows the scout after lock-on. These same shapes feed
    // the hit test, contour, flash and the raised warning traces in FPS.
    readonly Zone[] zones = new Zone[3];
    int count, beats, segments;
    Move move;
    Vector3 source, locked, safeIsland, crownAxis, axis;
    EnemyAttack owner;
    float charge, flashEnd, wakeLength;
    bool committed;
    internal bool LastInCycle { get; private set; }

    static Vector3 Flat(Vector3 value) { value.y=0; return value; }
    static Vector3 Floor(Vector3 value) { value.y=.108f+CommandBridge.Surface(value); return value; }
    static Vector3 Side(Vector3 dir) => new(dir.z,0,-dir.x);
    static Vector3 Rotate(Vector3 dir,float degrees) =>
        Cos(degrees*Deg2Rad)*dir+Sin(degrees*Deg2Rad)*Side(dir);
    void Disc(Vector3 p,float radius) =>
        zones[count++]=new Zone{shape=Shape.Disc,origin=Floor(p),reach=radius,axis=Vector3.forward};
    void Lane(Vector3 from,Vector3 direction,float length,float width) =>
        zones[count++]=new Zone{shape=Shape.Lane,origin=Floor(from),axis=direction,reach=length,half=width};
    void Fan(Vector3 from,Vector3 direction,float length,float halfAngle) =>
        zones[count++]=new Zone{shape=Shape.Fan,origin=Floor(from),axis=direction,reach=length,half=halfAngle};

    internal bool OwnedBy(EnemyAttack actor) => owner==actor && committed;

    void Open(EnemyAttack actor,Vector3 aim)
    {
        owner=actor;
        residueUntil=0;
        committed=true;
        source=actor.transform.position;
        locked=aim;
        axis=Flat(aim-source).normalized;
        if (axis.sqrMagnitude<.01f) axis=Vector3.back;
        charge=flashEnd=0;
        count=beats=0;
        HasGraft=false;
        segments=LocalGameSettings.Quality==0 ? 22 : 32;
        LastInCycle=false;
        if (!mesh) CreateBatch();
    }

    internal void BeginWake(EnemyAttack actor,int map,Vector3 direction,float length)
    {
        Open(actor,actor.Aim);
        move=map>=6 ? Move.ChargeTrack : map==3 ? Move.Wake : Move.Dive;
        if (move==Move.ChargeTrack) accent=Signature(map);
        axis=direction;
        wakeLength=length;
    }

    internal float Begin(EnemyAttack actor,int map,int kind,int phase,int turn,Vector3 aim)
    {
        Open(actor,aim);
        if (map>=6) return BeginOuter(map,kind,phase,turn);
        Vector3 lateral=Side(axis);
        float distance=Flat(locked-source).magnitude;
        if (kind==2)
        {
            if (map==3)
            {
                move=Move.Induction;
                Disc(aim,2.52f);
                return 1.48f;
            }
            if (map==4)
            {
                move=Move.Arc;
                Lane(aim-lateral*4.8f,lateral,9.6f,1.15f);
                return 1.19f;
            }
            move=Move.Seeds;
            Disc(aim,1.66f);
            Disc(aim+lateral*3.48f-axis*.92f,1.48f);
            Disc(aim-lateral*3.48f-axis*.92f,1.48f);
            return 1.26f;
        }

        if (kind==3)
        {
            move=Move.Piston;
            Disc(aim,2.8f);
            if (phase>=2) Disc(aim+lateral*(turn%2==0?4.7f:-4.7f),2.33f);
            if (phase>=3) Disc(aim+axis*4.45f,2.33f);
            return 1.84f-.12f*phase;
        }

        var center=actor.ArenaCenter;
        // The apron just beyond the circular arena is walkable. A player
        // retreating that far should see a directed strike they can dodge.
        bool onApron=Flat(aim-center).sqrMagnitude>22*22;
        if (map==3)
        {
            if (!onApron && phase>1 && turn%2==1)
            {
                move=Move.Sluice;
                // Every other salvo floods two of the three pump platforms.
                // Cycling in pairs moves the safe island even in a long duel.
                int safe=turn/2%3;
                var island=new Vector3(safe==2?0:safe==0?-9:9,0,safe==2?9:-9);
                safeIsland=Floor(center+island);
                zones[count++]=new Zone {shape=Shape.Flood,origin=Floor(center),axis=island,reach=22,half=5};
                // A scout at the far edge must still have time to reach dry ground.
                return Max(2.55f,.65f+Max(0,Flat(aim-safeIsland).magnitude-5)/5);
            }
            move=Move.Breaker;
            Lane(source,axis,distance+4.5f,phase==1 ? 1.68f : 2);
            return 1.48f;
        }
        if (map==4)
        {
            LastInCycle=turn%3==2;
            if (phase==3 && !onApron)
            {
                move=Move.Crown;
                if (turn%3==0 || crownAxis.sqrMagnitude<.5f)
                {
                    crownAxis=Flat(aim-center).normalized;
                    if(crownAxis.sqrMagnitude<.5f) crownAxis=axis;
                }
                Vector3 ray=Rotate(crownAxis,120*(turn%3));
                Fan(center,ray,22,58);
                locked=center+ray*10f;
                return 1.43f;
            }
            move=Move.Cross;
            Vector3 first=Rotate(axis,phase==1?0:38);
            Lane(aim-first*12f,first,24f,1.16f);
            if (phase>1)
            {
                Vector3 other=Rotate(axis,-38);
                Lane(aim-other*12f,other,24f,1.16f);
            }
            return 1.42f;
        }

        if (phase==1 && !onApron)
        {
            move=Move.Roots;
            Vector3 ray=Flat(aim-center).normalized;
            if(ray.sqrMagnitude<.5f) ray=axis;
            // A narrow pair of opposite growths. Cap their width near the
            // rim, so a single well-timed roll can still escape the sector.
            float half=Clamp(Atan2(3.55f,Flat(aim-center).magnitude)*Rad2Deg,10f,32f);
            Fan(center,ray,22,half);
            Fan(center,-ray,22,half);
            return 1.4f;
        }
        if(phase<3)
        {
            move=Move.Arms;
            Vector3 arm=Rotate(lateral,turn%2==0 ? 16 : -16);
            Lane(aim-arm*10,arm,20,1.62f);
            Disc(aim+axis*3.3f,2.4f);
            return 1.26f;
        }
        move=Move.Heart;
        Vector3 root=source+lateral*(turn%2==0?6.2f:-6.2f);
        Vector3 reach=Flat(aim-root);
        Lane(root,reach.sqrMagnitude<.01f?axis:reach.normalized,reach.magnitude+3,1.55f);
        Disc(root,2.2f);
        Disc(aim,2.4f);
        return 1.5f;
    }

    internal Vector3 Advance(float progress,Vector3 player)
    {
        charge=progress;
        if(move==Move.Induction)
        {
            if(progress<.34f && NereidaWorld.IsWet(player))
            {
                locked=player;
                zones[0].origin=Floor(player);
            }
            if(beats==0 && progress>=.34f)
            {
                beats=1;
                HangarSignals.Emit(HangarSignals.Cue.Warning,source);
            }
        }
        else if (move==Move.Piston && beats<3 && progress>=.09f+beats*.29f)
        {
            beats++;
            HangarSignals.Emit(beats==2 ? HangarSignals.Cue.Swipe : HangarSignals.Cue.ClawHit,source);
        }
        return locked;
    }

    internal void Cancel(EnemyAttack actor)
    {
        if (owner!=actor) return;
        residueUntil=0;
        committed=false;
        flashEnd=0;
        owner=null;
        if (batch) batch.enabled=false;
    }

    internal bool Resolve(PlayerHealth player,float damage)
    {
        if (!committed) return false;
        committed=false;
        flashEnd=Time.time+.31f;
        HangarSignals.Emit(move switch {
            Move.Crown or Move.Cross or Move.Induction or Move.Arc or Move.Verdict => HangarSignals.Cue.OrbCast,
            Move.Salvage => HangarSignals.Cue.ClawHit,
            Move.Forge => HangarSignals.Cue.OrbBurst,
            _ => HangarSignals.Cue.Swipe
        },source);
        Vector3 p=player.transform.position;
        if(batch && owner && !owner.ColonyBoss && (move==Move.Forge || move==Move.Spores))
            damage=LeaveResidue(player,damage);
        if (!batch || player.IsInvulnerable || p.y-CommandBridge.Surface(p)>=1.68f ||
            (move==Move.Induction && !NereidaWorld.IsWet(p)) ||
            ArenaObstacleMotion.BlocksSight(source,p)) return false;
        for(int i=0;i<count;i++)
        {
            if (!zones[i].Contains(p)) continue;
            player.TakeDamageFrom(damage,zones[i].origin);
            return true;
        }
        return false;
    }

    // Keep the buffers resident for the mission. The warning has a single
    // draw call and does not spawn line renderers or particle objects per hit.
    // At full detail the foundry ring and two jets need at most
    // 36*6 + 9*2 + 2*(32*4 + 8*2 + 6*2) = 546 quads.
    const int Capacity=576;
    MeshRenderer batch;
    Material material;
    Mesh mesh;
    Vector3[] vertices;
    Color[] colors;
    int[] indices;
    int cursor;

    void CreateBatch()
    {
        var shader=Resources.Load<Shader>("ColonyAttackSignal");
        if (!shader || !shader.isSupported) return;
        var go=new GameObject("Colony warning",typeof(MeshFilter),typeof(MeshRenderer));
        if(go.scene!=gameObject.scene)
            UnityEngine.SceneManagement.SceneManager.MoveGameObjectToScene(go,gameObject.scene);
        mesh=new Mesh {name="Colony warning"};
        mesh.MarkDynamic();
        go.GetComponent<MeshFilter>().sharedMesh=mesh;
        material=new Material(shader) {name="Colony warning"};
        batch=go.GetComponent<MeshRenderer>();
        batch.enabled=false;
        batch.sharedMaterial=material;
        batch.receiveShadows=false;
        batch.shadowCastingMode=ShadowCastingMode.Off;
        batch.lightProbeUsage=LightProbeUsage.Off;
        batch.reflectionProbeUsage=ReflectionProbeUsage.Off;
        batch.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        vertices=new Vector3[Capacity*4];
        colors=new Color[Capacity*4];
        indices=new int[Capacity*6];
        for(int i=0;i<Capacity;i++)
        {
            int j=i*4,k=i*6;
            indices[k]=j; indices[k+1]=j+1; indices[k+2]=j+2;
            indices[k+3]=j; indices[k+4]=j+2; indices[k+5]=j+3;
        }
        mesh.vertices=vertices;
    }

    void Quad(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color tint)
    {
        vertices[cursor]=a; vertices[cursor+1]=b; vertices[cursor+2]=c; vertices[cursor+3]=d;
        colors[cursor]=colors[cursor+1]=colors[cursor+2]=colors[cursor+3]=tint;
        cursor+=4;
    }

    // The thin horizontal footprint and its vertical ribbon are readable
    // from a cutaway camera as well as standing directly beside the marker.
    void Stroke(Vector3 a,Vector3 b,float width,Color tint,float rise=0)
    {
        Vector3 s=Side(b-a).normalized*width;
        Quad(a-s,b-s,b+s,a+s,tint);
        if (rise<=0) return;
        Vector3 up=Vector3.up*rise;
        Quad(a,b,b+up,a+up,tint*.42f);
    }

    void Spark(Vector3 p,float height,float width,Color hue)
    {
        Vector3 x=Vector3.right*width,z=Vector3.forward*width,u=Vector3.up*height;
        Quad(p-x,p+x,p+u+x*.08f,p+u-x*.08f,hue);
        Quad(p-z,p+z,p+u+z*.08f,p+u-z*.08f,hue);
    }

    void DrawLane(Zone zone,Color rim,Color fill,float burst)
    {
        Vector3 a=zone.origin,b=a+zone.axis*zone.reach;
        Vector3 side=Side(zone.axis)*zone.half;
        bool electric=move==Move.Cross || move==Move.Arc;
        Quad(a-side,b-side,b+side,a+side,fill);
        Stroke(a-side,a+side,.057f,rim);
        Stroke(b-side,b+side,.057f,rim);
        Stroke(a-side,b-side,.062f,rim,.18f+burst);
        Stroke(a+side,b+side,.062f,rim,.18f+burst);
        Vector3 seam=Vector3.Lerp(a,b,charge);
        Stroke(seam-side,seam+side,.075f,rim,.22f);
        if(electric)
        {
            Spark(a,1.8f,.17f,rim);
            Spark(b,1.8f,.17f,rim);
        }
        int n=Clamp(CeilToInt(zone.reach/.72f),6,36);
        var last=a;
        for(int i=1;i<=n;i++)
        {
            float t=(float)i/n;
            Vector3 p=Vector3.Lerp(a,b,t);
            if(electric)
            {
                if(i%2!=0) Stroke(p-zone.axis*(zone.reach/n),p,.068f,rim);
                float phase=Time.time*27+13.8f*i;
                p+=side*(.21f*Sin(phase))+Vector3.up*((.6f+.22f*Cos(phase*.47f))*(charge+burst));
                Stroke(last,p,.034f,new Color(.42f,.74f,1f)*(.23f+charge+burst),.08f);
            }
            else
            {
                Vector3 wing=side*.37f;
                if(i%2==0)
                {
                    Stroke(p-wing-zone.axis*.36f,p,.055f,rim*(t<=charge?1:.4f));
                    Stroke(p+wing-zone.axis*.36f,p,.055f,rim*(t<=charge?1:.4f));
                }
                if(burst>0) Spark(p,.8f+1.5f*burst,.125f,rim);
            }
            last=p;
        }
    }

    void DrawZone(Zone zone,Color rim,Color fill,float burst)
    {
        if(zone.shape==Shape.Diamond){ DrawDiamond(zone,rim,fill,burst);return; }
        if(zone.shape==Shape.Annulus){ DrawAnnulus(zone,rim,fill,burst);return; }
        if(zone.shape==Shape.Lane){ DrawLane(zone,rim,fill,burst);return; }
        bool fan=zone.shape==Shape.Fan;
        bool flood=zone.shape==Shape.Flood;
        int n=fan ? 22 : flood ? 60 : segments;
        Vector3 center=zone.origin;
        Vector3 baseRay=fan?zone.axis:Vector3.forward;
        float angle=fan?zone.half:180;
        Vector3 prev=default,prevBand=default;
        for(int j=0;j<=n;j++)
        {
            Vector3 ray=Rotate(baseRay,angle*(2f*j/n-1));
            Vector3 b=center+ray*zone.reach;
            Vector3 band=center+ray*zone.reach*charge;
            if(flood)
            {
                // Analytic intersection of a ray starting at the dry platform
                // with the outer arena. The safe hole is cut into the mesh.
                float d=Vector3.Dot(ray,zone.axis);
                b=safeIsland+ray*(Sqrt(d*d+zone.reach*zone.reach-zone.axis.sqrMagnitude)-d);
                band=safeIsland+ray*zone.half;
            }
            if (fan && (j==0 || j==n)) Stroke(center,b,.09f,rim,.26f+burst);
            if (j>0)
            {
                Quad(flood?prevBand:center,prev,b,flood?band:center,fill);
                Stroke(prev,b,.069f,rim,.14f+burst*.58f);
                if(flood)
                {
                    var safe=new Color(.01f,.98f,.54f);
                    Stroke(prevBand,band,.15f,safe,.9f);
                    var left=Vector3.Lerp(prev,prevBand,charge);
                    var right=Vector3.Lerp(b,band,charge);
                    Stroke(left,right,.105f,rim*.68f);
                    if(j%6==0) Spark(band,1.52f,.13f,safe);
                }
                else Stroke(prevBand,band,.052f,rim*.88f);
                if(j%4==0) Spark(b,.42f+.39f*charge+burst*1.56f,.063f,rim);
            }
            prev=b;
            prevBand=band;
        }
        if(move==Move.Seeds || move==Move.Roots || move==Move.Heart)
        {
            // Tendrils curl inward, then open into a short upright bloom.
            Vector3 last=center;
            for(int i=0;i<14;i++)
            {
                var tip=center+Rotate(axis,i*31+charge*112)*(.062f*i*(1-.67f*charge));
                tip.y+=i*(.061f*charge+.126f*burst);
                Stroke(last,tip,.091f,rim,.12f);
                last=tip;
            }
            Spark(last,.39f+burst,.18f,rim);
        }
        if(move==Move.Piston)
        {
            for(int i=0;i<3;i++)
            {
                Vector3 p=center+Rotate(axis,i*120)*.94f;
                Spark(p,beats>i ? .98f : .21f,.14f,rim*(beats>i?1.52f:.34f));
            }
        }
        if(move==Move.Induction)
        {
            float pulse=1-Clamp01((charge-(charge>=.34f?.34f:0))/.24f);
            for(int i=0;i<3;i++)
            {
                var p=center+Rotate(axis,120*i)*1.48f;
                Spark(p,.28f+1.6f*pulse,.12f,rim*(.57f+pulse));
            }
        }
    }

    void DrawApproach()
    {
        Vector3 begin=Floor(source);
        var side=Side(axis);
        if(move==Move.Dive)
        {
            Vector3 middle=begin+axis*wakeLength*.5f;
            Vector3 span=side*Lerp(2.95f,.48f,charge);
            Color shade=new(.03f,.025f,.12f,.58f);
            for(int i=-1;i<=1;i+=2)
            {
                Vector3 wing=middle+span*i;
                Quad(middle+axis*1.33f,wing,wing-axis*.15f,middle-axis*.94f,shade);
                Stroke(wing,middle+axis*1.33f,.068f,new Color(.46f,.58f,1f));
            }
            return;
        }
        var foam=new Color(.17f,.9f,1);
        for(int i=0;i<4;i++)
        {
            float t=Repeat(charge*1.4f+i*.25f,1);
            Vector3 tip=begin+axis*(.98f-.72f*t);
            for(int s=-1;s<=1;s+=2)
            {
                Vector3 end=tip-axis*(1.9f+.96f*t)+side*((1.03f+t)*s);
                Stroke(tip,end,.045f,foam*(1-t),.13f);
                Spark(end,.37f,.046f,foam*(1-t));
            }
        }
    }

    void LateUpdate()
    {
        if (!batch) return;
        bool residue=residueUntil>Time.time;
        if(!owner || !owner.isActiveAndEnabled || (!committed && Time.time>=flashEnd && !residue))
        {
            if(batch.enabled) batch.enabled=false;
            return;
        }
        if(Time.timeScale<=0 && batch.enabled) return;
        cursor=0;
        float burst=committed?0:Clamp01((flashEnd-Time.time)/.31f);
        if(residue && Time.timeScale>0) ResidueTick();
        if(residue && burst<.48f)burst=.48f*Clamp01((residueUntil-Time.time)*3);
        float fade=committed?1:burst;
        float pulse=.5f+.5f*Sin(Time.time*11+charge*4);
        Color hue=move switch {
            Move.Arc or Move.Cross or Move.Crown => new Color(1,.12f,.29f),
            Move.Seeds or Move.Heart or Move.Roots => new Color(1,.218f,.026f),
            Move.Fracture => new Color(.93f,.054f,.31f),
            Move.Forge => new Color(1,.047f,.021f),
            Move.Salvage => new Color(1,.22f,.026f),
            Move.Spores => new Color(1,.035f,.46f),
            Move.Verdict => new Color(1,.034f,.073f),
            _ => new Color(1,.074f,.014f)
        };
        Color rim=hue*((.76f+.48f*charge+.19f*pulse+burst)*fade);
        Color fill=hue*((.094f+.121f*charge+.038f*pulse+.65f*burst)*fade);
        if(move==Move.Sluice) fill*=.58f;
        if(move==Move.Wake || move==Move.Dive)
        {
            DrawApproach();
            ProjectMark(0,source);
        }
        for(int i=0;i<count;i++)
        {
            int first=cursor;
            DrawZone(zones[i],rim,fill,burst);
            ProjectMark(first,zones[i].origin);
        }
        if(move>=Move.ChargeTrack) DrawOuter(fade,burst);
        if(HasGraft) DrawSprouts(fade);
        if(move==Move.Heart || move==Move.Induction)
        {
            var start=move==Move.Heart ? zones[0].origin : source;
            var end=move==Move.Heart ? source+Vector3.up*1.5f : zones[0].origin;
            float travel=move==Move.Induction ? Repeat(charge*2.9f,1) : charge;
            var tip=Vector3.Lerp(start,end,travel);
            Stroke(start,end,.045f,rim*.66f,.13f);
            Spark(tip,1.1f,.2f,rim*1.6f);
        }
        batch.enabled=cursor>0;
        mesh.SetVertices(vertices,0,vertices.Length,MeshUpdateFlags.DontRecalculateBounds);
        mesh.SetColors(colors);
        mesh.SetIndices(indices,0,cursor/4*6,MeshTopology.Triangles,0,false);
        mesh.bounds=new Bounds(source,new Vector3(136,12,136));
    }

    void OnDisable()
    {
        if(batch) batch.enabled=false;
    }

    void OnDestroy()
    {
        if (batch) Destroy(batch.gameObject);
        if (material) Destroy(material);
        if (mesh) Destroy(mesh);
    }
}
}
