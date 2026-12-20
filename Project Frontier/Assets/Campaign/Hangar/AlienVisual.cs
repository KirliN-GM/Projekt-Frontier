namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// All dimensions are local to the original enemy capsule. Rendering never moves its collider.
// Rigid plates, one bone per vertex, one shared skin per species and variant.
[DisallowMultipleComponent]
public sealed class AlienVisual : MonoBehaviour
{
    static readonly int Pulse = Shader.PropertyToID("_AlienPulse");
    static readonly int Reflection = Shader.PropertyToID("_DroneSignal");
    static readonly Mesh[] shapes = new Mesh[3];
    static Mesh patch;
    static Material surface, shade;
    static int users;
    Transform rig;
    Transform[] joints;
    SkinnedMeshRenderer skin;
    MeshRenderer capsule, shadow;
    EnemyHealth hp;
    EnemyMovement motor;
    EnemyAttack attack;
    [System.NonSerialized] MaterialPropertyBlock block;
    bool heavy, locked;
    public bool Hybrid { get; private set; }
    internal Vector3 EdgeTip => joints[19].TransformPoint(P(.38f,0,.911f));
    int Kind => Hybrid ? 2 : heavy ? 1 : 0;
    static int JointCount(bool heavy, bool hybrid) => heavy ? 12 : hybrid ? 20 : 16;
    Vector3 previous, travel;
    Quaternion facing;
    float previousHP, phase, stride, hit, death, clock, signedTurn;
    float nextFlicker;
    float loadPose, contactPose, followPose;

    static Vector3 P(float x,float y,float z) => new Vector3(x,y,z);
    static Quaternion R(float x,float y,float z) => Quaternion.Euler(x,y,z);

    public void Build(bool heavy, bool hybrid=false)
    {
        if (rig) return;
        hp = GetComponent<EnemyHealth>();
        motor = GetComponent<EnemyMovement>();
        attack = GetComponent<EnemyAttack>();
        capsule = GetComponent<MeshRenderer>();
        if (!hp || !motor || !attack || !capsule) { enabled=false; return; }
        if (!surface)
        {
            var shader=Resources.Load<Shader>("FrontierAlienSkin");
            if (!shader || !shader.isSupported) { enabled=false; return; }
            surface=new Material(shader) {name="Colony / hostile tissue"};
        }
        this.heavy=heavy;
        Hybrid=hybrid && !heavy;
        int kind=Kind;
        if (!shapes[kind]) shapes[kind]=new Carving().Assemble(heavy, Hybrid);
        rig=new GameObject(heavy?"Hijacked security walker":Hybrid?"Crescent symbiote":"Chitin stalker").transform;
        rig.SetParent(transform,false);
        rig.gameObject.layer=gameObject.layer;
        joints=new Transform[JointCount(heavy, Hybrid)];
        for (int i=0;i<joints.Length;i++)
        {
            var bone=new GameObject("Joint "+i).transform;
            bone.SetParent(rig,false);
            joints[i]=bone;
        }
        skin=rig.gameObject.AddComponent<SkinnedMeshRenderer>();
        skin.rootBone=rig;
        skin.bones=joints;
        skin.sharedMesh=shapes[kind];
        skin.sharedMaterial=surface;
        skin.quality=SkinQuality.Bone1;
        skin.localBounds=Hybrid ? new Bounds(Vector3.forward*.32f,new Vector3(4.1f,3.8f,4.1f))
            : new Bounds(Vector3.zero,new Vector3(3.2f,3.8f,3.7f));
        skin.shadowCastingMode=ShadowCastingMode.Off;
        skin.receiveShadows=false;
        skin.lightProbeUsage=LightProbeUsage.Off;
        skin.reflectionProbeUsage=ReflectionProbeUsage.Off;
        capsule.enabled=false;
        previous=transform.position;
        facing=transform.rotation;
        previousHP=hp.CurrentHealth;
        clock=previous.x*.73f+previous.z*.49f;
        GroundContact();
        Bind();
        Animate(0);
    }

    void GroundContact()
    {
        if (!shade)
        {
            var shader=Resources.Load<Shader>("FrontierDronePool");
            if (!shader || !shader.isSupported) return;
            shade=new Material(shader){name="Colony / contact"};
            patch=new Mesh{name="Colony / floor"};
            patch.vertices=new[]{P(-1,0,-1),P(-1,0,1),P(1,0,1),P(1,0,-1)};
            patch.triangles=new[]{0,1,2,0,2,3};
            patch.UploadMeshData(true);
        }
        var obj=new GameObject("Foot contact",typeof(MeshFilter),typeof(MeshRenderer));
        obj.transform.SetParent(transform,false);
        obj.layer=gameObject.layer;
        obj.transform.localScale=heavy?P(.95f,1,.8f):P(1,1,1.12f);
        obj.GetComponent<MeshFilter>().sharedMesh=patch;
        shadow=obj.GetComponent<MeshRenderer>();
        shadow.sharedMaterial=shade;
        shadow.shadowCastingMode=ShadowCastingMode.Off;
        shadow.receiveShadows=false;
    }

    // Managed property blocks and cached references must survive a Play Mode code reload.
    void OnEnable() { if (skin && block==null) Bind(); }
    void Bind()
    {
        if (block!=null) return;
        surface=skin.sharedMaterial;
        shapes[Kind]=skin.sharedMesh;
        if (shadow)
        {
            shade=shadow.sharedMaterial;
            patch=shadow.GetComponent<MeshFilter>().sharedMesh;
        }
        block=new MaterialPropertyBlock();
        users++;
    }

    void OnDestroy()
    {
        if (rig) Destroy(rig.gameObject);
        if (shadow) Destroy(shadow.gameObject);
        if (capsule) capsule.enabled=true;
        if (block==null || --users!=0) return;
        for (int i=0;i<shapes.Length;i++)
        {
            if (shapes[i]) Destroy(shapes[i]);
            shapes[i]=null;
        }
        if (surface) Destroy(surface);
        if (shade) Destroy(shade);
        if (patch) Destroy(patch);
        surface=shade=null; patch=null;
    }

    void LateUpdate()
    {
        if (skin && Time.deltaTime>0 && (hp.IsDead || !motor.RestingFarAway)) Animate(Time.deltaTime);
    }

