namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

// Only a visual child. All combat, motion and collision stay on the enemy root.
[DisallowMultipleComponent]
public sealed class RegentVisual : MonoBehaviour
{
    static readonly int Signal = Shader.PropertyToID("_RegentSignal");
    static readonly int Motion = Shader.PropertyToID("_RegentMotion");
    static readonly int Reflection = Shader.PropertyToID("_RegentPool");
    static readonly int Stride = Shader.PropertyToID("_RegentStride");
    static readonly int Action = Shader.PropertyToID("_RegentAction");
    static readonly int Exposure = Shader.PropertyToID("_RegentExposure");
    int mode;
    Vector3 previous;
    Vector2 heading;
    float cycle, gait, wheel, rushLean, heartReveal;
    EnemyMovement motor;
    EnemyHealth health;
    EnemyAttack attack;
    MeshRenderer capsule;
    Transform rig, pool;
    Material shell, reflection;
    Mesh body, patch;
    Quaternion facing;
    float previousHP, lastHit = -10, fallenAt = -1, phase, clock;
    bool aligned, wasVisible;

    void Awake()
    {
        motor = GetComponent<EnemyMovement>();
        health = GetComponent<EnemyHealth>();
        attack = GetComponent<EnemyAttack>();
        capsule = GetComponent<MeshRenderer>();
        var shader = Resources.Load<Shader>("FrontierRegent");
        if (!health || !motor || !attack || !shader || !shader.isSupported)
        {
            enabled = false;
            return;
        }
        previousHP = health.CurrentHealth;
        facing = transform.rotation;
        shell = new Material(shader) {name="Regent / eclipse"};
        shell.SetTexture("_Wear",Resources.Load<Texture2D>("DuneMetalWear"));
        previous=transform.position;
        body = new Carapace().Build();
        rig = AddPart("Regent • corrupted crown",body,shell);
        if (capsule) { wasVisible = capsule.enabled; capsule.enabled = false; }

        var floor = Resources.Load<Shader>("RegentPool");
        if (floor && floor.isSupported)
        {
            reflection = new Material(floor) {name="Regent / ground wash"};
            patch = new Mesh {name="Regent contact"};
            patch.vertices = new [] {new Vector3(-1,0,-1),new Vector3(-1,0,1),
                new Vector3(1,0,1),new Vector3(1,0,-1)};
            patch.triangles = new [] {0,1,2,0,2,3};
            patch.UploadMeshData(true);
            pool = AddPart("Shadow",patch,reflection);
            pool.localScale = new Vector3(4.2f,1,4.2f);
            pool.localPosition = Vector3.down*.978f;
        }
    }

    Transform AddPart(string label, Mesh mesh, Material material)
    {
        var o = new GameObject(label,typeof(MeshFilter),typeof(MeshRenderer));
        o.layer = gameObject.layer;
        o.transform.SetParent(transform,false);
        o.GetComponent<MeshFilter>().sharedMesh = mesh;
        var r = o.GetComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.receiveShadows = false;
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.lightProbeUsage = LightProbeUsage.Off;
        r.reflectionProbeUsage = ReflectionProbeUsage.Off;
        return o.transform;
    }

