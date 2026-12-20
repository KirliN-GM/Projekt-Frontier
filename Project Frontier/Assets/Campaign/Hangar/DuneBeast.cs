namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.Rendering;
using static UnityEngine.Mathf;

// One rigid skin per species. The attack and movement controllers remain authoritative.
// Link geometry occupies z=0..1 in bone space, allowing the toe to land exactly on sand.
[DisallowMultipleComponent]
public sealed class DuneBeast : MonoBehaviour
{
    static readonly Mesh[] forms = new Mesh[5];
    static readonly int Pulse = Shader.PropertyToID("_BeastPulse");
    static readonly int Cycle = Shader.PropertyToID("_BeastCycle");
    static Material shell, shadow;
    static int users;
    Transform rig;
    Transform[] joints;
    SkinnedMeshRenderer skin;
    MeshRenderer capsule;
    MaterialPropertyBlock block;
    EnemyMovement motor;
    EnemyHealth hp;
    EnemyAttack attack;
    EnemyRole species;
    Vector3 previous, travel;
    Quaternion facing;
    float previousHP, age, flash, stage, clock, stride, gait, load, blow, fold, sway;
    int index;
    float rotor, throat, nextFlicker;
    static readonly float[] sting = {-74,-53,-31,-7,0,9,29};
    static readonly float[] curl = {-144,-111,-76,-42,-14,18,53};

    static Vector3 P(float x,float y,float z) => new Vector3(x,y,z);
    static Quaternion R(float x,float y,float z) => Quaternion.Euler(x,y,z);

    public Vector3 EyeWorld => index==1 && rig ? joints[1].TransformPoint(Vector3.forward*.314f) : transform.position;

    public bool Organic => index==4;
    internal Vector3 ClawTip(int side) => joints[12+side*2].TransformPoint(P(side==0?.215f:-.215f,-.089f,.715f));

    public void Build(EnemyRole role, bool organic=false)
    {
        if (rig) return;
        species = role;
        index = role == EnemyRole.Skitter ? (organic ? 4 : 0) : role == EnemyRole.Seeker ? 1 : role == EnemyRole.Borer ? 2 : 3;
        hp = GetComponent<EnemyHealth>();
        motor = GetComponent<EnemyMovement>();
        attack = GetComponent<EnemyAttack>();
        capsule = GetComponent<MeshRenderer>();
        if (!shell || !shadow)
        {
            var surface = Resources.Load<Shader>("DuneBeast");
            var cast = Resources.Load<Shader>("DuneBeastShadow");
            if (!surface || !surface.isSupported || !cast || !cast.isSupported)
            {
                Debug.LogError("Missing or unsupported desert creature shader");
                enabled=false;
                return;
            }
            shell = new Material(surface) { name="Cinder / armour" };
            shadow = new Material(cast) { name="Cinder / projected silhouette" };
        }
        int count = Organic ? 19 : index==0 ? 23 : index==1 ? 7 : index==2 ? 18 : 30;
        if (!forms[index]) forms[index] = new DuneBeastModel().Create(index,count);
        rig = new GameObject(forms[index].name).transform;
        rig.SetParent(transform,false);
        rig.gameObject.layer = gameObject.layer;
        joints = new Transform[count];
        for (int i=0;i<count;i++)
        {
            joints[i]=new GameObject("Pivot "+i).transform;
            joints[i].SetParent(rig,false);
        }
        skin = rig.gameObject.AddComponent<SkinnedMeshRenderer>();
        skin.rootBone = rig;
        skin.bones = joints;
        skin.sharedMesh = forms[index];
        skin.sharedMaterial = shell;
        CreateFootprint();
        skin.quality = SkinQuality.Bone1;
        skin.localBounds = new Bounds(Vector3.up*(index==3?1:0),Vector3.one*(index==3?16:index==2?6:5));
        skin.shadowCastingMode = ShadowCastingMode.Off;
        skin.receiveShadows = false;
        skin.lightProbeUsage = LightProbeUsage.Off;
        skin.reflectionProbeUsage = ReflectionProbeUsage.Off;
        skin.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        capsule.enabled = false;
        previous = transform.position;
        facing = transform.rotation;
        previousHP = hp.CurrentHealth;
        clock = Repeat(previous.x*1.6f+previous.z*.71f,6f);
        Bind();
        Animate(0);
    }

