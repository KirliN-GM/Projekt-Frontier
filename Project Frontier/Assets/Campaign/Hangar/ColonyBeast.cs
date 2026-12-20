namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// Only enemies close to the scout need a live skeleton. The same geometry,
// baked in an idle pose, stays in place at distant ambush posts.
[DisallowMultipleComponent]
public sealed partial class ColonyBeast : MonoBehaviour
{
    static readonly Mesh[] bodies=new Mesh[40], resting=new Mesh[40];
    static readonly int Pulse=Shader.PropertyToID("_BeastPulse");
    static readonly int Cycle=Shader.PropertyToID("_ColonyCycle");
    static Material shell,shade;
    static int users;
    bool registered;
    Transform rig;
    Transform[] joint;
    SkinnedMeshRenderer skin;
    MeshRenderer distant;
    MaterialPropertyBlock block;
    EnemyMovement motor;
    EnemyAttack attack;
    EnemyHealth hp;
    int map, kind, slot, anatomy;
    float previousHP,clock,step,stride,flash,turn,age,fall,wind,hit,charge,after,opening,rage,spin,dash;
    float nextFlicker;
    Vector3 previous,walk;
    Quaternion facing;
    bool major => kind>=3;
    int BoneCount => kind switch
    {
        0 => anatomy==4?9:anatomy==3?14:18,
        1 => 16,
        2 => anatomy==3?5:anatomy==4?13:17,
        4 when map!=4 => 32,
        _ => 26
    };
    static Vector3 P(float x,float y,float z)=>new Vector3(x,y,z);
    static Quaternion R(float x,float y=0,float z=0)=>Quaternion.Euler(x,y,z);
    static float Rise(float a,float b,float t)=>SmoothStep(0,1,InverseLerp(a,b,t));

    public Vector3 EyeWorld => joint==null ? transform.position :
        joint[1].TransformPoint(Vector3.forward*(major?.27f:kind==2?.18f:.34f));
    internal Vector3 ClawTip(int side)
    {
        if(joint==null)return transform.position;
        if(map==5 && kind==0)return joint[side==0?4:10].TransformPoint(Vector3.forward);
        if(kind==1)return joint[10].TransformPoint(anatomy==3?P(.46f,.082f,1.053f):
            anatomy==4?P(0,-.12f,.982f):P(.117f,.24f,.848f));
        return joint[2].TransformPoint(P(side==0?-.13f:.13f,.181f,.578f));
    }

    public void Build(int map,int kind)
    {
        if(rig)return;
        this.map=map; this.kind=kind;
        anatomy=Anatomy(map,kind);
        slot=(map-3)*5+kind;
        hp=GetComponent<EnemyHealth>();
        motor=GetComponent<EnemyMovement>();
        attack=GetComponent<EnemyAttack>();
        // Allow the pose bake to finish even on prefabs with a short death delay.
        hp.deathDelay=Max(2f,hp.deathDelay);
        if(!shell)
        {
            var surface=Resources.Load<Shader>("ColonyBeast");
            var contact=Resources.Load<Shader>("DuneBeastShadow");
            if(!surface || !contact || !surface.isSupported || !contact.isSupported)
            {
                Debug.LogError("Missing or unsupported colony creature shader");
                enabled=false;
                return;
            }
            shell=new Material(surface){name="Colony | bioalloys"};
            shell.SetVector(Cycle,new Vector4(0,0,map,0));
            shade=new Material(contact){name="Colony | contact"};
        }
        users++;
        registered=true;
        if(!bodies[slot])bodies[slot]=new DuneBeastModel().CreateColony(map,kind,BoneCount);
        rig=new GameObject(bodies[slot].name).transform;
        rig.SetParent(transform,false);
        rig.gameObject.layer=gameObject.layer;
        if(TryGetComponent(out MeshRenderer capsule))capsule.enabled=false;
        previous=transform.position;
        previousHP=hp.CurrentHealth;
        facing=transform.rotation;
        clock=Repeat(previous.z*.429f+previous.x*.958f,6f);
        if(!resting[slot])
        {
            Articulate();
            resting[slot]=new Mesh{name=rig.name+" | waiting"};
            skin.BakeMesh(resting[slot]);
            resting[slot].UploadMeshData(true);
        }
        var statue=new GameObject("Sentry",typeof(MeshFilter),typeof(MeshRenderer));
        statue.transform.SetParent(rig,false);
        statue.layer=gameObject.layer;
        statue.GetComponent<MeshFilter>().sharedMesh=resting[slot];
        distant=statue.GetComponent<MeshRenderer>();
        Finish(distant,shell);
        ShowRig(!motor.target || (motor.target.position-previous).sqrMagnitude<46*46);
    }