    void LateUpdate()
    {
        if (!rig || !health) return;
        if (!health.IsDead && motor.RestingFarAway) return;
        float dt = Time.deltaTime;
        float now = Time.time;
        if (health.CurrentHealth < previousHP && now-lastHit>=.34f) lastHit = now;
        previousHP = health.CurrentHealth;
        float hp = previousHP / Mathf.Max(1f,health.maxHealth);
        float hit = .65f*Mathf.Clamp01(1-(now-lastHit)*6);
        float charge = health.IsDead ? 0 : attack.Charge;
        float strike = Mathf.Clamp01(1-(now-attack.LastStrikeTime)*2.65f);
        phase = Mathf.MoveTowards(phase, hp<=1f/3?1f:hp<=2f/3?.5f:0f, dt*2);
        if (health.IsDead && fallenAt < 0) fallenAt = now;
        float age = fallenAt < 0 ? 0 : now - fallenAt;
        // Descent pauses simulation after 420 ms. Finish before the fade.
        float down = Mathf.SmoothStep(0,1,age/.34f);
        clock += dt * (1 + phase*.63f) * (1-down);
        if (!health.IsDead && motor.target)
        {
            // The scout can step out of a committed telegraph. Keep the muzzle
            // on the marked direction and preserve it as the rush passes the mark.
            Vector3 look = (charge>0 || strike>.83f ? attack.Aim : motor.target.position) - transform.position;
            if(attack.Rushing) look = facing*Vector3.forward;
            look.y = 0;
            if (look.sqrMagnitude > .0001f)
            {
                var wanted = Quaternion.LookRotation(look);
                facing = aligned ? Quaternion.Slerp(facing,wanted,1-Mathf.Exp(-dt*9)) : wanted;
                aligned = true;
            }
        }
        // Feed actual travelled distance rather than world time into the four feet.
        // The feet settle when translation stops.
        Vector3 delta=transform.position-previous;
        previous=transform.position;
        delta.y=0;
        var local=Quaternion.Inverse(facing)*delta;
        float step=Mathf.Min(local.magnitude,.45f);
        float speed=dt>0?step/dt:0;
        float blend=1-Mathf.Exp(-dt*12f);
        if(step>.0001f)
        {
            heading=Vector2.Lerp(heading,new Vector2(local.x,local.z)/local.magnitude,blend);
            cycle=(cycle+step*3.84f)%(2*Mathf.PI);
        }
        gait=Mathf.Lerp(gait,Mathf.Clamp01(speed*.58f),blend);
        // Keep the previous tell for follow-through if the combat state resets
        // on the exact update where the action commits.
        if (charge>0) mode=attack.IsRush?2:attack.IsVolley?1:0;
        float ageOfBlow=now-attack.LastStrikeTime;
        float recovery=1-Mathf.SmoothStep(0,1,(ageOfBlow-.055f)/.46f);
        float windup=Mathf.SmoothStep(0,1,charge/.54f);
        float drop=Mathf.SmoothStep(0,1,(charge-.765f)/.235f);
        float lift=mode==0?windup*(1-drop):0;
        float slam=mode==0?Mathf.Max(drop,recovery):0;
        float volley=mode==1?Mathf.Max(windup,recovery):0;
        rushLean=Mathf.MoveTowards(rushLean,attack.Rushing ? 1f : 0f,dt*4.4f);
        float rush=mode==2?Mathf.Max(windup,Mathf.Max(recovery,rushLean)):0;
        // Keep the flywheel in motion between attacks. A reset would pop the teeth.
        wheel=(wheel+dt*(.44f+charge*charge*5.6f+phase*1.35f))%(Mathf.PI*2);
        rig.rotation = motor.Recoil>0 ? facing*Quaternion.Euler(-24*motor.Recoil,0,0) : facing;
        if (pool) pool.rotation = facing;
        shell.SetVector(Signal,new Vector4(charge,hit,down,phase));
        shell.SetVector(Motion,new Vector4(clock,strike,Mathf.Sin(clock*2.7f),wheel));
        shell.SetVector(Stride,new Vector4(cycle,gait,heading.x,heading.y));
        shell.SetVector(Action,new Vector4(lift,slam,volley,rush));
        heartReveal=Mathf.MoveTowards(heartReveal,!health.IsDead && attack.Exposed?1:0,dt*6.4f);
        shell.SetFloat(Exposure,heartReveal);
        float wave=mode==0 ? Mathf.Clamp01(ageOfBlow/.57f) : 1;
        if (reflection) reflection.SetVector(Reflection,new Vector4(charge,hit,down,wave));
        if (down >= 1)
        {
            enabled = false;
            FallenEnemy.Settle(health, EnemyRole.Regent, rig.GetComponent<MeshRenderer>(), Signal);
        }
    }

    void OnDestroy()
    {
        if (rig && capsule) capsule.enabled = wasVisible;
        if (rig) Destroy(rig.gameObject);
        if (pool) Destroy(pool.gameObject);
        if (body) Destroy(body);
        if (patch) Destroy(patch);
        if (reflection) Destroy(reflection);
        if (shell) Destroy(shell);
    }

    // One static mesh. UV.x selects a rigid joint or a soft appendage, UV.y
    // stores distance along a chain for waves travelling from root to tip.
    sealed class Carapace
    {
        static readonly Color32 Steel = new Color32(57,66,79,0);
        static readonly Color32 Titanium = new Color32(163,169,174,10);
        static readonly Color32 Void = new Color32(17,19,30,0);
        static readonly Color32 Iron = new Color32(75,84,108,0);
        static readonly Color32 Bronze = new Color32(142,78,36,42);
        static readonly Color32 Gold = new Color32(222,159,74,42);
        static readonly Color32 Pearl = new Color32(224,191,139,42);
        static readonly Color32 Shell = new Color32(31,37,56,95);
        static readonly Color32 Scale = new Color32(43,54,76,95);
        static readonly Color32 Wine = new Color32(116,28,58,95);
        static readonly Color32 Blood = new Color32(255,47,19,158);
        static readonly Color32 Fire = new Color32(255,86,13,196);
        static readonly Color32 Star = new Color32(255,206,117,238);
        readonly List<Vector3> pos = new List<Vector3>(12288);
        readonly List<Vector2> joint = new List<Vector2>(12288);
        readonly List<Color32> tint = new List<Color32>(12288);
        readonly List<int> tri = new List<int>(65536);

        void Add(Vector3 p,Color32 paint,int bone,float t)
        {
            pos.Add(p);
            joint.Add(new Vector2(bone,t));
            tint.Add(paint);
        }