    void Bind()
    {
        if (block!=null || !skin) return;
        users++;
        forms[index]=skin.sharedMesh;
        shell=skin.sharedMaterial;
        if (floor) shadow=floor.sharedMaterial;
        block=new MaterialPropertyBlock();
    }
    void OnEnable() => Bind();

    void OnDestroy()
    {
        if (imprint) Destroy(imprint);
        if (rig) Destroy(rig.gameObject);
        if (capsule) capsule.enabled=true;
        if (block==null || --users!=0) return;
        for(int i=0;i<forms.Length;i++)
        {
            if (forms[i]) Destroy(forms[i]);
            forms[i]=null;
        }
        if(shell) Destroy(shell);
        if(shadow) Destroy(shadow);
        shell=shadow=null;
    }

    void LateUpdate()
    {
        if (skin && hp && Time.deltaTime>0 && (hp.IsDead || !motor.RestingFarAway)) Animate(Time.deltaTime);
    }

    void Joint(int bone,Vector3 position,Quaternion rotation) =>
        joints[bone].SetLocalPositionAndRotation(position,rotation);

    void Segment(int bone, Vector3 a,Vector3 b)
    {
        var d=b-a;
        var normal=Abs(d.normalized.y)>.985f ? Vector3.forward : Vector3.up;
        Joint(bone,a,Quaternion.LookRotation(d,normal));
        joints[bone].localScale=P(1,1,d.magnitude);
    }