    static void Finish(Renderer r,Material m)
    {
        r.sharedMaterial=m;
        r.shadowCastingMode=ShadowCastingMode.Off;
        r.receiveShadows=false;
        r.lightProbeUsage=LightProbeUsage.Off;
        r.reflectionProbeUsage=ReflectionProbeUsage.Off;
        r.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
    }

    void Articulate()
    {
        block=new MaterialPropertyBlock();
        joint=new Transform[BoneCount];
        for(int i=0;i<joint.Length;i++)
        {
            joint[i]=new GameObject("Pivot "+i).transform;
            joint[i].SetParent(rig,false);
        }
        skin=rig.gameObject.AddComponent<SkinnedMeshRenderer>();
        skin.rootBone=rig;
        skin.bones=joint;
        skin.sharedMesh=bodies[slot];
        skin.quality=SkinQuality.Bone1;
        skin.localBounds=new Bounds(Vector3.up*(major?1:0),Vector3.one*(major?16:7));
        Finish(skin,shell);
        Footprint();
        Animate(0);
    }

    void ShowRig(bool live)
    {
        if(live && !skin)Articulate();
        if(skin)skin.enabled=contact.enabled=live;
        distant.enabled=!live;
    }

    void OnDestroy()
    {
        if(imprint)Destroy(imprint);
        if(!registered || --users!=0)return;
        if(shell)Destroy(shell);
        if(shade)Destroy(shade);
        shell=shade=null;
        for(int i=0;i<bodies.Length;i++)
        {
            if(bodies[i])Destroy(bodies[i]);
            if(resting[i])Destroy(resting[i]);
            bodies[i]=resting[i]=null;
        }
    }

    void LateUpdate()
    {
        if(!distant || !hp || Time.deltaTime<=0)return;
        if(motor.RestingFarAway && !hp.IsDead && hp.CurrentHealth==previousHP)
        {
            if(!distant.enabled && (motor.target.position-transform.position).sqrMagnitude>46*46) ShowRig(false);
            return;
        }
        if(distant.enabled)ShowRig(true);
        Animate(Time.deltaTime);
    }

    void Bone(int n,Vector3 p,Quaternion q)=>joint[n].SetLocalPositionAndRotation(p,q);
    void Link(int n,Vector3 a,Vector3 b)
    {
        var axis=b-a;
        float len=Max(.001f,axis.magnitude);
        var d=axis/len;
        if(d.sqrMagnitude<.01f)d=Vector3.up;
        var normal=Abs(d.y)>.92f?Vector3.forward:Vector3.up;
        Bone(n,a,Quaternion.LookRotation(d,normal));
        joint[n].localScale=P(1,1,len);
    }