    // Bone-local geometry for limb segments runs along +Z from 0 to 1.
    void Place(int index,Vector3 position,Quaternion orientation)
    {
        // Reflect the authored pose with the mesh so the counterarm winds
        // up on the unobstructed side of the over-the-shoulder camera.
        if (Hybrid)
        {
            position.x=-position.x;
            orientation.y=-orientation.y;
            orientation.z=-orientation.z;
        }
        joints[index].SetLocalPositionAndRotation(position,orientation);
    }
    void Link(int index,Vector3 a,Vector3 b,Vector3 dorsal)
    {
        Vector3 d=b-a;
        Place(index,a,Quaternion.LookRotation(d,dorsal));
        joints[index].localScale=P(1,1,d.magnitude);
    }

    void Animate(float dt)
    {
        if (block==null) Bind();
        if (hp.CurrentHealth<previousHP && Time.time>=nextFlicker)
        {
            nextFlicker=Time.time+.34f;
            hit=.8f;
        }
        previousHP=hp.CurrentHealth;
        hit=Mathf.MoveTowards(hit,0,dt*6.4f);
        if (hp.IsDead) death+=dt;

        Vector3 pos=transform.position;
        Vector3 delta=pos-previous;
        previous=pos;
        delta.y=0;
        float speed=dt>0?Mathf.Clamp01(delta.magnitude/(dt*Mathf.Max(.1f,motor.moveSpeed))):0;
        float blend=1-Mathf.Exp(-dt*13);
        stride=Mathf.Lerp(stride,speed,blend);
        float warning = hp.IsDead ? 0 : attack.Charge;
        float age = Mathf.Max(0, Time.time - attack.LastStrikeTime);
        float windup = Hybrid && !hp.IsDead ? attack.MeleeWindup : 0;
        float meleeAge = Hybrid && !hp.IsDead && attack.MeleeAge>=0 ? attack.MeleeAge : 10;
        bool striking = windup>0 || meleeAge<.8f;
        if (Hybrid) SampleCrescent(windup,meleeAge,dt);
        Vector3 goal = motor.WatchDirection;
        if (warning > 0) goal = attack.Aim-pos;

        // Follow the same locked point as the ground indicator, then keep
        // that heading during the committed motion even if the scout dodges.
        if (striking && (windup>0 || meleeAge<.27f)) goal=attack.MeleeDirection;
        else if (age < (heavy ? .18f : .37f) && locked) goal = Vector3.zero;
        goal.y=0;
        if (goal.sqrMagnitude>.0001f && death==0)
        {
            var wanted=Quaternion.LookRotation(goal);
            signedTurn=Mathf.Lerp(signedTurn,Mathf.Clamp(Mathf.DeltaAngle(facing.eulerAngles.y,wanted.eulerAngles.y)/45,-1,1),blend);
            float tracking = Mathf.Lerp(blend,1,Ease(0,.35f,warning));
            facing=locked?Quaternion.Slerp(facing,wanted,tracking):wanted;
            locked=motor.target!=null;
        }
        rig.rotation=motor.Recoil>0 ? facing*Quaternion.Euler(-28*motor.Recoil,0,9*motor.Recoil) : facing;
        if (speed>.01f)
        {
            var step=Quaternion.Inverse(facing)*delta.normalized;
            if(Hybrid) step.x=-step.x;
            travel=Vector3.Lerp(travel,step,blend);
        }
        phase+=delta.magnitude*(heavy?4.7f:7.7f)+Mathf.Abs(signedTurn)*dt*3;
        clock+=dt*(1-Mathf.Clamp01(death/.48f));
        if (hp.IsDead) age = 10;
        float glow = Mathf.Max(warning,1-Ease(.025f,heavy ? .21f : .30f,age));
        if (Hybrid) glow *= .36f;
        float fall=Mathf.SmoothStep(0,1,death/(heavy?.68f:.43f));
        if (heavy) Walker(warning,age,fall);
        else if (striking) Stalker(0,10,fall);
        else Stalker(warning,age,fall);
        float dark=Mathf.SmoothStep(0,1,death/.98f);
        block.SetVector(Pulse,new Vector4(glow,hit,dark,clock));
        skin.SetPropertyBlock(block);
        if (shadow)
        {
            float y=CommandBridge.Surface(pos);
            shadow.transform.SetPositionAndRotation(P(pos.x,y+.016f,pos.z),CommandBridge.Incline(pos)*facing);
            block.SetVector(Reflection,new Vector4(glow,hit,dark,0));
            shadow.SetPropertyBlock(block);
        }
        if (dark >= 1)
        {
            enabled = false;
            FallenEnemy.Settle(hp, heavy ? EnemyRole.Warden : EnemyRole.Stalker, skin, Pulse, Hybrid ? 1 : 0);
        }
    }

    // Each signal is sampled from the attack clock. Changing framerate or
    // pausing the game cannot advance the pose ahead of damage / contact.
    static float Ease(float a, float b, float t) =>
        Mathf.SmoothStep(0, 1, Mathf.InverseLerp(a,b,t));

    // The insect's joint has to fold outward even when the feet are tucked
    // under its abdomen. Use the same segment lengths on takeoff and landing.
    static Vector3 FoldKnee(Vector3 hip, Vector3 toe, float side, float front)
    {
        const float thigh = .455f, shank = .831f;
        Vector3 axis = toe - hip;
        float reach = Mathf.Max(.001f, axis.magnitude);
        axis /= reach;
        float along = (thigh*thigh - shank*shank + reach*reach) / (2*reach);
        float bend = Mathf.Sqrt(Mathf.Max(0,thigh*thigh - along*along));
        var pole = Vector3.ProjectOnPlane(P(.68f*side, 1, .32f*front),axis).normalized;
        return hip + axis*along + pole*bend;
    }

    // Weight the four poses (guard, coil, contact, follow-through). Accelerate
    // through the damage frame rather than stopping the arc at the midpoint.
    void SampleCrescent(float windup, float age, float dt)
    {
        if (windup>0)
        {
            float cross = Mathf.InverseLerp(.78f,1,windup);
            contactPose = cross*cross;
            loadPose = Ease(.02f,.72f,windup)*(1-contactPose);
            followPose = 0;
        }
        else if (age<.34f)
        {
            float coast = 1-Mathf.Clamp01(age/.092f);
            contactPose = coast*coast;
            loadPose = 0;
            followPose = (1-contactPose)*(1-Ease(.092f,.34f,age));
        }
        else
        {
            // Stagger or loss of contact cancels the gesture without a hit.
            float release = Mathf.Max(0,1-dt*16);
            loadPose*=release;
            contactPose*=release;
            followPose*=release;
        }
    }