        void Quad(int a,int b,int c,int d)
        {
            tri.Add(a); tri.Add(b); tri.Add(c);
            tri.Add(a); tri.Add(c); tri.Add(d);
        }

        // Parallel transport keeps the cross section continuous around a curled claw.
        void Spine(int bone,Color32 color,int sides,params (float x,float y,float z,float r)[] knots)
        {
            Vector3 P(int j) => new Vector3(knots[j].x,knots[j].y,knots[j].z);
            Vector3 last = (P(1)-P(0)).normalized;
            Quaternion frame = Quaternion.FromToRotation(Vector3.forward,last);
            for (int j=0;j<knots.Length;j++)
            {
                Vector3 p=P(j);
                Vector3 tangent = (P(Mathf.Min(knots.Length-1,j+1))-P(Mathf.Max(0,j-1))).normalized;
                frame=Quaternion.FromToRotation(last,tangent)*frame;
                last=tangent;
                var x=frame*Vector3.right*knots[j].r;
                var y=frame*Vector3.up*knots[j].r;
                int at=pos.Count;
                for(int k=0;k<sides;k++)
                {
                    float a=2*Mathf.PI*k/sides;
                    Add(p+x*Mathf.Cos(a)+y*Mathf.Sin(a),color,bone,(float)j/(knots.Length-1));
                    if(j==0) continue;
                    int u=at+k,v=at+(k+1)%sides;
                    Quad(u-sides,v-sides,v,u);
                }
                if(j!=0 && j!=knots.Length-1) continue;
                for(int k=1;k<sides-1;k++)
                {
                    tri.Add(at);
                    tri.Add(at+k+(j==0?1:0));
                    tri.Add(at+k+(j==0?0:1));
                }
            }
        }

        // Domed ring segments sit on a concave mechanical collar.
        void Arc(int bone,Color32 paint,float y,float r,float z,float r2,float z2,
            int count=32,float start=0,float end=360)
        {
            for(int j=0;j<=count;j++)
            {
                float a=Mathf.Lerp(start,end,j/(float)count)*Mathf.Deg2Rad;
                float sn=Mathf.Sin(a),cs=Mathf.Cos(a);
                int n=pos.Count;
                Add(new Vector3(cs*r,y+sn*r,z),paint,bone,0);
                Add(new Vector3(cs*r2,y+sn*r2,z2),paint,bone,0);
                if(j>0) Quad(n-2,n,n+1,n-1);
            }
        }

        void Heart()
        {
            const float y=.30f;
            Arc(0,Void,y,.53f,.36f,.81f,.65f);
            Arc(0,Iron,y,.81f,.65f,.73f,.83f);
            Arc(0,Gold,y,.73f,.83f,.68f,.84f);
            Arc(0,Void,y,.68f,.84f,.45f,.85f);
            for(int j=0;j<12;j++)
            {
                float a=j*30+2;
                Arc(4,j%3==0?Gold:Bronze,y,.688f,.853f,.605f,.899f,4,a,a+26);
                Arc(4,Iron,y,.605f,.899f,.55f,.865f,4,a,a+26);
                Arc(4,Fire,y,.577f,.898f,.555f,.901f,3,a,a+17);
                Arc(4,j%3==0?Star:Blood,y,.649f,.884f,.618f,.903f,2,a+7,a+19);
            }
            Arc(0,Blood,y,.536f,.862f,.49f,.885f);
            Arc(0,Iron,y,.49f,.885f,.426f,.921f);
            Arc(0,Void,y,.426f,.921f,.37f,.93f);
            Arc(0,Blood,y,.37f,.93f,.30f,1.08f);
            Arc(0,Fire,y,.30f,1.08f,.19f,1.16f);
            Arc(0,Star,y,.19f,1.16f,.008f,1.195f);
            Spine(0,Void,8,(0,-.013f,1.104f,.008f),(0,y,1.173f,.065f),(0,.613f,1.104f,.008f));
        }