    void Animate(float dt)
    {
        Vector3 p=transform.position,d=p-previous;
        d.y=0;previous=p;
        bool dead=hp.IsDead;
        // A fast stream must not turn a whole species into a single amber
        // silhouette or hide the turquoise exposed-core signal.
        if(previousHP>hp.CurrentHealth && Time.time>=nextFlicker)
        {
            nextFlicker=Time.time+.34f;
            flash=major?.62f:.8f;
        }
        previousHP=hp.CurrentHealth;
        flash=MoveTowards(flash,0,dt*6.4f);
        if(dead)age+=dt;
        fall=Rise(0,major?1.19f:.77f,age);
        float gain=dt<=0?1:1-Exp(-dt*(major?6:15));
        charge=dead?0:attack.Charge;
        after=dead?10:attack.CloseFighter?attack.MeleeAge:Time.time-attack.LastStrikeTime;
        if(!dead && motor.target)
        {
            Vector3 axis=motor.WatchDirection;
            if(attack.CloseFighter && (charge>0 || after<.29f))axis=attack.MeleeDirection;
            else if(attack.Rushing)axis=attack.RushDirection;
            else if(charge>0 || after<.19f)axis=attack.Aim-p;
            axis.y=0;
            if(axis.sqrMagnitude>.0001f)
            {
                var wanted=Quaternion.LookRotation(axis);
                turn=Lerp(turn,Clamp(DeltaAngle(facing.eulerAngles.y,wanted.eulerAngles.y)/36,-1,1),gain);
                facing=Quaternion.Slerp(facing,wanted,gain);
            }
        }
        rig.rotation=facing*R(-18*motor.Recoil,0,-12*motor.Recoil);
        float dist=d.magnitude;
        float speed=dt==0?0:Clamp01(dist/(dt*Max(.1f,motor.moveSpeed)));
        stride=Lerp(stride,speed,gain);
        if(speed>.01f)walk=Vector3.Lerp(walk,Quaternion.Inverse(facing)*d.normalized,gain);
        step=Repeat(step+dist*(major?2.36f:kind==1?4.65f:6.37f)+Abs(turn)*dt*3.1f,PI*2);
        float hpRatio=hp.CurrentHealth/Max(1,hp.maxHealth);
        if(major)rage=MoveTowards(rage,hpRatio<.334f?1:hpRatio<.667f?.5f:0,dt*1.6f);
        clock+=dt*(1+.48f*rage)*(1-fall);
        spin=Repeat(spin+dt*(65+charge*447f)*(1-fall),360);
        opening=MoveTowards(opening,!dead && attack.Exposed?1:0,dt*4.8f);
        dash=MoveTowards(dash,!dead && attack.Rushing?1:0,dt*8.6f);
        float release=Rise(major?.87f:.73f,1,charge);
        wind=Rise(0,.69f,charge)*(1-release);
        hit=Max(release,1-Rise(.067f,major?.58f:.392f,after));
        count=0;
        contact.transform.rotation=facing;
        switch(kind)
        {
            case 0: if(anatomy==4)Ray();else Predator();break;
            case 1: Sentinel();break;
            case 2: Emitter();break;
            default:
                if(map==4)StormPose();
                else
                {
                    if(map>=6)OuterApex();else Apex();
                    if(kind==4) ArticulateSilhouette();
                }
                break;
        }
        block.SetVector(Pulse,new Vector4(charge,flash,fall,rage));
        block.SetVector(Cycle,new Vector4(clock,hit,map,opening));
        skin.SetPropertyBlock(block);
        contact.SetPropertyBlock(block);
        // Keep contact shading on the deck when the limbs straddle a
        // landing. The cost on a level slab is three height samples.
        if (!major && count>0)
        {
            float z=p.z-DuneWorld.Origin;
            float floor=ColonyTraversal.Height(z);
            if(floor!=ColonyTraversal.Height(z-3) || floor!=ColonyTraversal.Height(z+3))
            {
                var matrix=contact.transform.localToWorldMatrix;
                for(int i=0;i<4*count;i++)
                {
                    float depth=z+matrix.m20*verts[i].x+matrix.m22*verts[i].z;
                    verts[i].y+=ColonyTraversal.PaintHeight(depth)-floor;
                }
            }
        }
        imprint.SetVertices(verts,0,verts.Length,MeshUpdateFlags.DontRecalculateBounds);
        imprint.SetUVs(0,uv);
        if(fall>=1)
        {
            enabled=false;
            FallenEnemy.Settle(hp,motor.Role,skin,Pulse,slot+10);
        }
    }