    void Stalker(float warn,float age,float fall)
    {
        // Feet spread and brace, the hips move back, then the hind pair kick
        // off. The root alone covers the distance to the scout over .37 s.
        const float flight = .37f;
        float brace = Ease(.04f,.78f,warn);
        float chase = 1 - Ease(flight,flight+.19f,age);
        float crouch = Mathf.Max(brace,1-Ease(0,.086f,age));
        float hold = Mathf.Max(Ease(0,.57f,warn),chase)*(1-fall);
        float t = Mathf.Clamp01(age / flight);
        float arc = 4*t*(1-t)*(1-fall);
        float bound = Ease(0,.1f,age)*(1-Ease(.23f,.405f,age));
        float land = Ease(.292f,flight,age)*(1-Ease(.388f,.555f,age));
        float sweep = Ease(.035f,.167f,age)*(1-Ease(.264f,.397f,age));
        float bite = Ease(.205f,.282f,age)*(1-Ease(.31f,.461f,age));
        float open = Mathf.Max(Ease(.24f,.89f,warn),1-Ease(.18f,.261f,age));
        float plant = loadPose+contactPose+followPose;
        hold=Mathf.Max(hold,plant);
        open=Mathf.Max(open,.65f*loadPose+.27f*contactPose);
        float gait = stride*(1-hold);
        float sway = Mathf.Sin(phase)*gait;
        float lift = Mathf.Abs(Mathf.Cos(phase))*gait;
        Vector3 body=P(.032f*sway+.046f*sweep,
            -.23f+.02f*Mathf.Sin(5*clock)+.055f*lift-.252f*crouch+.425f*arc-.18f*land-.55f*fall,
            -.32f*crouch+.082f*bound+.044f*bite-.07f*hit);
        Quaternion lean=R(5*gait+12*crouch+arc*(t*53-29)+11*land-18*hit+22*fall,
            -5*sway+7*sweep, (Hybrid?-5:5)*signedTurn*(1-hold)-9*sweep+31*fall);
        if (Hybrid)
        {
            body += P(.054f*loadPose-.035f*followPose,
                .052f*(1-fall)-.054f*loadPose-.052f*contactPose-.105f*followPose,
                -.156f*loadPose+.15f*contactPose+.114f*followPose);
            lean *= R(-5*loadPose+12*contactPose+17*followPose,31*loadPose-11*contactPose-36*followPose,
                -8*loadPose+5*contactPose+12*followPose);
            CrescentArms(body,lean,gait,sweep,fall);
        }
        Place(0,body,lean);
        Vector3 face=body+lean*P(0,.01f,.345f);
        Quaternion aim=lean*R(-9-23*crouch+11*bite-7*land,-7*sweep,3*sweep);
        if (Hybrid) aim*=R(-13*contactPose-15*followPose,-26*loadPose+11*contactPose+30*followPose,4*loadPose);
        Place(1,face,aim);
        for (int i=0;i<2;i++)
        {
            float side=i==0?-1:1;
            Place(2+i,face+aim*P(side*.179f,-.076f,.119f),
                aim*R(2+16*fall-9*open,side*(3+44*open-20*bite+3*Mathf.Sin(7*clock)),0));
        }
        for (int i=0;i<4;i++)
        {
            float side=i%2==0?-1:1, front=i<2?1:-1;
            float wave=side*front*Mathf.Sin(phase);
            float up=Mathf.Max(0,side*front*Mathf.Cos(phase))*gait;
            Vector3 hip=body+lean*P(side*.19f,-.018f,front*.237f);
            // The leading pair reach and rake inwards; the trailing pair
            // stretch back and touch down a few frames later.
            float liftFoot = front>0 ? arc*(.76f+.055f*side)
                : .55f*Ease(.051f,.195f,age)*(1-Ease(.204f,.407f,age));
            float width = .62f+.075f*fall+.108f*crouch+.076f*land+.072f*plant;
            float reach = front*.497f-.135f*crouch;
            if(front>0)
            {
                width += .237f*sweep-.223f*bite;
                reach += .277f*bound+.192f*bite+.064f*side*sweep;
            }
            else
            {
                width -= .172f*arc;
                reach -= .337f*arc;
            }
            Vector3 toe=P(side*width,-.975f+.175f*up+liftFoot*(1-fall),reach)+travel*(wave*.19f*gait);
            Vector3 knee=P(side*.54f,-.126f+.119f*up-.56f*fall,front*.42f)+travel*(wave*.095f*gait);
            if(hold>0) knee=Vector3.Lerp(knee,FoldKnee(hip,toe,side,front),hold);
            int k=4+3*i;
            Link(k,hip,knee,Vector3.up);
            Link(k+1,knee,toe,Vector3.forward*front);
            Place(k+2,toe,R(front>0 ? 20*sweep : 42*arc,
                side*(front>0 ? 24-35*sweep-21*bite : 147+20*arc),0));
        }
    }

    // Dedicated upper limbs leave all four feet braced against the deck.
    // The chrome side opens high, then crosses the forward axis at impact.
    void CrescentArms(Vector3 body,Quaternion lean,float gait,float rush,float fall)
    {
        float guard=1-loadPose-contactPose-followPose;
        float bob=7*Mathf.Sin(phase)*gait + 3*Mathf.Sin(clock*4.5f);
        for (int i=0;i<2;i++)
        {
            bool metal=i==1;
            float s=metal?1:-1;
            int bone=16+2*i;
            Vector3 shoulder=body+lean*P(s*.304f,.125f,.19f);
            Vector3 axis = P(s*.77f,.18f+.013f*bob*s,.38f)*guard;
            Vector3 angles = P(47+s*bob-39*rush, s*(30-11*rush), -s*16)*guard;
            if (metal)
            {
                axis += P(.69f,.70f,-.20f)*loadPose + P(.20f,.04f,.32f)*contactPose
                    + P(-.012f,.02f,.42f)*followPose;
                angles += P(-22,12,-16)*guard + P(-31,76,-57)*loadPose
                    + P(-4,-5,-5)*contactPose + P(12,-65,20)*followPose;
            }
            else
            {
                axis += P(-.42f,-.04f,.72f)*loadPose + P(-.55f,.29f,-.28f)*contactPose
                    + P(-.28f,.22f,-.72f)*followPose;
                angles += P(10,-10,28)*loadPose + P(36,-66,48)*contactPose + P(49,-89,20)*followPose;
            }
            axis = Vector3.Lerp(axis,P(.65f*s,-.22f,-.1f),fall);
            Vector3 elbow=shoulder+axis.normalized*(metal?.38f:.32f);
            Link(bone,shoulder,elbow,Vector3.up);
            Place(bone+1,elbow,Quaternion.Slerp(Quaternion.Euler(angles),R(12,44*s,5*s),fall));
        }
    }