        void Crown(int s)
        {
            // Split cheek guards swivel clear of the command core when
            // a deck strike misses. Sweep travel is driven by the shader.
            int cheek=15*s;
            Vector3 p=new Vector3(.69f*s,.925f,.674f);
            Vector3 tip=new Vector3(.368f*s,.188f,1.158f);
            Plate(cheek,Shell,s,p,tip,.176f,.117f);
            Plate(cheek,Gold,s,p+Vector3.forward*.106f,tip+Vector3.forward*.052f,.082f,.043f);
            Spine(cheek,Star,7,(.721f*s,.82f,.89f,.018f),(.59f*s,.539f,1.116f,.041f),
                (.42f*s,.196f,1.253f,.008f));
            // Broken orbital diadem behind the upper silhouette.
            for(int i=0;i<5;i++)
            {
                float a=8+i*14;
                if(s<0) a=180-a-12;
                Arc(0,Bronze,1.48f,2.16f,-.89f,2.05f,-.8f,5,a,a+12);
                Arc(0,Gold,1.48f,2.05f,-.8f,2.01f,-.81f,5,a,a+12);
                Arc(0,Iron,1.48f,2.01f,-.81f,1.83f,-.85f,5,a,a+12);
                Arc(0,Fire,1.48f,1.955f,-.797f,1.91f,-.797f,5,a+1,a+10);
            }
            // Tall angular horns and a second pair of damaged gold sheaths.
            Spine(0,Shell,10,(.3f*s,1.64f,-.12f,.4f),(.68f*s,2.31f,-.16f,.44f),
                (.91f*s,2.91f,-.3f,.30f),(.83f*s,3.54f,-.41f,.15f),(.48f*s,4.07f,-.36f,.008f));
            Spine(0,Gold,8,(.52f*s,2.24f,.15f,.135f),(.83f*s,2.9f,-.015f,.13f),
                (.79f*s,3.53f,-.26f,.071f),(.48f*s,4.07f,-.35f,.004f));
            Spine(0,Blood,6,(.47f*s,2.5f,.14f,.041f),(.68f*s,2.94f,-.025f,.034f),(.7f*s,3.34f,-.19f,.01f));
            // Multiple swept eye slits between cheek plates.
            for(int j=0;j<3;j++)
            {
                float y=1.48f+j*.19f;
                Spine(0,j==2?Bronze:Scale,8,(.13f*s,y,.74f,.067f),(.48f*s,y+.13f,.64f,.166f),
                    (.83f*s,y+.31f,.32f,.107f),(1.05f*s,y+.44f,.14f,.006f));
                Spine(0,j==2?Fire:Blood,6,(.16f*s,y-.046f,.798f,.016f),(.37f*s,y+.034f,.818f,.047f),
                    (.57f*s,y+.097f,.756f,.013f));
            }
            // Hooked lower jaws separate during the telegraph.
            int jaw=2*s;
            Spine(jaw,Gold,9,(.52f*s,1.68f,.47f,.17f),(.58f*s,1.42f,.77f,.156f),
                (.38f*s,1.14f,1.02f,.107f),(.128f*s,.998f,1.16f,.008f));
            Spine(jaw,Void,7,(.59f*s,1.57f,.67f,.14f),(.54f*s,1.35f,.93f,.095f),(.33f*s,1.139f,1.082f,.011f));
            for(int j=0;j<3;j++)
                Spine(jaw,Pearl,6,((.13f+j*.086f)*s,1.455f,.78f,.054f),
                    ((.085f+j*.074f)*s,1.28f-.079f*j,.955f,.004f));
        }

        void Arms(int s)
        {
            // Light leaks through flexing joints underneath the overlapping plates.
            Spine(0,Void,10,(.59f*s,1.14f,-.21f,.45f),(1.15f*s,1.43f,-.19f,.43f),
                (1.45f*s,1.38f,-.11f,.22f));
            Spine(s,Wine,9,(1.13f*s,1.46f,-.17f,.36f),(1.62f*s,1.25f,.18f,.31f),
                (1.99f*s,.91f,.41f,.275f),(2.14f*s,.36f,.81f,.25f));
            Spine(s,Blood,6,(1.32f*s,1.55f,.13f,.043f),(1.62f*s,1.24f,.474f,.06f),
                (1.985f*s,.88f,.688f,.045f));
            for(int j=0;j<3;j++)
            {
                float y=1.48f-j*.225f;
                float x=1.12f+j*.244f;
                float z=-.21f+j*.23f;
                Spine(s,j==1?Scale:Shell,9,((x-.27f)*s,y,z,.27f),(x*s,y+.18f,z,.465f-.05f*j),
                    ((x+.44f)*s,y+.43f,z-.21f,.28f-j*.03f),
                    ((x+.88f)*s,y+.72f,z-.32f,.009f));
                Spine(s,j==1?Bronze:Gold,7,((x-.23f)*s,y+.08f,z+.31f,.05f),
                    ((x+.13f)*s,y+.20f,z+.418f-.045f*j,.092f),
                    ((x+.56f)*s,y+.51f,z-.026f,.047f),((x+.86f)*s,y+.714f,z-.315f,.006f));
                Spine(s,j==1?Fire:Blood,6,((x-.12f)*s,y+.045f,z+.366f,.028f),
                    ((x+.16f)*s,y+.084f,z+.40f-.046f*j,.044f),
                    ((x+.36f)*s,y+.27f,z+.187f,.007f));
            }

            // Black mineral bracers, cut by inset seams and hooked spines.
            Spine(7*s,Iron,10,(1.89f*s,1.02f,.361f,.3f),(2.058f*s,.784f,.55f,.38f),
                (2.12f*s,.29f,.95f,.305f),(2.072f*s,.158f,1.05f,.24f));
            for(int j=0;j<3;j++)
            {
                float x=2.025f+j*.046f,y=.714f-.176f*j,z=.642f+j*.148f;
                Spine(7*s,j==2?Bronze:Shell,9,((x-.21f)*s,y,z,.189f),
                    ((x+.107f)*s,y+.095f,z+.038f,.369f-.022f*j),
                    ((x+.34f)*s,y+.235f,z-.093f,.224f),((x+.53f)*s,y+.46f,z-.19f,.007f));
                Spine(7*s,j==2?Gold:Fire,6,((x-.078f)*s,y+.114f,z+.33f,.027f),
                    ((x+.154f)*s,y+.178f,z+.397f-.018f*j,.04f),
                    ((x+.358f)*s,y+.258f,z+.151f,.009f));
            }
            // Curling fingers and an opposing ivory claw.
            Spine(7*s,Void,9,(2.14f*s,.31f,.91f,.214f),(2.065f*s,.126f,1.14f,.293f),
                (1.94f*s,-.035f,1.293f,.205f));
            for(int j=0;j<3;j++)
            {
                float x=1.835f+j*.216f;
                float y=-.315f-.085f*(1-Mathf.Abs(j-1));
                float z=1.44f-j*.127f;
                Spine(7*s,j==1?Bronze:Scale,7,(x*s,.129f,z-.242f,.101f),
                    ((x+.073f)*s,-.112f,z,.129f),((x+.023f)*s,y,z+.095f,.085f));
                Spine(7*s,j==1?Pearl:Gold,7,((x+.038f)*s,y+.041f,z+.088f,.094f),
                    ((x-.018f)*s,y-.098f,z+.127f,.074f),
                    ((x-.228f)*s,y-.269f,z+.116f,.005f));
            }
            Spine(7*s,Pearl,8,(1.923f*s,.142f,1.19f,.112f),(1.644f*s,.063f,1.294f,.101f),
                (1.502f*s,-.231f,1.331f,.006f));
        }