    void Animate(float dt)
    {
        if(hp.CurrentHealth<previousHP && Time.time>=nextFlicker)
        {
            nextFlicker=Time.time+.34f;
            flash=index==3?.6f:.8f;
        }
        previousHP=hp.CurrentHealth;
        flash=MoveTowards(flash,0,dt*6.8f);
        if(hp.IsDead) age+=dt;
        Vector3 p=transform.position, delta=p-previous;
        previous=p;
        delta.y=0;
        float gain=1-Exp(-dt*(index==3?5:13));
        if (motor.target && !hp.IsDead)
        {
            var aim=Organic && (attack.MeleeWindup>0 || attack.MeleeAge<.28f)
                ? attack.MeleeDirection : motor.WatchDirection;
            // Commit to the marked direction even if the scout dodges past us.
            if (attack.Rushing) aim=attack.RushDirection;
            else if (!Organic && (attack.Charge>0 || Time.time-attack.LastStrikeTime<.14f)) aim=attack.Aim-p;
            aim.y=0;
            if(aim.sqrMagnitude>.0001f)
            {
                var wanted=Quaternion.LookRotation(aim);
                sway=Lerp(sway,Clamp(DeltaAngle(facing.eulerAngles.y,wanted.eulerAngles.y)/36,-1,1),gain);
                facing=dt>0?Quaternion.Slerp(facing,wanted,gain):wanted;
            }
        }
        rig.rotation=motor.Recoil>0 ? facing*Quaternion.Euler(-24*motor.Recoil,0,-10*motor.Recoil) : facing;
        float distance=delta.magnitude;
        float speed = dt>0?Clamp01(distance/(Max(.1f,motor.moveSpeed)*dt)):0;
        stride=Lerp(stride,speed,gain);
        if (speed>.01f) travel=Vector3.Lerp(travel,Quaternion.Inverse(facing)*delta.normalized,gain);
        gait+=distance*(index==3?2.36f:index==2?4.8f:8.1f)+Abs(sway)*dt*3.1f;
        float ratio=hp.CurrentHealth/Max(1,hp.maxHealth);
        if(index==3) stage=MoveTowards(stage,ratio<=1f/3?1:ratio<=2f/3?.5f:0,dt*1.4f);
        fold=SmoothStep(0,1,age/(index==3?1.08f:.79f));
        clock+=dt*(1+.5f*stage)*(1-fold);
        float tell=hp.IsDead?0:attack.Charge;
        float after=hp.IsDead?10:Time.time-attack.LastStrikeTime;
        // Accelerate the return instead of rewinding the motor at the release frame.
        rotor=Repeat(rotor+dt*(106f+542f*tell)*(1-fold),360f);
        if (Organic && attack.CloseFighter)
        {
            tell=hp.IsDead ? 0 : attack.MeleeWindup;
            after=hp.IsDead ? 10 : attack.MeleeAge;
            float extend=SmoothStep(0,1,InverseLerp(.73f,1,tell));
            float settle=1-SmoothStep(0,1,InverseLerp(.045f,.385f,after));
            load=SmoothStep(0,1,tell/.65f)*(1-extend);
            blow=Max(extend,settle);
        }
        else if (index==3)
        {
            load=tell;
            blow=Clamp01(1-after*2.1f);
        }
        else
        {
            // Complete the downswing by contact. Hold the tool against
            // the sand for a moment, then release into a longer recovery.
            float windup=SmoothStep(0,1,tell/(index==2?.70f:.76f));
            float release=SmoothStep(0,1,InverseLerp(index==2?.78f:.81f,1,tell));
            float recover=SmoothStep(1,0,InverseLerp(index==2?.091f:.038f,index==2?.48f:.345f,after));
            load=windup*(1-release);
            blow=Max(release,recover);
        }
        switch(species)
        {
            case EnemyRole.Skitter:
                if(Organic) Riftmaw(); else Scorpion();
                break;
            case EnemyRole.Seeker: Probe();break;
            case EnemyRole.Borer: Miner();break;
            case EnemyRole.Titan: Queen();break;
        }
        // The Riftmaw signals with its throat, eyes and branchial slits.
        // Retain the dark shell silhouette throughout the windup.
        block.SetVector(Pulse,Organic
            ?new Vector4(.19f*tell*tell,.38f*flash*flash,fold,stage)
            :new Vector4(tell,flash,fold,stage));
        block.SetVector(Cycle,new Vector4(clock,blow,throat,0));
        skin.SetPropertyBlock(block);
        PaintFootprint();
        if (fold >= 1)
        {
            enabled = false;
            FallenEnemy.Settle(hp, species, skin, Pulse, Organic ? 1 : 0);
        }
    }

    // Single dynamic mesh per beast. Each rounded quad projects an animated
    // limb or an area of contact; no stencil or secondary skinned pass needed.
    Mesh imprint;
    MeshRenderer floor;
    Vector3[] points;
    Vector4[] weights;
    Vector3 lightOffset;
    int countQuad;
    const int Capacity=32;

    void CreateFootprint()
    {
        var item=new GameObject("Sun and foot contact",typeof(MeshFilter),typeof(MeshRenderer));
        item.transform.SetParent(rig,false);
        item.layer=gameObject.layer;
        floor=item.GetComponent<MeshRenderer>();
        floor.sharedMaterial=shadow;
        floor.shadowCastingMode=ShadowCastingMode.Off;
        floor.lightProbeUsage=LightProbeUsage.Off;
        floor.reflectionProbeUsage=ReflectionProbeUsage.Off;
        floor.receiveShadows=false;
        floor.motionVectorGenerationMode=MotionVectorGenerationMode.ForceNoMotion;
        imprint=new Mesh{name="Cinder / moving penumbra"};
        imprint.MarkDynamic();
        points=new Vector3[4*Capacity];
        weights=new Vector4[4*Capacity];
        var indices=new int[6*Capacity];
        for(int q=0;q<Capacity;q++)
        {
            int n=q*4,i=q*6;
            indices[i]=indices[i+3]=n;
            indices[i+1]=n+1;
            indices[i+2]=indices[i+4]=n+2;
            indices[i+5]=n+3;
        }
        imprint.SetVertices(points);
        imprint.SetUVs(0,weights);
        imprint.SetTriangles(indices,0,false);
        imprint.bounds=new Bounds(Vector3.down,new Vector3(index==3?18:7,4,index==3?18:7));
        item.GetComponent<MeshFilter>().sharedMesh=imprint;
    }