    void Walker(float warn,float age,float fall)
    {
        // Two feet plant first. The corrupted arm rises high above the head
        // and drives down in the last fifth of the signal. Impact coincides
        // with the pulse on the deck; uncoil after a brief hold.
        float plant = Mathf.Max(Ease(.015f,.37f,warn),1-Ease(.265f,.59f,age))*(1-fall);
        float slam = Mathf.Max(Ease(.79f,1,warn),1-Ease(.088f,.481f,age))*(1-fall);
        float load = Ease(.08f,.7f,warn)*(1-slam)*(1-fall);
        float gait = stride*(1-plant);
        float step=Mathf.Sin(phase)*gait;
        float bounce=Mathf.Abs(Mathf.Cos(phase))*gait;
        float pitch=5*gait-13*hit-12*load+49*slam+54*fall;
        var body=P(.041f*step-.057f*load+.086f*slam,
            .345f+.017f*Mathf.Sin(3.6f*clock)*(1-plant)-.055f*bounce-.07f*plant+.087f*load-.383f*slam-.862f*fall,
            -.106f*load+.173f*slam-.076f*hit);
        var lean=R(pitch,8*step-14*load,3*step-4*signedTurn*(1-plant)+10*load-9*slam+6*fall);
        Place(0,body,lean);
        Place(1,body+lean*P(0,.665f,.098f),lean*R(-4*gait+11*load-32*slam,
            -10*step+12*signedTurn*(1-plant)+14*load,0));
        for (int i=0;i<2;i++)
        {
            float side=i==0?-1:1;
            float up=Mathf.Max(0,side*Mathf.Cos(phase))*gait;
            Vector3 hip=body+lean*P(side*.181f,-.306f,0);
            Vector3 foot=P(side*(.237f+.115f*plant),-.852f+.165f*up,
                -.08f-.22f*fall+side*.192f*plant)+travel*(side*step*.26f);
            Vector3 knee=Vector3.Lerp(hip,foot,.48f)+P(side*(.04f+.086f*slam),
                .05f+.095f*up,.17f+.155f*up+.15f*fall+.154f*slam);
            int k=2+5*i;
            Link(k,hip,knee,Vector3.forward);
            Link(k+1,knee,foot,Vector3.forward);
            Place(k+2,foot,R(-10*up,side*(10+7*plant),0));
            Vector3 shoulder=body+lean*P(side*.536f,.338f,0);
            bool hammer = side>0;
            float swing = hammer ? -128*load-44*slam : -46*load+11*slam;
            float fold = hammer ? -15*load+16*slam : -16*load-29*slam;
            var arm=lean*R(side*25*step+swing+11*hit,side*5,side*(5+19*load+6*slam));
            Vector3 elbow=shoulder+arm*P(0,-.453f,-.046f);
            Place(k+3,shoulder,arm);
            Place(k+4,elbow,arm*R(-21-25*gait+fold,0,0));
        }
    }


    sealed class Carving
    {
        // Vertex alpha selects paint, metal, chitin or an emissive organ.
        static readonly Color32 Void = new Color32(23,25,38,64);
        static readonly Color32 Metal = new Color32(66,75,92,64);
        static readonly Color32 Silver = new Color32(148,162,165,64);
        static readonly Color32 Enamel = new Color32(233,214,177,0);
        static readonly Color32 Gold = new Color32(235,130,31,0);
        static readonly Color32 Rust = new Color32(127,53,24,0);
        static readonly Color32 BlackShell = new Color32(18,46,57,132);
        static readonly Color32 Jade = new Color32(24,118,123,132);
        static readonly Color32 Patina = new Color32(42,184,158,132);
        static readonly Color32 Copper = new Color32(182,102,49,64);
        static readonly Color32 Tusk = new Color32(206,221,167,132);
        static readonly Color32 Venom = new Color32(165,255,36,255);
        static readonly Color32 Flame = new Color32(245,255,185,255);
        static readonly Color32 Violet = new Color32(95,29,116,132);
        static readonly Color32 Plum = new Color32(164,55,148,132);
        static readonly Color32 Arc = new Color32(255,32,144,255);
        static readonly Color32 Hot = new Color32(255,166,210,255);

        readonly List<Vector3> coords=new List<Vector3>(12000);
        readonly List<Color32> colors=new List<Color32>(12000);
        readonly List<BoneWeight> weights=new List<BoneWeight>(12000);
        readonly List<int> indices=new List<int>(18000);
        int joint;
        static readonly Vector2[] bevel={
            new Vector2(1,.58f), new Vector2(.64f,1), new Vector2(-.64f,1),new Vector2(-1,.58f),
            new Vector2(-1,-.58f),new Vector2(-.64f,-1),new Vector2(.64f,-1),new Vector2(1,-.58f)
        };

        void Vertex(Vector3 v,Color32 tint)
        {
            coords.Add(v);
            weights.Add(new BoneWeight{boneIndex0=joint,weight0=1});
            colors.Add(tint);
        }
        void Band(Vector3 a,Vector3 b,Vector3 c,Vector3 d,Color32 tint)
        {
            int n=coords.Count;
            Vertex(a,tint); Vertex(b,tint); Vertex(c,tint);Vertex(d,tint);
            indices.Add(n);indices.Add(n+1);indices.Add(n+2);
            indices.Add(n);indices.Add(n+2);indices.Add(n+3);
        }

        // Chamfered profile swept between endpoints. A circular profile is used for
        // sockets and conduits, while broad shield plates have a clipped perimeter.
        void Sweep(Vector3 a,Vector3 b,Quaternion basis,float x,float y,float endScale,
            Color32 tint,bool round=false,bool caps=true)
        {
            var right=basis*Vector3.right*x;
            var up=basis*Vector3.up*y;
            Vector3 Corner(int i)
            {
                var point=bevel[i];
                if(round) point=point.normalized;
                return point.x*right+point.y*up;
            }
            Vector3 u=Corner(7);
            for (int i=0;i<8;i++)
            {
                var v=Corner(i);
                Band(a+u,a+v,b+v*endScale,b+u*endScale,tint);
                u=v;
            }
            if (!caps)return;
            for (int side=0;side<2;side++)
            {
                int start=coords.Count;
                for(int i=0;i<8;i++)
                    Vertex(side==0?a+Corner(7-i):b+Corner(i)*endScale,tint);
                for(int i=1;i<7;i++)
                {
                    indices.Add(start); indices.Add(start+i);indices.Add(start+i+1);
                }
            }
        }