        void Legs(int s,bool rear)
        {
            int leg=(rear?6:5)*s;
            float x=rear?1.67f:1.26f;
            float z=rear?-1.12f:.426f;
            float foot=rear?-1.72f:.97f;
            float heel=foot+(rear?.32f:-.32f);
            Spine(leg,Void,9,(.41f*s,.143f,-.169f,.33f),(x*s,.286f,z,.275f),
                ((x-.093f)*s,-.465f,heel,.21f),((x+.093f)*s,-.79f,foot,.131f));
            Spine(leg,Scale,9,(.672f*s,.121f,-.133f,.259f),(x*s,.352f,z,.34f),
                ((x+.27f)*s,.692f,z-.031f,.155f),((x+.485f)*s,.886f,z-.084f,.007f));
            Spine(leg,Bronze,8,((x-.034f)*s,.391f,z,.338f),(x*s,.237f,z,.33f));
            Spine(leg,Shell,8,(x*s,.211f,z,.273f),((x-.047f)*s,-.123f,heel,.277f),
                ((x-.117f)*s,-.525f,heel,.173f));
            Spine(leg,Blood,6,(x*s,.161f,z+.27f,.036f),((x-.082f)*s,-.122f,heel+.27f,.038f),
                ((x-.164f)*s,-.357f,heel+.229f,.013f));
            Spine(leg,Gold,8,((x-.111f)*s,-.513f,heel,.183f),((x+.029f)*s,-.729f,foot,.184f),
                ((x+.207f)*s,-.939f,foot+.059f,.064f));
            for(int j=-1;j<=1;j++)
                Spine(leg,j==0?Pearl:Iron,6,((x+.035f)*s,-.727f,foot,.098f),
                    ((x+.124f+.13f*j)*s,-.807f,foot+.127f,.089f),
                    ((x+.132f+.209f*j)*s,-.995f,foot+.29f-.052f*Mathf.Abs(j),.008f));
        }

        void Tendrils(int s)
        {
            for(int j=0;j<4;j++)
            {
                // Infected dorsal nerves trail behind, clear of the main arm silhouette.
                float h=.45f+j*.62f;
                float reach=2.51f-.109f*j;
                float sweep=-.91f-j*.136f;
                for(int stripe=0;stripe<2;stripe++)
                {
                    float dz=stripe*.099f;
                    float r=stripe==0?.122f:.027f;
                    Spine(3*s,stripe==0?Wine:j%2==0?Blood:Fire,6,
                        (.43f*s,.70f+j*.23f,-.49f+dz,r*1.6f),
                        (1.09f*s,h-.20f,sweep+dz,r*1.36f),
                        (1.58f*s,h-.38f,sweep-.24f+dz,r),
                        (2.02f*s,h-.143f,sweep-.38f+dz,r*.88f),
                        (reach*s,h+.18f,sweep-.182f+dz*.7f,r*.67f),
                        ((reach+.105f)*s,h+.55f,sweep+.31f+dz*.6f,r*.52f),
                        ((reach-.047f)*s,h+.78f,sweep+.561f+dz*.5f,r*.39f),
                        ((reach-.298f)*s,h+.827f,sweep+.711f+dz*.1f,.005f));
                }
            }
        }