    Vector3 Cast(Vector3 point)
    {
        point+=lightOffset*Max(0,point.y+1);
        point.y=-.975f;
        return point;
    }

    Vector3 Pivot(int n,Vector3 relative)
        => joints[n].localPosition+joints[n].localRotation*relative;

    void Mark(Vector3 a,Vector3 b,float radius,float opacity)
    {
        a.y=b.y=-.975f;
        Vector3 d=b-a;
        float length=d.magnitude;
        d=length>.0001f?d*(radius/length):Vector3.forward*radius;
        Vector3 u=P(d.z,0,-d.x);
        int n=4*countQuad++;
        points[n]=a-d-u;
        points[n+1]=a-d+u;
        points[n+2]=b+d+u;
        points[n+3]=b+d-u;
        float t=length/(2*radius);
        weights[n]=new Vector4(-1,-1-t,t,opacity);
        weights[n+1]=new Vector4(1,-1-t,t,opacity);
        weights[n+2]=new Vector4(1,1+t,t,opacity);
        weights[n+3]=new Vector4(-1,1+t,t,opacity);
    }

    void LegsOnSand(int start,int step,int legs,float size,float contact)
    {
        for(int k=0;k<legs;k++)
        {
            int n=start+k*step;
            var hip=Cast(joints[n].localPosition);
            var knee=Cast(joints[n+1].localPosition);
            Vector3 foot=step==3?joints[n+2].localPosition:
                Pivot(n+1,Vector3.forward*joints[n+1].localScale.z);
            float onGround=Clamp01(1-Max(0,foot.y+(step==3?.894f:1))/contact);
            var tip=Cast(step==3?foot-Vector3.up*.106f:foot);
            Mark(hip,knee,size*1.35f,.48f);
            Mark(knee,tip,size,.49f);
            Mark(tip-Vector3.forward*contact*.22f,tip+Vector3.forward*contact*.4f,contact,onGround*.67f);
        }
    }