        void Plate(Vector3 center,float w,float h,float depth,Color32 paint,
            float pitch=0,float yaw=0,float roll=0,float taper=1)
        {
            var q=R(pitch,yaw,roll);
            var axis=q*Vector3.forward*depth*.5f;
            Sweep(center-axis,center+axis,q,w*.5f,h*.5f,taper,paint);
        }

        void Rod(Vector3 from,Vector3 to,float radius,float end,Color32 paint)
        {
            Vector3 d=to-from;
            var basis=Quaternion.LookRotation(d,Mathf.Abs(d.normalized.y)>.94f?Vector3.forward:Vector3.up);
            Sweep(from,to,basis,radius,radius,Mathf.Max(.015f,end/radius),paint,true);
        }

        void Stalker()
        {
            joint=0;
            Plate(P(0,0,-.045f),.51f,.397f,.88f,BlackShell,7,0,0,.91f);
            // Overlapping shields on a flexible abdomen, broadest at the shoulders.
            for(int j=0;j<4;j++)
            {
                float z=.213f-.21f*j, size=1-.105f*j;
                Plate(P(0,.162f-.022f*j,z),.708f*size,.335f*size,.294f,BlackShell,19,0,0,.92f);
                Plate(P(0,.201f-.022f*j,z),.696f*size,.293f*size,.253f,j==0?Patina:Jade,19,0,0,.89f);
                Plate(P(0,.347f-.04f*j,z),.069f,.023f,.18f,Venom,19);
                Rod(P(0,.297f-.035f*j,z-.047f),P(0,.454f-.04f*j,z-.189f),.063f,.004f,BlackShell);
                for(int k=-1;k<=1;k+=2)
                {
                    Plate(P(k*.298f*size,.04f-.015f*j,z),.042f,.147f,.105f,Venom,16,0,28*k);
                    Plate(P(k*.197f*size,.295f-.029f*j,z),.137f,.04f,.092f,BlackShell,19,12*k,-21*k);
                }
            }
            Rod(P(0,0,-.45f),P(0,.146f,-.821f),.151f,.011f,BlackShell);
            Rod(P(0,.087f,-.565f),P(0,.15f,-.804f),.06f,.004f,Patina);

            joint=1;
            Plate(P(0,0,.064f),.435f,.343f,.355f,BlackShell,-4,0,0,.73f);
            Plate(P(0,.107f,.06f),.497f,.195f,.35f,Jade,8,0,0,.65f);
            Plate(P(0,.002f,.234f),.26f,.194f,.067f,Void);
            Plate(P(0,-.041f,.266f),.135f,.11f,.033f,Venom);
            Plate(P(0,-.04f,.283f),.042f,.093f,.01f,Flame);
            for(int s=-1;s<=1;s+=2)
            {
                joint=1;
                Plate(P(s*.127f,.083f,.232f),.213f,.08f,.062f,BlackShell,5,s*27,s*22);
                Plate(P(s*.121f,.086f,.26f),.181f,.038f,.032f,Venom,5,s*27,s*22);
                Plate(P(s*.155f,.141f,.216f),.227f,.07f,.109f,Patina,9,s*27,s*22);
                Rod(P(s*.178f,.177f,.058f),P(s*.355f,.31f,-.196f),.062f,.005f,Tusk);
                Rod(P(s*.21f,.04f,.02f),P(s*.365f,.076f,-.214f),.065f,.002f,Copper);
                for(int tooth=0;tooth<2;tooth++)
                {
                    float x=s*(.038f+.052f*tooth);
                    Rod(P(x,-.118f,.241f),P(x*.7f,-.213f,.298f),.024f,.002f,Tusk);
                }
                joint=s<0?2:3;
                Rod(P(0,0,0),P(s*.117f,-.093f,.117f),.093f,.068f,BlackShell);
                Rod(P(s*.096f,-.078f,.09f),P(s*.143f,-.058f,.251f),.084f,.052f,Copper);
                Rod(P(s*.144f,-.06f,.24f),P(s*.026f,.079f,.361f),.066f,.004f,Tusk);
                Rod(P(s*.147f,-.057f,.208f),P(s*.075f,-.118f,.288f),.028f,.003f,Venom);
            }
            for(int i=0;i<4;i++)
            {
                int s=i%2==0?-1:1;
                joint=4+i*3;
                Plate(P(0,0,.456f),.173f,.17f,1.02f,BlackShell,0,0,0,.73f);
                Plate(P(0,.038f,.5f),.205f,.139f,.705f,Jade,0,0,0,.72f);
                Plate(P(0,.112f,.368f),.047f,.013f,.298f,Venom);
                joint++;
                Plate(P(0,0,.422f),.165f,.171f,1.063f,BlackShell,0,0,0,.21f);
                Plate(P(0,.02f,.155f),.2f,.18f,.531f,Patina,0,0,0,.55f);
                Plate(P(0,.036f,.039f),.177f,.164f,.109f,Copper);
                Plate(P(0,.117f,.15f),.052f,.025f,.137f,Venom);
                Plate(P(0,0,.774f),.088f,.079f,.447f,Tusk,0,0,0,.31f);
                Rod(P(.04f*s,.012f,.254f),P(.148f*s,.09f,.038f),.048f,.002f,BlackShell);
                joint++;
                Plate(P(0,.015f,.054f),.085f,.072f,.193f,BlackShell,8,0,0,.18f);
            }
        }

        static readonly Color32 Ion = new Color32(45,228,255,255);
        static readonly Color32 Spark = new Color32(220,255,255,255);
        static readonly Color32 Wine = new Color32(106,25,61,132);
        static readonly Color32 Garnet = new Color32(177,43,69,132);