        // Hard faces have their own normals, contrasting with the soft organic shell.
        // Narrow ridges catch a second light along each edge of the armour.
        void Plate(int joint,Color32 paint,int side,Vector3 heel,Vector3 tip,float width,float rise)
        {
            var axis=(tip-heel).normalized;
            var span=Vector3.Cross(Vector3.forward,axis).normalized*width;
            var crest=Vector3.Lerp(heel,tip,.44f);
            var ridge=crest+Vector3.forward*rise;
            var back=crest-Vector3.forward*rise*.72f;
            Vector3 a=crest+span,b=crest-span;
            Facet(heel,b,ridge,paint);
            Facet(b,tip,ridge,paint);
            Facet(tip,a,ridge,paint);
            Facet(a,heel,ridge,paint);
            Facet(b,heel,back,Iron);
            Facet(tip,b,back,Iron);
            Facet(a,tip,back,Iron);
            Facet(heel,a,back,Iron);
            var trim=side>0?a:b;
            var high=Vector3.forward*.012f;
            Facet(ridge+high,tip+high,Vector3.Lerp(ridge,trim,.17f)+high,Gold,side<0);
            Facet(heel+high,ridge+high,Vector3.Lerp(ridge,trim,.17f)+high,Bronze,side<0);

            void Facet(Vector3 v0, Vector3 v1, Vector3 v2,Color32 c,bool flip=false)
            {
                int n=pos.Count;
                Add(v0,c,joint,0);
                Add(v1,c,joint,0);
                Add(v2,c,joint,0);
                tri.Add(n);tri.Add(n+(flip?2:1));tri.Add(n+(flip?1:2));
            }
        }

        void Pauldrons(int s)
        {
            Vector3 V(float x,float y,float z)=>new Vector3(s*x,y,z);
            int elbow=s*7;
            // Shoulder armour runs nearly the whole width of the creature.
            // A recessed servo hub is visible between the shoulder and lower talon.
            Spine(s,Void,12,(1.06f*s,1.58f,-.21f,.54f),(1.51f*s,1.63f,.03f,.622f),
                (2.12f*s,1.57f,.17f,.342f),(2.46f*s,1.74f,.17f,.061f));
            for(int j=0;j<3;j++)
            {
                float dy=.294f*j;
                Plate(s,j==2?Iron:Shell,s,V(.81f+.126f*j,1.52f-dy,.25f+j*.14f),
                    V(2.64f-.17f*j,2.38f-dy*1.52f,-.29f+.38f*j),.49f-.055f*j,.49f);
            }
            Plate(s,Bronze,s,V(.92f,1.61f,.38f),V(1.48f,2.86f,-.81f),.31f,.25f);
            Spine(s,Star,7,(1.22f*s,1.44f,.69f,.039f),(1.65f*s,1.56f,.778f,.053f),
                (2.08f*s,1.79f,.532f,.014f));
            for(int j=-1;j<=1;j++)
            {
                float x=(1.61f+.119f*j)*s;
                Spine(s,Titanium,7,(x,1.19f,.42f,.069f),(x+.25f*s,.91f,.61f,.073f),
                    (x+.393f*s,.73f,.75f,.05f));
                Spine(s,Blood,6,(x,1.19f,.492f,.023f),(x+.25f*s,.91f,.68f,.021f));
            }
            Spine(elbow,Void,14,(1.92f*s,.89f,.44f,.47f),(2.27f*s,.53f,.78f,.52f),
                (2.12f*s,.19f,1.17f,.38f));
            for(int j=0;j<3;j++)
            {
                float y=.958f-j*.223f;
                float z=.606f+j*.224f;
                Plate(elbow,j==0?Bronze:Iron,s,V(1.75f,y-.22f,z+.22f),
                    V(2.89f-.085f*j,y+.57f,z-.15f),.29f,.42f);
            }
            for(int j=0;j<3;j++)
            {
                float x=(2.51f+.096f*j)*s;
                Spine(elbow,j==0?Void:j==1?Bronze:Fire,12,(x,.823f,.543f,.344f-j*.091f),
                    (x+.082f*s,.823f,.543f,.343f-j*.091f));
            }
            // Ribbed knuckle pods and retracting barbs on each gauntlet.
            for(int j=0;j<3;j++)
            {
                float x=1.86f+j*.221f;
                float z=1.54f-j*.126f;
                Plate(elbow,Titanium,s,V(x,.46f,z-.22f),V(x+.12f,-.22f,z+.026f),.137f,.14f);
                Spine(elbow,Blood,6,(s*x,.277f,z+.077f,.036f),(s*(x+.04f),-.044f,z+.135f,.021f));
            }
        }