    void PaintFootprint()
    {
        if (!imprint || !floor) return;
        countQuad=0;
        lightOffset=Quaternion.Inverse(facing)*P(.56f/.82f,0,-.4f/.82f);
        var p=joints[0].localPosition;
        var centre=Cast(p);
        if(Organic)
        {
            Mark(p,p-Vector3.forward*.28f,.83f,.57f);
            Mark(centre,Cast(joints[16].localPosition),.43f,.66f);
            Mark(centre,Cast(Pivot(1,Vector3.forward*.37f)),.44f,.74f);
            LegsOnSand(3,2,4,.098f,.13f);
            for(int i=11;i<15;i+=2)
            {
                Mark(Cast(joints[i].localPosition),Cast(joints[i+1].localPosition),.15f,.54f);
                Mark(Cast(joints[i+1].localPosition),Cast(Pivot(i+1,Vector3.forward*.58f)),.125f,.58f);
            }
        }
        else if(index==0)
        {
            Mark(p,p-Vector3.forward*.11f,.86f,.57f);
            Mark(centre-Vector3.forward*.37f,centre+Vector3.forward*.4f,.55f,.77f);
            LegsOnSand(3,2,6,.098f,.13f);
            for (int i=1;i<=2;i++)
            {
                float s=i==1?-1:1;
                Mark(Cast(joints[i].localPosition),Cast(Pivot(i,P(.32f*s,0,.53f))),.176f,.58f);
            }
            for(int i=15;i<22;i+=2)
                Mark(Cast(joints[i].localPosition),Cast(joints[Min(i+2,22)].localPosition),.149f,.54f);
        }
        else if(index==1)
        {
            Mark(p,p,.88f,.28f);
            Mark(centre,Cast(Pivot(0,P(0,0,.235f))),.65f,.73f);
            for(int i=3;i<7;i++)
                Mark(Cast(joints[i].localPosition),Cast(Pivot(i,P(0,.394f,0))),.245f,.49f);
        }
        else if(index==2)
        {
            Mark(p,p,1.47f,.51f);
            Mark(centre-Vector3.forward*.46f,centre+Vector3.forward*.45f,.99f,.79f);
            LegsOnSand(2,3,4,.238f,.347f);
            for(int i=14;i<18;i+=2)
            {
                Mark(Cast(joints[i].localPosition),Cast(joints[i+1].localPosition),.384f,.62f);
                Mark(Cast(joints[i+1].localPosition),Cast(Pivot(i+1,Vector3.down*.84f)),.223f,.49f);
            }
        }
        else
        {
            Mark(p,p-Vector3.forward*.38f,3.83f,.65f);
            Mark(centre-Vector3.forward*1.73f,centre+Vector3.forward*1.31f,2.1f,.77f);
            LegsOnSand(4,2,6,.393f,.49f);
            for(int i=16;i<20;i+=2)
            {
                Mark(Cast(joints[i].localPosition),Cast(joints[i+1].localPosition),.697f,.61f);
                Mark(Cast(joints[i+1].localPosition),Cast(Pivot(i+1,Vector3.forward*1.57f)),.56f,.58f);
            }
            for(int i=20;i<30;i+=2)
                Mark(Cast(joints[i].localPosition),Cast(Pivot(i,P(0,2.49f-(i-20)%5*.14f,-.89f))),.383f,.52f);
        }
        // Keep the entire footprint attached on the mine inclines, including
        // contacts straddling a change in grade or the edge of a steel chute.
        if (MissionTravel.Map==2 && index!=3)
        {
            var pose=rig.localToWorldMatrix;
            float along=pose.m23-DuneWorld.Origin;
            float baseY=KhepriRoute.Floor(along);
            for(int i=0;i<4*countQuad;i++)
            {
                var vertex=points[i];
                float z=along+pose.m20*vertex.x+pose.m22*vertex.z;
                points[i].y+=KhepriRoute.Floor(z)-baseY;
                if(KhepriRoute.InChute(pose.m03+pose.m00*vertex.x+pose.m02*vertex.z,z))
                    points[i].y+=.035f;
            }
        }
        imprint.SetVertices(points,0,points.Length,MeshUpdateFlags.DontRecalculateBounds);
        imprint.SetUVs(0,weights);
        floor.SetPropertyBlock(block);
    }

    // Opposite tripod gait. The foot travels rearwards during its support phase.
    void Step(int pair,int sign,float length,out Vector3 offset,out float lift)
    {
        float a=gait+((pair&1)==0?0:PI)+(sign<0?PI:0);
        lift=Max(0,Sin(a))*stride*(1-fold);
        offset=travel*(-Cos(a)*stride*length);
    }