        // A parasitised maintenance crawler. Four supporting legs carry the
        // old utility frame and a much less symmetrical second pair of arms.
        void Crescent()
        {
            joint=0;
            Plate(P(0,0,-.076f),.578f,.391f,.945f,Void,7,0,0,.92f);
            for(int j=0;j<4;j++)
            {
                float z=.182f-.205f*j;
                float scale=1-.112f*j;
                float y=.15f-.029f*j;
                // The right side still has its original interlocking panels.
                Plate(P(.153f*scale,y,z),.42f*scale,.31f*scale,.285f,Metal,22,0,-15,.88f);
                Plate(P(.155f*scale,y+.045f,z),.406f*scale,.295f*scale,.235f,j==1?Gold:Enamel,22,0,-15,.83f);
                Plate(P(.209f*scale,y+.178f*scale,z),.181f*scale,.022f,.099f,Void,21,0,-15);
                for(int l=0;l<3;l++)
                    Plate(P((.141f+.043f*l)*scale,y+(.212f-.011f*l)*scale,z),.018f,.015f,.075f,l==2?Ion:Silver,21,0,-15);
                Plate(P(0,y+.142f,z),.072f,.095f,.22f,Metal,24);
                Plate(P(0,y+.193f,z),.032f,.012f,.149f,Ion,24);

                // Living half with ribbed gills, a luminous seam and backward horns.
                Plate(P(-.161f*scale,y,z),.426f*scale,.32f*scale,.275f,Wine,26,-6,25,.73f);
                Plate(P(-.161f*scale,y+.046f,z),.397f*scale,.285f*scale,.207f,Garnet,26,-6,25,.68f);
                Rod(P(-.105f*scale,y+.132f,z),P(-.212f*scale,y+.422f*scale,z-.251f),.084f,.002f,BlackShell);
                Rod(P(-.132f*scale,y+.206f*scale,z-.041f),P(-.18f*scale,y+.342f*scale,z-.147f),.032f,.006f,Arc);
                Rod(P(-.246f*scale,y+.118f,z+.038f),P(-.4f*scale,y-.056f,z-.102f),.031f,.009f,Hot);
            }
            Rod(P(0,-.042f,-.41f),P(-.04f,.116f,-.832f),.179f,.048f,Wine);
            Rod(P(-.04f,.116f,-.82f),P(.018f,.28f,-.954f),.066f,.005f,Tusk);
            Plate(P(.145f,.037f,-.46f),.143f,.196f,.159f,Metal,-13);
            Plate(P(.145f,.044f,-.541f),.11f,.141f,.021f,Void,-13);
            for(int j=0;j<3;j++)
                Plate(P(.145f,.006f+j*.036f,-.565f+j*.008f),.067f,.012f,.023f,Ion,-13);

            joint=1;
            Plate(P(0,.026f,.047f),.473f,.391f,.346f,BlackShell,-4,0,0,.78f);
            Plate(P(.096f,.133f,.057f),.305f,.216f,.329f,Metal,10,7,-17,.78f);
            Plate(P(.122f,.188f,.085f),.295f,.133f,.309f,Enamel,13,7,-17,.77f);
            Plate(P(.137f,.209f,.122f),.067f,.093f,.267f,Gold,13,7,-17);
            // Oblique brow and a split vertical iris read even at phone scale.
            Rod(P(.076f,.042f,.131f),P(.076f,.042f,.237f),.191f,.174f,Silver);
            Rod(P(.076f,.042f,.237f),P(.076f,.042f,.269f),.169f,.162f,Void);
            Rod(P(.076f,.042f,.269f),P(.076f,.042f,.285f),.131f,.123f,Ion);
            Rod(P(.076f,.042f,.285f),P(.076f,.042f,.295f),.087f,.079f,Spark);
            Plate(P(.076f,.042f,.302f),.053f,.219f,.021f,Void,0,0,-6,.62f);
            Plate(P(.068f,.067f,.314f),.016f,.076f,.008f,Arc,0,0,-6);
            Plate(P(.109f,.179f,.244f),.37f,.101f,.165f,Metal,8,2,18,.66f);
            Plate(P(.111f,.206f,.251f),.381f,.067f,.168f,Enamel,8,2,18,.71f);
            Plate(P(.117f,.178f,.331f),.226f,.017f,.018f,Gold,8,2,18);
            Plate(P(-.116f,.093f,.159f),.201f,.218f,.218f,Wine,8,-17,32,.74f);
            for(int i=0;i<3;i++)
            {
                float y=.165f-.058f*i;
                Plate(P(-.162f,y,.256f),.173f,.052f,.036f,BlackShell,5,-21,-28);
                Plate(P(-.162f,y,.276f),.144f,.029f,.029f,Arc,5,-21,-28);
                Rod(P(-.138f-.038f*i,y+.035f,.09f),P(-.312f-.036f*i,y+.252f-.046f*i,-.192f),.054f,.006f,i==0?Tusk:Garnet);
            }
            for (int i=0;i<2;i++)
            {
                int s=i==0?-1:1;
                joint=2+i;
                Rod(Vector3.zero,P(s*.058f,-.102f,.136f),.085f,.06f,i==0?Garnet:Metal);
                Rod(P(s*.058f,-.102f,.136f),P(-s*.061f,-.011f,.28f),.068f,.004f,i==0?Tusk:Enamel);
                Rod(P(s*.078f,-.069f,.122f),P(s*.126f,-.123f,.183f),.026f,.002f,i==0?Arc:Ion);
            }
            for(int i=0;i<4;i++)
            {
                bool metal=i%2==1;
                int s=metal?1:-1;
                joint=4+3*i;
                Plate(P(0,0,.49f),.153f,.175f,1.05f,metal?Void:BlackShell,0,0,0,.72f);
                Plate(P(0,.044f,.53f),.209f,.145f,.798f,metal?Enamel:Garnet,0,0,0,.71f);
                Plate(P(0,.118f,.421f),.052f,.014f,.316f,metal?Gold:Hot);
                joint++;
                Plate(P(0,0,.458f),.154f,.146f,1.038f,metal?Metal:Wine,0,0,0,.31f);
                Plate(P(0,.029f,.216f),.176f,.182f,.568f,metal?Gold:Garnet,0,0,0,.61f);
                Plate(P(0,.106f,.182f),.093f,.041f,.228f,Void);
                Plate(P(0,.132f,.182f),.048f,.018f,.14f,metal?Ion:Arc);
                if (metal)
                {
                    Rod(P(-.114f,0,.157f),P(.114f,0,.157f),.092f,.092f,Silver);
                    Rod(P(.11f,0,.157f),P(.13f,0,.157f),.065f,.051f,Void);
                    Rod(P(.072f,.036f,.34f),P(.044f,.03f,.812f),.021f,.017f,Silver);
                }
                else
                {
                    Rod(P(-.045f,.021f,.27f),P(-.18f,.073f,-.071f),.064f,.004f,Tusk);
                    Rod(P(-.052f,.01f,.412f),P(-.154f,.013f,.283f),.043f,.002f,BlackShell);
                }
                joint++;
                Plate(P(0,.034f,.037f),.13f,.095f,.167f,metal?Metal:Wine,6,0,0,.53f);
                for(int j=-1;j<=1;j+=2)
                    Rod(P(j*.026f,.049f,.052f),P(j*.068f,-.009f,.159f),.032f,.003f,metal?Silver:Tusk);
            }
            // Upper limb and wrist on the fleshy side. Three opposing talons.
            joint=16;
            Plate(P(0,0,.441f),.231f,.204f,1.161f,Wine,0,0,0,.6f);
            Rod(P(-.076f,.048f,.174f),P(-.151f,.241f,-.085f),.068f,.006f,Garnet);
            Plate(P(0,.093f,.493f),.051f,.034f,.64f,Arc);
            joint=17;
            Plate(P(0,0,.154f),.183f,.196f,.469f,Garnet,0,0,0,.67f);
            Plate(P(0,.069f,.172f),.151f,.115f,.411f,Wine,0,0,0,.51f);
            for(int j=-1;j<=1;j++)
            {
                float x=.102f*j;
                Vector3 p=P(x,.031f,.489f-.09f*Mathf.Abs(j));
                Rod(P(x*.5f,0,.298f),p,.06f,.045f,BlackShell);
                Rod(p,p+P(-x*.63f,-.113f,.171f),.047f,.003f,Tusk);
                Rod(P(x*.5f,.054f,.259f),p+P(0,.041f,0),.026f,.009f,Arc);
            }
            joint=18;
            Plate(P(0,0,.423f),.209f,.211f,1.241f,Void,0,0,0,.75f);
            Plate(P(0,.023f,.18f),.31f,.289f,.815f,Enamel,0,0,0,.75f);
            Plate(P(0,.169f,.201f),.085f,.021f,.611f,Gold);
            for(int j=-1;j<=1;j+=2)Rod(P(.097f*j,0,.28f),P(.083f*j,0,1.026f),.04f,.025f,Silver);
            joint=19;
            Rod(P(-.125f,0,0),P(.125f,0,0),.125f,.125f,Metal);
            Rod(P(.124f,0,0),P(.141f,0,0),.091f,.081f,Gold);
            Rod(P(.141f,0,0),P(.151f,0,0),.063f,.059f,Ion);
            Plate(P(0,0,.186f),.228f,.149f,.359f,Metal,0,0,0,.86f);
            Plate(P(0,.043f,.158f),.244f,.107f,.216f,Enamel,0,0,0,.83f);
            Plate(P(0,.094f,.164f),.062f,.019f,.198f,Void);
            for(int j=0;j<3;j++)Plate(P(0,.106f,.104f+j*.05f),.046f,.011f,.027f,Ion);
            Plate(P(0,0,.311f),.263f,.142f,.07f,Gold);
            for(int s=-1;s<=1;s+=2)
            {
                Rod(P(.103f*s,.049f,.103f),P(.154f*s,.049f,.331f),.044f,.031f,Void);
                Rod(P(.124f*s,.078f,.16f),P(.157f*s,.077f,.322f),.018f,.012f,Ion);
                Rod(P(.154f*s,.049f,.329f),P(.154f*s,.049f,.358f),.031f,.023f,Spark);
            }
            CrescentEdge();
        }