    // One projected mesh, no per-frame material or particle objects.
    MeshRenderer contact;
    Mesh imprint;
    Vector3[] verts;
    Vector4[] uv;
    int count;
    void Footprint()
    {
        // A six-footed predator needs body + 2 per leg + 2 tail marks.
        // The Arbiter projects both arms and ten independent orbiters.
        int slots=major?22:16;
        var go=new GameObject("Ground silhouette",typeof(MeshFilter),typeof(MeshRenderer));
        go.layer=gameObject.layer;
        go.transform.SetParent(rig,false);
        contact=go.GetComponent<MeshRenderer>();
        Finish(contact,shade);
        imprint=new Mesh{name="Colony | penumbra"};
        imprint.MarkDynamic();
        verts=new Vector3[slots*4];uv=new Vector4[slots*4];
        int[] indices=new int[slots*6];
        for(int i=0;i<slots;i++)
        {
            int k=i*6,v=i*4;
            indices[k]=indices[k+3]=v;
            indices[k+1]=v+1;
            indices[k+2]=indices[k+4]=v+2;
            indices[k+5]=v+3;
        }
        imprint.SetVertices(verts);
        imprint.SetUVs(0,uv);
        imprint.SetTriangles(indices,0,false);
        imprint.bounds=new Bounds(Vector3.down,new Vector3(major?16:7,2,major?16:7));
        go.GetComponent<MeshFilter>().sharedMesh=imprint;
    }
    void Mark(Vector3 a,Vector3 b,float radius,float strength)
    {
        // Transform the floor independently of any hit recoil in the model.
        a.y=b.y=map==3?-.913f:-.957f;
        Vector3 d=b-a;
        float len=d.magnitude;
        d=len>.001f?d*(radius/len):Vector3.forward*radius;
        var u=P(d.z,0,-d.x);
        int k=count++*4;
        verts[k]=a-d-u;verts[k+1]=a-d+u;
        verts[k+2]=b+d+u;verts[k+3]=b+d-u;
        float t=len/(2*radius);
        uv[k]=new Vector4(-1,-1-t,t,strength);uv[k+1]=new Vector4(1,-1-t,t,strength);
        uv[k+2]=new Vector4(1,1+t,t,strength);uv[k+3]=new Vector4(-1,1+t,t,strength);
    }

    // Diagonal support pairs. On the swing half, toes clear the surface.
    void Crawl(int first,int pairs,Vector3 body,Quaternion q,float reach,float spread,float sway,float raise)
    {
        for(int side=0;side<2;side++)
        for(int j=0;j<pairs;j++)
        {
            int s=side*2-1;
            int n=first+(side*pairs+j)*2;
            float a=step+(side+j)*PI;
            float row=1-2f*j/(pairs-1);
            float motion=stride*sway*(1-fall);
            float lift=Max(0,Sin(a))*motion;
            var hip=body+q*P(reach*.286f*s,major?-.43f:-.047f,row*.372f*spread);
            var toe=P(s*(reach*(1-.093f*Abs(row)+.084f*fall)), -1+raise+(major?.531f:.224f)*lift,
                row*spread-.137f)-walk*(Cos(a)*motion*(major?.731f:.249f));
            var knee=Vector3.Lerp(hip,toe,.51f)+P(s*reach*.242f,reach*(.521f+.18f*lift-.47f*fall),row*spread*.179f);
            if(map==5 && kind==0 && j==0)
            {
                knee=body+q*P(s*(.471f+.17f*wind),.33f+.461f*wind-.451f*fall,.369f+.227f*hit);
                toe=knee+q*P(s*(.26f-.494f*hit),.13f-.326f*hit+.101f*Sin(clock*4.8f+s),.43f+.266f*hit);
            }
            Link(n,hip,knee);Link(n+1,knee,toe);
            Mark(hip,toe,reach*.152f,.356f);
            Mark(toe,toe,reach*.213f,Clamp01(.72f-.62f*lift-raise));
        }
    }

    void Predator()
    {
        bool reef=anatomy==3;
        float air=attack.CloseFighter?hit:dash, open=Max(wind*.88f,air*.29f);
        float idle=(1-Max(wind,air))*(1-fall);
        float breath=Sin(clock*4.4f);
        // Fins remain visible above the water as the creature stalks its prey.
        float low=map==3 && NereidaWorld.IsWet(transform.position) ?
            (1-Rise(0,.66f,charge))*(1-air)*(.225f-.075f*stride)*(1-fall):0;
        float landing=reef?Sin(PI*Clamp01((after-.26f)/.23f)):Sin(PI*Clamp01(after/.25f));
        var body=P(.052f*Sin(step)*stride-.051f*wind,
            -.314f+.029f*breath*idle+.064f*stride*Abs(Sin(step))-.196f*wind+.196f*air-.387f*fall-low-.088f*landing,
            -.128f-.189f*wind+(attack.CloseFighter?.669f:.193f)*air-.042f*flash);
        var q=R(-4*breath-11*wind+10*landing,2*breath*idle+9*wind,-turn*11+59*fall-9*air);
        if(map==5)body.y+=.21f*(1-fall);
        Bone(0,body,q);
        var head=body+q*P(0,(map==5?.335f:.073f)+.112f*wind,.326f+.195f*hit);
        var look=q*R(4-13*wind+12*hit-4*breath*idle,-9*wind,-5*breath*idle);
        Bone(1,head,look);
        Bone(2,head+look*P(0,-.074f,.047f),look*R(9+51*open-13*hit+5*breath*idle));
        Mark(body,head+look*Vector3.forward*.43f,.753f,.561f);
        int pairs=reef?2:3;
        Crawl(3,pairs,body,q,map==6?.617f:.826f,.583f,idle,air*.21f);
        int tail=3+pairs*4;
        var stem=body+q*P(0,-.002f,-.46f);
        for(int i=0;i<2;i++)
        {
            float wave=Sin(clock*4.21f-.711f*i);
            var curl=q*R(-12+wave*8+9*wind+7*air,17*wave+turn*14,0);
            Bone(tail+i,stem,curl);
            var end=stem-curl*Vector3.forward*.43f;
            Mark(stem,end,.237f,.363f);
            stem=end;
        }
        Bone(tail+2,body+q*P(0,.249f,.041f),q*R(-9+8*breath-11*air,0,6*breath));
        joint[tail+2].localScale=P(1,.714f+wind*.582f+breath*.056f,1);
    }