    void Scorpion()
    {
        float weave=Sin(clock*4.2f);
        var body=P(.039f*Sin(gait)*stride,-.37f+.024f*weave+.046f*Abs(Sin(gait))*stride-.185f*load+.129f*blow-.41f*fold,
            -.18f*load+.242f*blow-.052f*flash);
        var rotation=R(-4*load-12*blow,4*weave,-sway*10+fold*58);
        Joint(0,body,rotation);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            var arm=body+rotation*P(.23f*s,.008f,.297f);
            Joint(1+side,arm,rotation*R(4+weave*s*6-34*load+19*blow,s*(-8+28*load-18*blow+3*weave),s*13));
            for(int j=0;j<3;j++)
            {
                float row=1-j;
                Step(j,s,.19f,out var offset,out var lift);
                var hip=body+rotation*P(.19f*s,-.04f,row*.16f);
                var foot=P(s*(.87f-.14f*Abs(row)+.14f*fold),-1f+.19f*lift,row*.57f-.17f)+offset;
                var knee=Vector3.Lerp(hip,foot,.55f)+P(s*.082f,.42f+.18f*lift-.11f*load-.38f*fold,row*.084f);
                int n=3+side*6+j*2;
                Segment(n,hip,knee);
                Segment(n+1,knee,foot);
            }
        }
        var basePoint=body+rotation*P(0,-.045f,-.41f);
        Quaternion q=rotation;
        for(int i=0;i<7;i++)
        {
            float flick=Sin(4.2f*clock-.52f*i);
            q=rotation*R(Lerp(curl[i]+5*flick-(22-1.6f*i)*load,sting[i],blow)-75*fold,
                (12*Sin(2.6f*clock-.36f*i)+17*sway)*(1-blow),5*flick);
            Joint(15+i,basePoint,q);
            basePoint+=q*Vector3.forward*.209f;
        }
        Joint(22,basePoint,q*R(12+load*9-8*blow,0,0));
    }

    // The forelimbs are free to strike. The other four legs brace in a diagonal
    // gait. The jaws open during anticipation and close as the hooks cross.
    void Riftmaw()
    {
        float breath=Sin(clock*4.4f);
        float attackAge=hp.IsDead ? 10 : attack.MeleeAge;
        float hold=1-SmoothStep(0,1,InverseLerp(.07f,.40f,attackAge));
        float strike=blow;
        float recoil=Sin(PI*Clamp01(attackAge/.29f));
        float roam=(1-Max(load,strike))*(1-fold);
        float step=stride*roam;
        // Shift into the rear pair, then twist one shoulder high. All offsets
        // driven by load unwind before the two hooks meet the strike pose.
        float brace=load*load;
        var body=P(.060f*Sin(gait)*step-.114f*load+.054f*strike,
            -.324f+.030f*breath*roam+.055f*Abs(Sin(gait))*step-.21f*load+.146f*strike-.096f*recoil-.396f*fold,
            -.056f-.22f*load+.54f*strike-.077f*flash+.043f*roam);
        var q=R((4-4*breath)*roam-10*load-6*strike+13*recoil,3*breath*roam+20*load-9*strike,
            -sway*10+12*load-11*strike+76*fold);
        Joint(0,body,q);
        var head=body+q*P(0,.098f+.081f*load,.224f+.102f*strike+.107f*load+.049f*roam);
        var nod=q*R(4+(3*breath-9)*roam-16*load+9*strike+12*fold,-18*load+8*strike,-3*breath*roam-9*load);
        Joint(1,head,nod);
        var hinge=head+nod*P(0,-.116f,.067f);
        Joint(2,hinge,nod*R(7+(10+5*breath)*roam+46*load-9*strike+13*recoil+13*fold,0,0));
        for (int side=0;side<2;side++)
        {
            int s=side*2-1;
            Joint(17+side,head+nod*P(.242f*s,-.073f,.168f),
                nod*R(12+4*breath-24*load+8*strike,s*(8+10*roam+43*load-16*strike+11*fold),s*13));
            for(int j=0;j<2;j++)
            {
                float row=1-2*j;
                Step(j,s,.198f,out var offset,out var lift);
                var hip=body+q*P(.218f*s,-.067f,.192f*row-.061f);
                var foot=P(s*(.718f+.104f*load+.121f*fold),-1f+.226f*lift*roam,
                    row*.565f-.19f+Max(row,0)*(.14f*strike-.082f*load))+offset*roam;
                var knee=Vector3.Lerp(hip,foot,.47f)+P(s*.24f,.474f+.13f*lift-.128f*load-.428f*fold,row*.129f);
                int n=3+side*4+j*2;
                Segment(n,hip,knee);
                Segment(n+1,knee,foot);
            }
            // One hook passes high, the other low. Carry the leading arm past
            // the target only after contact, then draw both elbows back in.
            float pass=SmoothStep(0,1,InverseLerp(0,.108f,attackAge))*hold;
            float swing=strike+pass*(side==0?.68f:.38f);
            var shoulder=body+q*P(s*.312f,.038f,.151f);
            var reach=q*R(-9+6*breath*s*roam-29*load-9*s*brace+7*strike+28*fold,
                s*(13+31*load-31*strike),s*(12+24*load-8*strike));
            Joint(11+side*2,shoulder,reach);
            var elbow=shoulder+reach*P(s*.249f,.041f,.392f);
            var swipe=q*R(14+breath*5*roam-54*load-8*s*brace+(-10+13*s)*strike+23*pass+28*fold,
                s*(1+9*load-32*swing+18*fold),s*(24*load+18*strike));
            if(fold>0) swipe=Quaternion.Slerp(swipe,R(side==0?8:52,43*s,31*s),fold);
            Joint(12+side*2,elbow,swipe);
        }
        var abdomen=body+q*P(0,-.012f,-.265f);
        var curl=q*R(11+6*breath*roam+21*load-23*strike,-12*sway+7*Sin(clock*2.7f)*roam,0);
        Joint(15,abdomen,curl);
        Joint(16,abdomen+curl*P(0,.025f,-.455f),
            curl*R(14+6*Sin(clock*4-.91f)+17*load-23*strike,10*Sin(clock*2.7f-.8f)*roam,0));
    }

    void Probe()
    {
        float pulse=Sin(clock*3.2f);
        float aim=1-Max(load,blow);
        Vector3 p=P(.05f*Cos(clock*2.7f)*aim,.18f+.115f*pulse*aim*(1-fold)+.10f*load+.016f*Sin(clock*62)*load-.85f*fold,
            .095f*load-.166f*blow-.08f*flash);
        var body=R((travel.z*stride*13+2*pulse)*aim-9*blow+48*fold,0,-12*sway-20*travel.x*stride+91*fold);
        Joint(0,p,body);
        Joint(1,p+body*Vector3.forward*(.225f+.078f*load+.046f*blow),
            Quaternion.Slerp(body,Quaternion.identity,.84f)*R(5*pulse*aim,6*Sin(clock*2.3f)*aim,-15*sway));
        Joint(2,p,body*R(0,0,rotor));
        for(int i=0;i<4;i++)
        {
            var radial=body*R(0,0,45+i*90+11*load-8*blow);
            var anchor=p+radial*P(0,.35f+.052f*pulse*aim-.018f*load+.053f*blow,-.058f*blow);
            Joint(3+i,anchor,radial*R(-9+42*load-27*blow+7*aim*Sin(clock*3.8f+i*PI),0,0));
        }
    }

    void Miner()
    {
        var p=P(.05f*Sin(gait)*stride,.27f+.077f*Abs(Sin(gait))*stride+.029f*Sin(clock*4)-.072f*load-.294f*blow-.88f*fold,-.055f*flash);
        var q=R(2*Sin(clock*2)-10*load+12*blow,-6*sway,4*Sin(gait)*stride+fold*68);
        Joint(0,p,q);
        Joint(1,p+q*P(0,.063f,.452f),q*R(0,0,rotor));
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            for(int j=0;j<2;j++)
            {
                Step(j,s,.28f,out var offset,out var lift);
                float row=1-2*j;
                var hip=p+q*P(.33f*s,-.18f,row*.228f);
                var foot=P(s*.86f,-.894f+lift*.25f,row*.71f-.17f)+offset;
                var knee=Vector3.Lerp(hip,foot,.51f)+P(s*.24f,.56f+.16f*lift-.43f*fold,row*.19f);
                int n=2+side*6+j*3;
                Segment(n,hip,knee);
                Segment(n+1,knee,foot);
                Joint(n+2,foot,R(11*lift,14*s,0));
            }
            var arm=p+q*P(s*.53f,.17f,.035f);
            var tool=q*R(9+3*s*Sin(clock*3)-48*load+14*blow,s*8,-s*12);
            Joint(14+side*2,arm,tool);
            // Telescoping drill: the tip seats exactly on the sand at full compression.
            int drill=15+side*2;
            var hub=arm+tool*P(.39f*s,-.07f,.691f);
            var axis=Quaternion.Slerp(tool,Quaternion.identity,blow*.92f);
            Joint(drill,hub,axis*R(0,s*(clock*135+rotor),0));
            float reach=(hub.y+1)/(.867f*Max(.42f,(axis*Vector3.up).y));
            joints[drill].localScale=P(1,Lerp(1,Max(.28f,reach),blow),1);
        }
    }

    void Queen()
    {
        throat=MoveTowards(throat,attack.Exposed && !hp.IsDead?1:0,Time.deltaTime*5.7f);
        float breath=Sin(clock*2.3f);
        float quake=load*load*Sin(52*clock);
        var p=P(.115f*Sin(gait)*stride,1.34f+.092f*breath+.16f*Abs(Sin(gait))*stride-.44f*load-.28f*blow+.034f*quake-1.73f*fold,
            -.43f*load+.51f*blow-.12f*flash);
        var q=R(-4*breath-8*load+18*blow+fold*41-12*throat,-9*sway,-9*sway+2.6f*Sin(gait)*stride+fold*17);
        Joint(0,p,q);
        var head=p+q*P(0,.42f,.77f);
        var nod=q*R(5+breath*5+10*load-13*blow+quake*3,4*Sin(clock*1.9f),5*breath);
        Joint(1,head,nod);
        for(int side=0;side<2;side++)
        {
            int s=side*2-1;
            Joint(2+side,head+nod*P((.407f+.133f*throat)*s,-.16f,.66f),
                nod*R(0,s*(4+17*load-18*blow+8*stage+3*breath+39*throat),s*4));
            for(int j=0;j<3;j++)
            {
                float row=1-j;
                Step(j,s,.61f,out var offset,out var lift);
                var hip=p+q*P(s*.84f,-.45f,row*.79f-.15f);
                var foot=P(s*(3.28f-.59f*Abs(row)+.3f*fold),-1+lift*.48f,row*2.52f-.39f)+offset;
                var knee=Vector3.Lerp(hip,foot,.54f)+P(s*.38f,1.91f+.25f*lift-.46f*load-1.28f*fold,.35f*row);
                int n=4+side*6+j*2;
                Segment(n,hip,knee);
                Segment(n+1,knee,foot);
            }
            // Serrated slicing arms unfurl before the ground pulse. The inner
            // tooth pivots separately to keep the hinge joined through the arc.
            var reach=q*R(-11+6*s*breath-20*load+22*blow,s*(8+9*load-6*blow),s*9);
            var arm=p+q*P(s*1.01f,.32f,.39f);
            Joint(16+side*2,arm,reach);
            Joint(17+side*2,arm+reach*P(s*1.24f,.24f,1.36f),reach*R(0,s*(-24*load+19*blow-6*stage),0));
            for(int j=0;j<5;j++)
            {
                int n=20+side*5+j;
                float r=j*.25f;
                var stem=p+q*P(s*(.22f+.78f*r),.91f-.46f*r,-.75f+.59f*r);
                float ripple=Sin(clock*2.15f-.74f*j);
                Joint(n,stem,q*R(-18-4*ripple+11*stage+13*load-31*fold,0,
                    -s*(5+14*j+8*stage+5*load+2*ripple+11*fold+23*throat)));
            }
        }
    }
}
}
