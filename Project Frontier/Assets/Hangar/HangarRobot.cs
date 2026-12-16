using UnityEngine;
using static UnityEngine.Mathf;

public sealed class HangarRobot : MonoBehaviour
{
    public bool Spider { get; private set; }
    Transform body, head, emitter, claw, trace;
    Transform[] upper, lower, pads;
    Vector3 previous, mark;
    float phase, stride, signalEnd, swipeEnd, previousHealth, collapse;
    bool firing;
    EnemyHealth health;
    Renderer[] shell;
    Material material;
    MaterialPropertyBlock flash;

    Transform Part(string id, Transform parent, Vector3 offset = default)
    {
        Transform part = new GameObject(id).transform;
        part.SetParent(parent,false);
        part.localPosition = offset;
        part.gameObject.AddComponent<MeshFilter>().sharedMesh = RobotParts.Get(id);
        part.gameObject.AddComponent<MeshRenderer>().sharedMaterial = material;
        return part;
    }

    public void Initialize(bool spider)
    {
        flash = new MaterialPropertyBlock();
        Spider = spider;
        material = Resources.Load<Material>("RobotShell");
        health = GetComponent<EnemyHealth>();
        health.ConfigureSpawn(spider ? 100 : 75, spider ? 35 : 25);
        previousHealth = health.CurrentHealth;
        var attack = GetComponent<EnemyAttack>();
        attack.robot = this;
        attack.damage = spider ? 10 : 8;
        attack.attackRange = 1.95f;
        attack.attackCooldown = spider ? 1.6f : 2;
        GetComponent<EnemyMovement>().moveSpeed = spider ? 2.45f : 2;
        GetComponent<MeshRenderer>().enabled = false;
        if (spider && TryGetComponent(out CapsuleCollider capsule))
        {
            // Allow horizontal shots from the new firing pose to hit the low chassis.
            capsule.height = 1.58f;
            capsule.center = Vector3.down * .21f;
        }
        name = spider ? "02 Weaver" : "01 Scanner";
        previous = transform.position;
        body = Part(spider ? "Weaver" : "Core",transform);
        if (!spider) head = Part("Scanner",body,new(0,.39f,0));
        emitter = Part("Emitter",body,spider ? new(0,-.17f,.29f) : new(0,-.05f,.27f));
        claw = Part("Grip",body,spider ? new(0,-.29f,.19f) : new(-.22f,-.19f,.077f));
        int count = spider ? 4 : 2;
        upper = new Transform[count];
        lower = new Transform[count];
        pads = new Transform[count];
        for (int i=0;i<count;i++)
        {
            upper[i] = Part(spider ? "Piston" : "Strut",transform);
            lower[i] = Part(spider ? "Piston" : "Strut",transform);
            pads[i] = Part("Pad",transform);
        }
        shell = GetComponentsInChildren<Renderer>();
        trace = Part("Trace",transform);
        trace.gameObject.SetActive(false);
    }

    public void Swipe() => swipeEnd = Time.time + .32f;
    public void Pulse(Vector3 point,bool fire)
    {
        mark = point;
        firing = fire;
        signalEnd = Time.time + (fire ? .09f : .42f);
    }

    static void Segment(Transform t,Vector3 start,Vector3 end)
    {
        Vector3 span = end-start;
        t.localPosition = start;
        t.localRotation = Quaternion.FromToRotation(Vector3.down,span);
        t.localScale = new Vector3(1,span.magnitude,1);
    }

    void LateUpdate()
    {
        if (Time.deltaTime <= 0 || !health) return;
        if (previousHealth > health.CurrentHealth)
        {
            flash.SetVector("_Impact",new Vector4(.12f,Time.time,0,0));
            foreach (var r in shell) if (r.enabled) r.SetPropertyBlock(flash);
            previousHealth = health.CurrentHealth;
        }
        if (health.IsDead)
        {
            trace.gameObject.SetActive(false);
            collapse = MoveTowards(collapse,1,Time.deltaTime*3);
            body.localRotation = Quaternion.Euler(0,0,collapse*85);
        }
        Vector3 delta = transform.position-previous;
        previous = transform.position;
        delta.y = 0;
        phase += delta.magnitude * (Spider ? 7 : 6);
        stride = MoveTowards(stride,Clamp01(delta.magnitude/Time.deltaTime),Time.deltaTime*10);
        float swipe = Sin(PI*Clamp01((swipeEnd-Time.time)/.32f));
        float height = (Spider ? .76f : 1.31f) + .038f*stride*Cos(phase*2);
        body.localPosition = new Vector3(0,Lerp(height,.29f,collapse)-1,.18f*swipe);
        if (head) head.localRotation = Quaternion.Euler(0,8*Sin(Time.time*2),0);
        claw.localRotation = Quaternion.Euler(18-58*swipe,0,0);
        claw.localScale = Vector3.one*(1+1.6f*swipe);

        for (int i=0;i<upper.Length;i++)
        {
            float s = i%2==0 ? -1 : 1, f = i<2 ? 1 : -1;
            float swing = s*f*Sin(phase)*stride;
            float lift = Max(0,s*f*Cos(phase))*.148f*stride;
            Vector3 hip = body.localPosition + (Spider ? new Vector3(.23f*s,-.08f,.16f*f) : new Vector3(.113f*s,-.26f,0));
            Vector3 foot = new Vector3(s*(Spider?.75f:.15f),-1+lift,(Spider?.59f*f:0)+swing*.235f);
            Vector3 knee = (hip+foot)*.5f;
            if (Spider) knee += new Vector3(.076f*s,.48f*(1-collapse),.095f*f);
            else knee.z += .11f + lift + collapse*.35f;
            Segment(upper[i],hip,knee);
            Segment(lower[i],knee,foot+Vector3.up*.085f);
            pads[i].localPosition = foot;
        }
        bool active = !health.IsDead && Time.time < signalEnd;
        if (trace.gameObject.activeSelf != active) trace.gameObject.SetActive(active);
        if (!active) { emitter.localRotation = Quaternion.identity; return; }
        emitter.LookAt(mark);
        trace.position = emitter.position + emitter.forward*.45f;
        Vector3 line = mark-trace.position;
        trace.forward = line;
        float width = firing ? .046f : .009f;
        trace.localScale = new Vector3(width,width,line.magnitude);
    }
}