        void CrescentEdge()
        {
            // A faceted arc with a continuous luminous inner rim, viewed
            // from either above (tactical camera) or below (eye level).
            Vector3 At(float t,float span,float rise)
            {
                float a=t*Mathf.PI;
                Vector3 line=P(.143f*Mathf.Sin(a)-.38f*t*t,.046f*Mathf.Sin(a),.31f+.601f*t);
                Vector3 edge=P(.601f,0,.76f*t-.143f*Mathf.PI*Mathf.Cos(a)).normalized;
                float width=.114f*(1-.985f*t*t);
                return line+edge*(width*span)+Vector3.up*(width*rise);
            }
            const int slices=12;
            for(int i=0;i<slices;i++)
            {
                float a=(float)i/slices,b=(i+1f)/slices;
                void Strip(float u,float y,float v,float h,Color32 paint) =>
                    Band(At(a,u,y),At(b,u,y),At(b,v,h),At(a,v,h),paint);
                Strip(-1,0,-.55f,.26f,Spark);
                Strip(-.55f,.26f,.25f,.58f,Ion);
                Strip(.25f,.58f,1,.22f,i%4==0?Gold:Silver);
                Strip(1,.22f,1,-.22f,Void);
                Strip(1,-.22f,.25f,-.58f,Metal);
                Strip(.25f,-.58f,-.55f,-.26f,Ion);
                Strip(-.55f,-.26f,-1,0,Spark);
            }
        }