        void Vanes(int s)
        {
            Vector3 V(float x,float y,float z)=>new Vector3(s*x,y,z);
            // The fan of black porcelain blades opens as each restraint breaks.
            for(int k=0;k<4;k++)
            {
                int blade=(8+k)*s;
                float side=1.84f+.417f*k;
                float y=3.877f-.69f*k;
                float z=-1.52f+.12f*k;
                Vector3 root=V(.74f,1.54f,-.79f),end=V(side,y,z);
                Vector3 dark=Vector3.Lerp(root,end,.76f);
                Plate(blade,k%2==0?Scale:Iron,s,root,end,.34f,.228f);
                Plate(blade,k%2==0?Shell:Void,s,dark+Vector3.forward*.066f,
                    V(side+.34f,y+.39f-.12f*k,z-.08f),.214f,.18f);
                Spine(blade,Bronze,7,(s*.75f,1.43f,-1.02f,.156f),
                    (s*side*.78f,y*.89f,z-.12f,.121f),(s*side,y,z,.025f));
                for(int stripe=0;stripe<4;stripe++)
                {
                    float t=.51f+stripe*.077f;
                    Vector3 a=Vector3.Lerp(root,end,t)+Vector3.forward*(.49f-.44f*t);
                    Vector3 b=Vector3.Lerp(root,end,t+.055f)+Vector3.forward*(.46f-.44f*t);
                    Spine(blade,k<2?Fire:Blood,6,(a.x,a.y,a.z,.04f),(b.x,b.y,b.z,.028f));
                }
            }
        }

        void Mask(int s)
        {
            Vector3 V(float x,float y,float z)=>new Vector3(s*x,y,z);
            // Recessed compound eyes, facial grooves and split maxilla.
            Plate(0,Shell,s,V(.016f,1.72f,.898f),V(.99f,2.57f,.172f),.432f,.26f);
            Plate(0,Bronze,s,V(.038f,1.87f,.95f),V(.66f,2.87f,.04f),.191f,.17f);
            Plate(0,Void,s,V(.052f,1.478f,.889f),V(1.019f,1.928f,.598f),.267f,.167f);
            Spine(0,Blood,9,(.109f*s,1.585f,.961f,.031f),(.314f*s,1.687f,1.019f,.111f),
                (.667f*s,1.845f,.948f,.038f),(.923f*s,1.977f,.631f,.009f));
            Spine(0,Star,8,(.126f*s,1.621f,1.017f,.018f),(.31f*s,1.687f,1.127f,.049f),
                (.59f*s,1.815f,1.012f,.007f));
            Plate(0,Iron,s,V(.056f,1.74f,1.029f),V(1.067f,2.121f,.661f),.114f,.144f);
            Plate(2*s,Steel,s,V(.76f,1.75f,.638f),V(.45f,1.147f,1.156f),.203f,.225f);
            Spine(2*s,Pearl,10,(.651f*s,1.49f,1.096f,.074f),(.501f*s,1.264f,1.28f,.079f),
                (.337f*s,1.088f,1.375f,.015f));
            for(int k=0;k<5;k++)
            {
                float a=k*.097f;
                Spine(0,k%2==0?Pearl:Titanium,7,((.054f+a)*s,1.515f,.95f,.055f),
                    ((.046f+a)*s,1.42f,1.026f,.047f),((.037f+a)*s,1.29f-.096f*(k%2),1.082f,.005f));
            }

            // Horn segments taper from a metallic ferrule to a polished ivory tip.
            for(int k=0;k<7;k++)
            {
                float u=k*.136f;
                float x=.809f+Mathf.Sin((u+.06f)*4.37f)*.104f;
                float y=2.65f+1.18f*u;
                float z=-.263f-.127f*u;
                float r=.384f-.307f*u;
                Spine(0,k==0||k==4?Bronze:Shell,12,(x*s,y,z,r),(x*s,y+.089f,z-.028f,r+.004f),
                    ((x+.09f-.136f*u)*s,y+.267f,z-.071f,r*.67f));
                Spine(0,k%2==0?Gold:Iron,10,(x*s,y+.056f,z,r*1.009f),(x*s,y+.104f,z,r));
            }
            // Hydraulic leg braces and a blade at each heel.
            for(int j=0;j<2;j++)
            {
                int leg=(5+j)*s;
                float x=j==0?1.26f:1.67f;
                float z=j==0?.426f:-1.12f;
                float foot=j==0?.97f:-1.72f;
                Spine(leg,Iron,12,(x*s,.24f,z,.341f),((x+.094f)*s,-.19f,z,.293f),
                    (x*s,-.68f,foot,.183f));
                Plate(leg,Titanium,s,V(x,-.64f,foot+.11f),V(x+.569f,.61f,z),.202f,.224f);
                Spine(leg,Void,8,((x-.12f)*s,-.691f,foot,.167f),
                    ((x+.111f)*s,-.854f,foot+.045f,.198f),((x+.199f)*s,-.906f,foot+.237f,.078f));
            }
        }