    void Ray()
    {
        bool drone=map==8, shard=map==10;
        float flap=Sin(clock*4.72f+step*.18f);
        if(drone || shard)flap*=.21f;
        float swing=.069f*Sin(clock*3.1f);
        var body=P(swing,.153f+flap*.091f+.34f*wind-.467f*dash-.943f*fall,-.089f*wind+.151f*hit);
        var q=R(-3.7f*flap-16*wind+21*hit,-9*turn,-22*turn+18*wind+5*flap+36*fall);
        if(map==4)
        {
            body.y+=(.24f+.47f*wind)*(1-fall)*(1-dash);
            q*=R(23*dash);
        }
        Bone(0,body,q);
        Bone(1,body+q*P(0,.018f,.466f),q*R(4*flap-8*wind));
        Mark(body,body+Vector3.forward*.43f,.726f,.434f+.206f*dash);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            var start=body+q*P(.169f*s,0,0);
            var wing=q*R(2*flap,12*wind*s,s*(flap*19+34*wind-5*dash-22*fall));
            if(drone)wing=q*R(0,0,s*(7+5*flap));
            if(shard)wing=q*R(0,0,s*(37-58*wind-34*dash));
            var hinge=start+wing*P(.667f*s,0,drone?0:-.033f);
            var tip=wing*R(-7*flap,s*(8+9*wind),s*(17*Sin(clock*4.72f+step*.18f-.83f)+17*wind-8*dash));
            if(drone)tip=wing*R(0,s*clock*947);
            if(shard)tip=wing*R(-12+8*flap,-12*s*wind,35*s*wind);
            Bone(2+side*2,start,wing);
            Bone(3+side*2,hinge,tip);
            Mark(start,hinge,.492f,.41f);
            Mark(hinge,hinge+tip*P(s*.752f,0,-.165f),.31f,.42f+.18f*dash);
        }
        var back=body+q*P(0,0,-.519f);
        for(int i=0;i<3;i++)
        {
            var curl=q*R(-14+12*Sin(clock*4.76f-i*.61f),22*Sin(clock*3.15f-.74f*i)+12*turn);
            if(drone)
            {
                back=body+q*(i==2?P(0,.146f,-.21f):P((2*i-1)*.19f,-.15f,.14f));
                curl=q*R(i==2?0:8-38*dash,(2*i-1)*13*wind);
            }
            Bone(6+i,back,curl);
            var end=back-curl*Vector3.forward*.337f;
            Mark(back,end,.151f,.39f);
            back=end;
        }
    }

    void Sentinel()
    {
        float pulse=Sin(clock*(map==7?2.36f:map==8?5.3f:3.6f));
        float strideWeight=stride*(1-Max(wind,hit))*(1-fall);
        float swing=Sin(step)*strideWeight;
        float pass=Rise(0,.116f,after)*(1-Rise(.139f,.462f,after));
        float strike=hit+.19f*pass;
        var body=P(.058f*swing+.136f*wind-.139f*strike,
            .539f+.071f*Abs(swing)+.018f*pulse-.16f*wind-.11f*hit-.197f*opening-1.228f*fall,
            -.177f*wind+.386f*hit-.044f*flash);
        var q=R(5-8*wind+16*strike+39*fall,-41*wind+28*strike+14*pass-8*swing,
            -3*swing-7*turn+13*wind-7*strike-52*fall);
        if(map==6)q*=R(12+4*stride,-16*wind);
        if(map==7)
        {
            q*=R(-22*wind+19*hit,21*wind,-7*strideWeight);
            body.y-=.151f*(1-fall);
        }
        if(map==9)body.y-=.17f*(1+.58f*pulse)*(1-fall);
        if(map==10)body.y+=(.148f+.095f*pulse+.21f*wind)*(1-fall);
        Bone(0,body,q);
        Bone(1,body+q*P(0,.32f,.048f),q*R(-4+pulse*3-5*hit,32*wind-24*hit,4*turn-8*wind));
        Mark(body,body-Vector3.forward*.239f,.868f,.572f);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            float a=step+side*PI;
            float lift=Max(0,Sin(a))*strideWeight;
            var hip=body+q*P(.19f*s,-.389f,-.045f);
            var foot=P((.251f+.108f*wind+.156f*fall)*s,
                -.896f+.216f*lift,-.041f+s*(.108f+.27f*wind-.178f*hit)-.361f*fall)
                -walk*(Cos(a)*strideWeight*.394f);
            if(map==7)foot.x+=s*.115f;
            if(map==10)foot+=P(s*.028f,.318f,-.323f)*(1-fall);
            var axis=foot-hip;
            // Keep the knee flexion forward as the scout draws the attacker sideways.
            var bend=Vector3.ProjectOnPlane(P(.143f*s,0,1),axis).normalized;
            var knee=Vector3.Lerp(hip,foot,.485f)+bend*Sqrt(Max(.0041f,.342f-.25f*axis.sqrMagnitude));
            int n=2+side*3;
            Link(n,hip,knee);Link(n+1,knee,foot);
            Bone(n+2,foot,R(11*lift,14*s,s*74*fall));
            Mark(foot,foot+Vector3.forward*.24f,.226f,.76f-.61f*lift);
            Mark(hip,foot,.189f,.389f);

            var shoulder=body+q*P(.391f*s,.115f,0);
            // The dominant arm coils outwards before the shoulder turns into
            // the swing. The offhand draws back to balance the follow-through.
            var upper=side==0?
                q*R(48-69*wind-32*strike-11*swing,-9-16*wind+8*hit,11+14*wind):
                q*R(42-23*wind+13*hit+9*swing,14+14*hit,-17-12*wind);
            var elbow=shoulder+upper*P(s*.182f,-.145f,.361f);
            var fore=side==0?R(31-72*wind-15*hit+12*pass,
                -23-67*wind+19*hit+39*pass,-12+26*wind):
                q*R(-18-22*wind+15*hit,-22+31*hit,9);
            if(map==7 && side==0)fore=R(29-102*wind-17*hit,-9-11*wind,19*wind);
            if(fall>0)fore=Quaternion.Slerp(fore,R(8,s*69,s*81),fall);
            var wrist=elbow+fore*Vector3.forward*.472f;
            int arm=8+side*3;
            Bone(arm,shoulder,upper);
            Bone(arm+1,elbow,fore);
            var tool=side==0?R(39-79*wind-26*hit+9*pass,
                -24-57*wind+hit*(anatomy==3?15:35)+pass*attack.MeleeHalfAngle,
                22-24*wind+7*hit):fore*R(-11,-15,11);
            if(map==7 && side==0)tool=R(36-112*wind-19*hit,-11-13*wind,-6+11*hit);
            if(fall>0)tool=Quaternion.Slerp(tool,R(2,102*s,-68),fall);
            Bone(arm+2,wrist,tool);
            if(side==0)
            {
                float extent=anatomy==4?1.31f:anatomy==3?1.47f:1.75f;
                if(map>=6)extent+=attack.MeleeReach-(anatomy==4?2.45f:anatomy==3?2.78f:2.84f);
                joint[10].localScale=P(1,1,Lerp(.69f,extent,Max(wind*.85f,hit)));
            }
            Mark(shoulder,wrist,.196f,.315f);
            var vane=q*R(12+4*pulse-6*hit,s*(32+24*wind+(side==0?38*strike:0)),
                s*(13+5*pulse+12*wind-12*hit-36*fall));
            Bone(14+side,body+q*P(s*.213f,.184f,-.257f),vane);
        }
    }

    void Emitter()
    {
        bool bloom=anatomy==5,fly=anatomy==3;
        float pulse=Sin(clock*4.3f);
        float flutter=fly?.145f*pulse:.057f*Abs(Sin(step))*stride;
        var body=P(.067f*Sin(step)*stride,.143f+flutter-.115f*wind+.068f*hit-.738f*fall,
            .083f*wind-.168f*hit-.061f*flash);
        var q=R(5*pulse-9*wind+12*hit,3*pulse-turn*9,-16*turn+5*stride*Sin(step)+75*fall);
        if(map==7)q*=R(-22*wind+35*hit);
        if(map==8)body.y+=.365f*wind;
        if(map==9)body.y+=.168f*pulse*(1-fall);
        Bone(0,body,q);
        Bone(1,body+q*P(0,.023f,.336f+.056f*wind),q*R(0,0,spin));
        Mark(body,body+Vector3.forward*.113f,.97f,fly?.387f:.566f);
        int petals=bloom?7:3;
        float flick=Sin(PI*4*charge);
        for(int i=0;i<petals;i++)
        {
            var angle=q*R(0,0,i*(360f/petals)+(map==6 || map==10?spin:3*pulse));
            var petal=body+angle*P(0,.369f+.112f*wind+.021f*flick,.158f-.083f*wind);
            Bone(i+2,petal,angle*R(22-47*wind+15*hit+6*Sin(clock*3.1f+i*2.15f)));
        }
        if(!fly)Crawl(2+petals,2,body,q,.935f,.627f,1-.94f*wind,0);
    }

    void Apex()
    {
        bool press=kind==3;
        float breathe=Sin(clock*2.64f);
        float beat=press?Abs(Sin(PI*3*Min(charge/.83f,1)))*wind:0;
        float crouch=press?.273f:0;
        float slam=Sin(PI*Clamp01(after/.257f));
        var body=P(.095f*Sin(step)*stride,1.406f+.097f*breathe+.116f*Abs(Sin(step))*stride
            -crouch-.233f*wind-.471f*hit-.209f*slam-.13f*beat-.303f*opening-1.779f*fall,
            -.252f*wind+.448f*hit-.131f*flash);
        var q=R(-3*breathe-11*wind+14*hit+12*opening+37*fall,
            -6*turn+6*Sin(step)*stride,4*Sin(step)*stride-9*turn+23*fall);
        Bone(0,body,q);
        Mark(body,body-Vector3.forward*.932f,2.638f,.7f);
        // Petals separate, revealing the luminous heart throughout vulnerability.
        var core=body+q*P(0,-.215f,(press?.922f:1.254f)+.804f*opening);
        Bone(1,core,q*R(0,0,spin));
        Crawl(4,2,body,q,press?1.911f:2.689f,press?1.36f:1.916f,
            1-wind,0);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            var petal=body+q*P(s*(.446f+.674f*opening+.065f*wind),-.186f,press?1.072f:1.365f);
            Bone(side+2,petal,q*R(0,s*47*opening,-s*18*opening));
            var shoulder=body+q*P(s*1.061f,.245f,.157f);
            var elbow=body+q*P(s*(1.911f+.27f*wind),.385f+.628f*wind-.928f*hit+.167f*breathe*s-.36f*opening,
                .936f+.391f*hit);
            var hand=P(s*(1.938f+.262f*wind+.151f*opening),-.187f+.119f*breathe*s+2.271f*wind
                +.344f*beat-.786f*hit-.546f*fall,
                1.93f-.613f*wind+1.02f*hit-.466f*opening-.748f*fall);
            Link(12+side*2,shoulder,elbow);
            Link(13+side*2,elbow,hand);
            Mark(shoulder,hand,.644f,.51f);
            for(int i=0;i<5;i++)
            {
                float ripple=Sin(clock*2.2f-i*.63f+s*.43f);
                var stalk=body+q*P(s*(.184f+.141f*i),.957f-.101f*i,-.69f+.092f*i);
                var pose=q*R(-17+8*ripple-11*wind-23*fall,9*s,-s*(4+17*i+5*wind+3*ripple+11*opening));
                if(press)
                {
                    stalk=body+q*P(s*(.921f+.029f*i),.142f+i*.064f,-.964f+.225f*i);
                    pose=q*R(-21+13*beat,s*9,-s*(14+7*i+27*opening));
                }
                Bone(16+side*5+i,stalk,pose);
            }
        }
    }
}
}