        void Walker()
        {
            joint=0;
            Plate(P(0,-.269f,0),.578f,.252f,.439f,Metal,0,0,0,.89f);
            Plate(P(0,-.244f,.1f),.57f,.155f,.32f,Rust);
            for(int k=0;k<4;k++)
                Plate(P(0,-.177f+k*.072f,0),.365f+k*.046f,.059f,.367f,k%2==1?Metal:Void);
            Plate(P(0,.264f,-.056f),.864f,.649f,.536f,Void,2,0,0,.86f);
            Plate(P(0,.276f,-.276f),.672f,.604f,.302f,Metal);
            Plate(P(0,.293f,-.423f),.486f,.391f,.048f,Rust);
            for(int i=0;i<5;i++)
                Plate(P(0,.14f+.071f*i,-.45f),.373f,.032f,.037f,i==3?Arc:Void);
            for(int s=-1;s<=1;s+=2)
            {
                Plate(P(s*.246f,.391f,.14f),.39f,.373f,.331f,Gold,-7,s*12,s*14,.81f);
                Plate(P(s*.296f,.508f,.189f),.225f,.072f,.272f,Enamel,-7,s*12,s*14);
                Plate(P(s*.264f,.143f,.125f),.215f,.202f,.292f,Rust,15,s*16,-s*17);
                Plate(P(s*.298f,.332f,.284f),.077f,.033f,.038f,Void,0,12*s,14*s);
                Rod(P(s*.25f,.506f,-.273f),P(s*.295f,.849f,-.304f),.118f,.085f,Metal);
                Rod(P(s*.284f,.766f,-.298f),P(s*.289f,.793f,-.3f),.099f,.097f,Arc);
                Rod(P(s*.295f,.844f,-.304f),P(s*.296f,.861f,-.305f),.074f,.069f,Void);
                for(int j=0;j<3;j++)
                    Plate(P(s*(.139f+.064f*j),-.269f,.269f),.037f,.098f,.025f,Void,0,0,-21);
            }
            // Recessed reactor cage on the front and an independent crown slit above.
            Rod(P(0,.271f,.15f),P(0,.271f,.329f),.254f,.223f,Metal);
            Rod(P(0,.271f,.326f),P(0,.271f,.344f),.195f,.181f,Void);
            Rod(P(0,.271f,.344f),P(0,.271f,.36f),.149f,.134f,Arc);
            Rod(P(0,.271f,.36f),P(0,.271f,.371f),.089f,.075f,Hot);
            for(int j=-1;j<=1;j++)
                Plate(P(j*.105f,.271f,.375f),.022f,.322f,.022f,Void);

            joint=1;
            Plate(P(0,0,0),.425f,.38f,.381f,Metal,-6,0,0,.85f);
            Plate(P(0,.118f,.051f),.455f,.19f,.403f,Gold,3,0,0,.84f);
            Plate(P(0,.028f,.196f),.399f,.12f,.079f,Void);
            Plate(P(0,.028f,.236f),.276f,.045f,.017f,Arc);
            Plate(P(.029f,.029f,.248f),.071f,.058f,.013f,Hot);
            Plate(P(0,.217f,.087f),.19f,.019f,.05f,Arc);
            Plate(P(0,-.104f,.17f),.249f,.144f,.137f,Rust,12);
            for(int j=-1;j<=1;j++)
                Plate(P(j*.047f,-.101f,.241f),.026f,.084f,.02f,Void,12);
            for(int i=0;i<2;i++)
            {
                int side=i==0?-1:1;
                joint=2+5*i;
                Plate(P(0,0,.458f),.21f,.244f,1.01f,Metal);
                Plate(P(0,.088f,.46f),.259f,.168f,.648f,Rust,0,0,0,.86f);
                Plate(P(0,.187f,.475f),.172f,.038f,.244f,Void);
                joint++;
                Plate(P(0,0,.424f),.252f,.281f,1.071f,Void,0,0,0,.76f);
                Plate(P(0,.088f,.409f),.319f,.216f,.857f,Gold,0,0,0,.65f);
                Plate(P(0,.161f,.035f),.306f,.136f,.395f,Metal);
                Plate(P(0,.205f,.073f),.192f,.057f,.172f,Enamel);
                Plate(P(0,.181f,.42f),.135f,.035f,.138f,Void);
                Rod(P(.128f*side,-.068f,.2f),P(.107f*side,-.068f,.829f),.049f,.042f,Silver);
                joint++;
                Plate(P(0,-.043f,.038f),.345f,.192f,.476f,Void);
                Plate(P(0,.026f,.1f),.349f,.175f,.343f,Metal,6);
                Plate(P(0,-.013f,.241f),.317f,.109f,.096f,Rust);
                for(int t=-1;t<=1;t++)
                    Plate(P(.085f*t,-.072f,.277f),.052f,.084f,.05f,Silver);
                joint++;
                Plate(P(0,-.214f,0),.223f,.52f,.244f,Metal,6);
                Plate(P(0,.013f,0),.391f,.364f,.496f,Void,0,0,-side*7);
                Plate(P(0,.074f,0),.418f,.295f,.508f,i==0?Gold:Violet,0,0,-side*7,.86f);
                Plate(P(0,.202f,.02f),.31f,.067f,.39f,i==0?Enamel:Plum,0,0,-side*7);
                for(int tile=-1;tile<=1;tile++)
                    Plate(P(tile*.07f,.052f,.255f),.042f,.129f,.015f,i==0?Void:Arc,0,0,-24);
                if (i==1)
                    for(int t=0;t<3;t++)
                    {
                        float z=t*.121f-.12f;
                        Rod(P(.019f,.164f,z),P(.13f,.423f-.052f*t,z-.121f),.089f,.006f,Plum);
                        Rod(P(.089f,.19f,z),P(.062f,.29f,z-.062f),.026f,.006f,Arc);
                    }
                joint++;
                Plate(P(0,-.188f,0),.265f,.488f,.266f,Metal,-5);
                Plate(P(0,-.202f,.098f),.318f,.39f,.274f,i==0?Gold:Violet,-11,0,0,.84f);
                Plate(P(0,-.231f,.229f),.169f,.226f,.034f,Void,-11);
                for(int j=0;j<3;j++)Plate(P(0,-.161f-j*.058f,.233f+j*.013f),.097f,.026f,.031f,Arc,-11);
                if(i==1)
                {
                    Rod(P(.046f,.05f,0),P(.145f,-.271f,.057f),.099f,.056f,Plum);
                    Rod(P(.145f,-.271f,.057f),P(.124f,-.486f,.247f),.074f,.002f,Violet);
                }
                for(int j=-1;j<=1;j++)
                {
                    float x=j*.086f;
                    Rod(P(x,-.387f,.04f),P(x,-.535f,.112f),.049f,.036f,i==0?Silver:Plum);
                    Rod(P(x,-.535f,.112f),P(x,-.581f,.184f),.037f,.002f,i==0?Metal:Hot);
                }
            }
        }

        public Mesh Assemble(bool elite, bool hybrid)
        {
            if (elite) Walker(); else if (hybrid) Crescent(); else Stalker();
            if(hybrid)
            {
                // Bake handedness once, preserving positive joint scales and
                // outward normals in both the live rig and its fallen copy.
                for(int i=0;i<coords.Count;i++)
                {
                    Vector3 p=coords[i];
                    p.x=-p.x;
                    coords[i]=p;
                }
                for(int i=0;i<indices.Count;i+=3)
                {
                    int old=indices[i];
                    indices[i]=indices[i+1];
                    indices[i+1]=old;
                }
            }
            var mesh=new Mesh{name=elite?"Security frame / breached":hybrid?"Stalker / crescent":"Stalker / symbiote"};
            var bind=new Matrix4x4[JointCount(elite,hybrid)];
            for(int i=0;i<bind.Length;i++)bind[i]=Matrix4x4.identity;
            mesh.SetVertices(coords);
            mesh.SetColors(colors);
            mesh.SetUVs(0,coords);
            mesh.SetTriangles(indices,0);
            mesh.bindposes=bind;
            mesh.boneWeights=weights.ToArray();
            mesh.RecalculateNormals();
            // BakeMesh needs CPU access once per species, even off camera.
            mesh.UploadMeshData(false);
            return mesh;
        }
    }
}
}