        void Turbine()
        {
            // Fixed clamps, counterrotating teeth, and the energy lens.
            for(int k=0;k<24;k++)
            {
                float a=k*15+1;
                Arc(12,k%4==0?Gold:Steel,.3f,.794f,.875f,.731f,.972f,3,a,a+12);
                Arc(12,k%2==0?Bronze:Iron,.3f,.731f,.972f,.668f,.977f,3,a,a+12);
                Arc(12,k%3==0?Blood:Fire,.3f,.73f,.985f,.716f,.982f,2,a,a+8);
                Arc(4,Void,.3f,.413f,.925f,.361f,.978f,3,a,a+8);
                Arc(4,Star,.3f,.361f,.978f,.354f,.979f,3,a,a+6);
            }
            Spine(13,Star,18,(0,.39f,.883f,.009f),(0,.39f,1.07f,.356f),
                (0,.39f,1.35f,.48f),(0,.39f,1.63f,.356f),(0,.39f,1.829f,.006f));
            for(int j=0;j<4;j++)
            {
                float a=90*j+4;
                Arc(14,Fire,.39f,.602f,1.474f,.568f,1.506f,9,a,a+51);
                Arc(14,Blood,.39f,.691f,1.547f,.681f,1.528f,9,a+16,a+72);
            }
            Spine(0,Void,10,(0,1.19f,.863f,.121f),(0,1.34f,.88f,.436f),(0,1.617f,.785f,.421f));
            Spine(0,Iron,9,(0,1.647f,.964f,.081f),(0,2.07f,.963f,.183f),
                (0,2.507f,.686f,.145f),(0,3.019f,.21f,.009f));
            Spine(0,Fire,8,(0,1.874f,1.139f,.018f),(0,2.087f,1.166f,.054f),
                (0,2.383f,.953f,.009f));
        }

        public Mesh Build()
        {
            Spine(0,Void,12,(0,-.418f,-.263f,.253f),(0,.31f,-.19f,.863f),
                (0,1.032f,-.208f,1.09f),(0,1.631f,-.284f,.766f),(0,2.24f,-.43f,.473f));
            Spine(0,Shell,12,(0,1.242f,.281f,.296f),(0,1.68f,.252f,.59f),
                (0,2.061f,.186f,.629f),(0,2.512f,-.106f,.418f),(0,2.986f,-.334f,.027f));
            Spine(0,Bronze,8,(0,1.486f,.789f,.04f),(0,1.98f,.797f,.19f),
                (0,2.407f,.52f,.119f),(0,2.913f,-.18f,.008f));
            Spine(0,Fire,8,(0,1.697f,.904f,.012f),(0,1.995f,.986f,.062f),
                (0,2.251f,.769f,.009f));
            // Vertebral plates and spine markings are visible from the overhead camera.
            for(int j=0;j<6;j++)
            {
                float y=.17f+.322f*j;
                Spine(0,j%2==0?Shell:Iron,8,(0,y,-.572f,.283f),(0,y+.144f,-1.152f,.344f),
                    (0,y+.327f,-1.399f,.217f),(0,y+.612f,-1.636f,.006f));
                Spine(0,j%2==0?Fire:Blood,6,(0,y+.294f,-1.072f,.035f),
                    (0,y+.519f,-1.349f,.063f),(0,y+.61f,-1.605f,.01f));
            }
            Heart();
            Turbine();
            for(int s=-1;s<=1;s+=2)
            {
                for(int j=0;j<4;j++)
                {
                    float y=1.253f-j*.355f;
                    Spine(0,j==0?Bronze:Scale,9,(.42f*s,y+.038f,.458f,.222f),
                        (.865f*s,y+.012f,.328f,.29f),(1.179f*s,y+.23f,-.096f,.172f),
                        (1.063f*s,y+.313f,-.823f,.037f));
                    Spine(0,j==0?Gold:Blood,6,(.536f*s,y-.112f,.635f,.043f),
                        (.86f*s,y-.136f,.563f,.053f),(1.146f*s,y+.08f,.123f,.019f));
                }
                Crown(s);
                Arms(s);
                Legs(s,false);
                Legs(s,true);
                Tendrils(s);
                Pauldrons(s);
                Mask(s);
                Vanes(s);
            }
            var m = new Mesh {name="Regent / the stolen command core"};
            m.SetVertices(pos);
            m.SetUVs(0,joint);
            m.SetColors(tint);
            m.SetTriangles(tri,0);
            m.RecalculateNormals();
            m.bounds=new Bounds(new Vector3(0,1.55f,.55f),new Vector3(10.3f,8.35f,9.05f));
            m.UploadMeshData(true);
            return m;
        }
    }
}
}
