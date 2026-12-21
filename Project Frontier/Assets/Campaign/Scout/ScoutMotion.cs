namespace Frontier.Campaign
{
using UnityEngine;

[DefaultExecutionOrder(40)]
public sealed partial class ScoutMotion : MonoBehaviour
{
    internal int BootContact => phase < .5f ? 0 : 1;
    public Transform hips, chest, head;
    public Transform[] thighs, calves, feet, arms, elbows, hands, skirts, hems;
    public PlayerMovement movement;
    public PlayerHealth health;
    public WeaponShooting action;

    // All poses are relative to the scout mesh. Animation never moves the gameplay root.
    struct FootPose
    {
        public Vector3 point;
        public Quaternion rotation;
    }

    readonly FootPose[] poses = new FootPose[2];
    readonly ScoutStride.Pose[] gait = new ScoutStride.Pose[2];
    readonly ScoutStride.Pose[] flightPose = new ScoutStride.Pose[2];
    readonly bool[] planted = new bool[2];
    Vector3 previous, rest;
    float phase, stride, airborne, lean, fall, lastYaw, yawRate, sidestep, forward, clock;
    float aim, jumpTime, touchDown, takeOffPhase, toContact;
    int leadingLeg;
    bool jumping, dead;
    Vector2 cloth, velocity, blend, blendVelocity;
    // Inline serialization would create an empty gear instance before Awake.
    [SerializeReference, HideInInspector] ScoutGear gear;
    [SerializeReference, HideInInspector] HeavyRig heavy;
    bool firstPerson, heavySelected;
    [SerializeField, HideInInspector] Mesh scoutSkin;
    [SerializeField, HideInInspector] Material scoutSuit;
    [SerializeField, HideInInspector] Bounds scoutBounds;
    [SerializeField, HideInInspector] FrontierRole dressedRole;
    float charge;
    Quaternion rush = Quaternion.identity;
    static readonly int FootL = Shader.PropertyToID("_FrontierFootL");
    static readonly int FootR = Shader.PropertyToID("_FrontierFootR");

    void OnDisable()
    {
        ResetGestures();
        Shader.SetGlobalVector(FootL, Vector4.zero);
        Shader.SetGlobalVector(FootR, Vector4.zero);
    }

    static Vector4 Footprint(Transform ankle)
    {
        Vector3 p = ankle.position;
        Vector3 f = ankle.forward;
        return new Vector4(p.x + .042f * f.x, p.y, p.z + .042f * f.z, 1);
    }

    internal bool TryGetSpark(out Vector3 world)
    {
        world = default;
        return gear != null && gear.TryGetSpark(out world);
    }

    public void SetFirstPerson(bool enabled, Camera view)
    {
        gear ??= new ScoutGear(this);
        firstPerson = enabled;
        gear.SetView(enabled, view);
    }

    public void ApplyPilot()
    {
        gear ??= new ScoutGear(this);
        gear.SetPilot();
        gear.SetImpact(0);
        var body=GetComponent<SkinnedMeshRenderer>();
        if(!scoutSkin)
        {
            scoutSkin=body.sharedMesh;
            scoutSuit=body.sharedMaterial;
            scoutBounds=body.localBounds;
        }
        // All three specialist suits share Recon's 19 bind poses. HeavyRig
        // changes joint positions and must always capture the original scout.
        dressedRole=HeavyPilot.Role;
        heavySelected=HeavyPilot.Selected;
        if(heavySelected)
        {
            if(heavy==null)
            {
                body.sharedMesh=scoutSkin;
                body.sharedMaterial=scoutSuit;
                body.localBounds=scoutBounds;
                heavy=new HeavyRig(this);
            }
            heavy.Dress(this,true);
        }
        else
        {
            heavy?.Dress(this,false);
            bool standard=dressedRole==FrontierRole.Scout;
            string key=dressedRole.ToString();
            var mesh=standard ? scoutSkin : Resources.Load<Mesh>(key);
            var suit=standard ? scoutSuit : Resources.Load<Material>(key);
            if(!mesh || !suit)
            {
                Debug.LogError("Missing pilot suit "+key,this);
                mesh=scoutSkin;suit=scoutSuit;
            }
            body.sharedMesh=mesh;
            body.sharedMaterial=suit;
            body.localBounds=standard ? scoutBounds : new Bounds(Vector3.zero,Vector3.one*4.8f);
        }
        ResetFooting();
        ResetReactions();
        ResetHandling();
        ResetStow();
        ResetGestures();
        ResetIdle();
        charge = 0;
    }

    void OnDestroy()
    {
        heavy?.Dispose();
        gear?.Dispose();
    }

    void Awake()
    {
        rest = hips.localPosition;
        previous = transform.position;
        lastYaw = transform.eulerAngles.y;
        ApplyPilot();
    }

    void LateUpdate()
    {
        if (dressedRole != HeavyPilot.Role) ApplyPilot();
        float dt = Time.deltaTime;
        if (dt <= 0) return;
        clock += dt;
        Vector3 root = transform.position;
        Vector3 delta = transform.InverseTransformDirection(root - previous);
        previous = root;
        float yaw = transform.eulerAngles.y;
        float turn = Mathf.DeltaAngle(lastYaw, yaw);
        lastYaw = yaw;
        delta.y = 0;
        if ((dead && !health.IsDead) || delta.sqrMagnitude > 2.25f)
        {
            // A respawn or teleport isn't part of the previous movement.
            delta = Vector3.zero;
            fall = turn = phase = stride = yawRate = airborne = lean = sidestep = forward = 0;
            aim = touchDown = 0;
            ResetFooting();
            ResetReactions();
            ResetHandling();
            ResetStow();
            ResetGestures();
            ResetIdle();
            charge = 0;
            cloth = velocity = blend = blendVelocity = Vector2.zero;
            jumping = planted[0] = planted[1] = false;
        }
        dead = health.IsDead;
        float travel = delta.magnitude;
        float speed = Mathf.Clamp01(travel / (dt * Mathf.Max(.01f, movement.moveSpeed)));
        float k = 1 - Mathf.Exp(-12 * dt);
        yawRate = Mathf.Lerp(yawRate, Mathf.Clamp(turn / (120 * dt), -1, 1), k);
        float hit = UpdateReactions(dt);
        gear?.SetImpact(heavySelected ? 0f : hit);
        float alive = 1 - fall;
        bool rushing = heavySelected && HeavyPilot.Charging && !dead;
        charge = Mathf.MoveTowards(charge,rushing?1:0,dt*(rushing ? 15 : 7));
        if (rushing && HeavyPilot.ChargeDirection.sqrMagnitude > .01f)
            rush = Quaternion.LookRotation(HeavyPilot.ChargeDirection);

        float flight = SampleAir(dt, out float landing, out float pushOff);
        float roll = movement.DodgeProgress;
        lean = Mathf.SmoothStep(0, 1, Mathf.Min(roll, 1 - roll) * 5.5f);
        Vector3 rollTravel = lean > 0 ? transform.InverseTransformDirection(movement.DodgePoseDirection) : Vector3.zero;
        // Brake over the loaded leg without delaying the player's own controls.
        // The pelvis leads the first step, then settles behind the planted foot.
        float priorStride = stride;
        stride = Mathf.Lerp(stride, speed, 1 - Mathf.Exp(-(speed > stride ? 14f : 11f) * dt));
        Vector3 dir = delta.normalized;
        float directionGain = 1 - Mathf.Exp(-(speed > .01f ? 19f : 8f) * dt);
        sidestep = Mathf.Lerp(sidestep, dir.x, directionGain);
        forward = Mathf.Lerp(forward, dir.z, directionGain);
        float impulse = Mathf.Clamp((stride-priorStride)/dt,-7,7);
        loadShift = Mathf.Lerp(loadShift, impulse, k);
        float lateralRun = Mathf.Abs(sidestep);
        float retreat = Mathf.Max(0,-forward);

        // Use the real path length after collision resolution. Neither turning nor
        // pushing against a wall should keep the scout sprinting in place.
        // Dampen the weights themselves so crossing two speed thresholds in one
        // frame cannot swap the whole pose, even with digital controls.
        Vector2 targetGait = new Vector2(Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.33f, .65f, speed)),
            Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.65f, .99f, speed)));
        blend = Vector2.SmoothDamp(blend, targetGait, ref blendVelocity, .14f);
        float run = Mathf.Clamp01(blend.x);
        float sprint = Mathf.Clamp01(blend.y);
        float cycle = Mathf.Lerp(Mathf.Lerp(ScoutStride.WalkLength, ScoutStride.JogLength, run),
            ScoutStride.SprintLength, sprint);
        // Shorter, quicker steps in a lateral shuffle or a backward recovery.
        cycle *= (heavySelected ? 1.074f : 1f) * (1f-.16f*lateralRun-.11f*retreat);
        float turnStep = Mathf.Abs(yawRate) * (1 - stride);
        float ground = (1 - lean) * alive;
        float walk = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.014f, .46f, stride)) * ground;
        float drive = Mathf.Max(stride, turnStep * .36f) * ground;
        if (jumping)
        {
            // Recover towards the next heel strike while both feet are in the air.
            // Start the step just before touchdown to avoid snapping on impact.
            float recover = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.16f, .92f, flight));
            phase = Mathf.Repeat(takeOffPhase + toContact * recover, 1);
        }
        else
        {
            if (stride < .01f && turnStep < .01f) phase = .145f;
            float step = Mathf.Min(travel / cycle, dt * (1.92f + .25f*lateralRun + .57f*charge)) + Mathf.Min(12, Mathf.Abs(turn)) * (1 - stride) / 116f;
            phase = Mathf.Repeat(phase + step * ground, 1);
        }
        float swing = Mathf.Cos(phase * 2 * Mathf.PI);
        float sway = Mathf.Sin(phase * 2 * Mathf.PI);
        float age = action && action.isActiveAndEnabled ? Mathf.Max(0, Time.time - action.LastActionTime) : 10;
        float targetAim = age < .24f && !movement.IsDodging && !dead ? 1 : 0;
        aim = Mathf.MoveTowards(aim, targetAim, dt * (targetAim > aim ? 14 : 4.5f));
        // A short, distinct compression and recovery for every discharge, even
        // at 30 Hz. Stronger abilities get a longer tail, not more aim drift.
        float boost = targetAim > 0 ? Mathf.Clamp(action.LastActionPower-1, 0, 1.3f) : 0;
        float pulse = targetAim * (1 + .42f * boost) *
            (1 - Mathf.SmoothStep(0, 1, (age-.006f) / (.087f + .068f * boost)));
        // Give the first-person hand a lateral weight shift without rolling
        // the horizon or modifying the player's heading.
        float handTurn = Mathf.Lerp(yawRate, rollTravel.x, lean);
        UpdateGestures(dt);
        UpdateStow(dt, sprint);
        UpdateHandling(dt);
        float breath = IdleBreath(dt, hit, GestureActive || StowActive) * alive;
        // Priority goes to ability, loading and evasive poses. Never use an
        // input event here: use the time of the accepted shot or ability.
        float weightOnGun = dead || StowActive || !action || action.LastActionPower>1 ? 0 :
            (1-cue.weight)*(1-exchangeWeight)*(1-lean)*(1-charge)*(1-movement.SlideBlend);
        var fire = SampleFire(dressedRole,age,aim,weightOnGun,Mathf.Max(stride,airborne),pulse,cell);
        gear?.Animate(health, breath, swing * drive, airborne - landing * .85f, lean, handTurn,
            aim, pulse, fire.kick, fire.roll);

        for (int i = 0; i < 2; i++)
        {
            gait[i] = ScoutStride.Sample(phase + .5f * i, run, sprint);
            if (airborne > 0) flightPose[i] = AirLeg(steppedOff ? Mathf.Max(.5f, flight) : flight,
                i == leadingLeg, forward, airLoad);
        }
        float compression = Mathf.Lerp(.019f, (gait[0].dip + gait[1].dip) * .5f, walk);
        float transfer = ground * (1-airborne) * (1-movement.SlideBlend) * (1-charge);
        float balance = loadShift * transfer;
        compression += .006f*Mathf.Abs(balance) + (.024f*lateralRun+.019f*retreat)*walk*transfer;
        if(heavySelected) compression += .029f + .017f * swing * swing * drive + .126f * charge;
        compression = Mathf.Lerp(compression, .016f, airborne)
            + pushOff + (.132f - .048f * stride) * landing + .055f * hit;
        float push = Mathf.Clamp((gait[0].depth - gait[1].depth) * 1.15f, -1, 1)
            * walk * forward * (1 - airborne);
        float weight = Mathf.Sin((phase + .17f * run) * 2 * Mathf.PI);
        float shift = -Mathf.Lerp(.035f, .016f, run) * weight * walk * (1 - airborne);
        var pelvis = rest + new Vector3(shift + sidestep*balance*.007f,
            .005f * breath * (1 - stride) - compression, -.034f * aim - .052f * landing + forward*balance*.009f);
        float hipYaw = 7 * push + 14 * sidestep * drive + 4 * aim;
        var tilt = Quaternion.Euler(0, hipYaw, -2f * weight * walk - .55f*sidestep*balance);
        pelvis.x += idleWeightShift;
        // Apply before fitting either knee to the ground, keeping the planted
        // sole and the capsule stationary even under a sustained burst.
        pelvis += fire.pelvis * (1-airborne);
        bool onFoot = !jumping && !dead && lean < .05f && charge < .05f && movement.SlideBlend < .05f;
        for (int i = 0; i < 2; i++)
        {
            float side = i == 0 ? -1 : 1;
            float t = Mathf.Repeat(phase + .5f * i, 1);
            float along = gait[i].depth * walk * (1-.24f*retreat);
            float lateral = Mathf.Max(.094f, .154f - .029f * walk + .084f*lateralRun + side * along * sidestep * .53f);
            if(heavySelected) lateral += .068f-.034f*walk;
            float depth = -.014f + along * forward + side * .09f * sidestep * drive
                + .10f * yawRate * ground * (i == 0 ? sway : -sway);
            float arc = Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.40f, .68f, t))
                * (1 - Mathf.SmoothStep(0, 1, Mathf.InverseLerp(.68f, .98f, t)));
            float lift = Mathf.Max(0, gait[i].lift) * walk * (1 - .49f*lateralRun - .36f*retreat)
                + .086f * turnStep * arc * ground;
            float footPitch = gait[i].pitch * walk * (.28f + .72f * Mathf.Max(0, forward) - .59f*retreat);
            depth = Mathf.Lerp(depth, flightPose[i].depth, airborne);
            lift = Mathf.Lerp(lift, flightPose[i].lift, airborne);
            footPitch = Mathf.Lerp(footPitch, flightPose[i].pitch, airborne);
            lateral += .028f * airborne;

            float contact = Mathf.Lerp(Mathf.Lerp(.57f, .30f, run), .245f, sprint);
            float toeYaw = side * (5 + 6 * lean - 3 * walk) + 14 * sidestep * drive;
            poses[i] = FitBoot(i, new Vector3(side*lateral,0,depth), footPitch, toeYaw, lift,
                t, contact, walk, onFoot, dt);
            Vector3 ankle = poses[i].point;
            // Share the reach constraint of both legs before solving either knee.
            Vector3 pivot = tilt * thighs[i].localPosition;
            Vector3 offset = ankle - pelvis - pivot;
            float length = -calves[i].localPosition.y - feet[i].localPosition.y - .002f;
            float available = Mathf.Sqrt(Mathf.Max(0, length * length - offset.x * offset.x - offset.z * offset.z));
            // Ease into full extension instead of snapping the knee straight.
            float limit = ankle.y + available - pivot.y;
            float margin = Mathf.Max(0, .068f - Mathf.Abs(pelvis.y - limit));
            pelvis.y = Mathf.Min(pelvis.y, limit) - margin * margin / (.068f * 4);
        }
        var inverse = Quaternion.Inverse(tilt);
        hips.localPosition = pelvis;
        hips.localRotation = tilt;
        float pitch = 3 + 10 * stride + 1.8f * weight * push + 22 * lean + 4 * airborne + 12 * landing;
        // Advance the support shoulder, leaving room for the elbows to flex
        // on the return stroke. Keep the scout looking down the same line.
        float twist = 18 + 7 * aim - hipYaw - 6 * push * (1 - aim) + 4 * yawRate;
        if(heavySelected)
        {
            pitch += 4 + 3*drive + 16*charge - 1.6f*pulse;
            twist = Mathf.Lerp(twist-6, -53-hipYaw,charge);
        }
        chest.localRotation = Quaternion.Euler(pitch * alive, twist * alive,
            (-5 * yawRate - 6 * sidestep - 16 * lean * sidestep) * alive);
        head.localRotation = Quaternion.Euler(-pitch * .63f + breath * 1.6f + 17 * fall,
            (8 * yawRate - twist - hipYaw) * alive, 4 * sidestep * alive);
        Vector2 target = new Vector2(-14 * sidestep - 16 * yawRate,
            4 + 19 * forward + 21 * airborne + 15 * lean + 10 * landing);
        cloth = Vector2.SmoothDamp(cloth, target * alive, ref velocity, .155f);
        for (int i = 0; i < 2; i++)
        {
            float side = i == 0 ? -1 : 1;
            PoseLeg(i, inverse, pelvis);
            skirts[i].localRotation = Quaternion.Euler(Mathf.Max(0, cloth.y * .54f + side * 12 * push),
                side * 5 * swing * drive, cloth.x * .6f + side * (4 + 5 * drive));
            hems[i].localRotation = Quaternion.Euler(cloth.y * .68f + 7 * Mathf.Sin(phase * 2 * Mathf.PI + side) * drive +
                2 * breath, 0, cloth.x * .4f + side * (3 + airborne * 8));
        }
        float slide = Mathf.SmoothStep(0,1,movement.SlideBlend)*alive*(1-lean);
        PoseIdle();
        if (fire.torso.sqrMagnitude>0)
        {
            chest.localRotation *= Quaternion.Euler(fire.torso);
            head.localRotation *= Quaternion.Euler(fire.neck);
        }
        if (slide>0) Slide(slide, breath);
        ReactToHit();
        PoseArms(swing * drive * (1-slide), breath, landing, fire, slide);
        FinishStow(swing * drive);
        ApplyGesture();
        if (charge>0) ShoulderCharge(charge);
        if (lean > 0) Roll(roll, lean, rollTravel);
        if (dead) PoseDeath();
        if (heavySelected) heavy.Animate(this,hit,charge,firstPerson);
        Shader.SetGlobalVector(FootL, Footprint(feet[0]));
        Shader.SetGlobalVector(FootR, Footprint(feet[1]));
    }

    // Both hands track points on one rigid prop. The world model still hangs
    // from Wrist 1, while the independent simulation stays on the player root.
    void PoseArms(float swing, float breath, float landing, FirePose fire, float slide)
    {
        Quaternion frame = transform.rotation;
        var carry = new Vector3(.121f + .013f * swing - .014f * yawRate,
            -.211f + .007f * breath + .015f * swing - .031f * landing, .348f - .023f * airborne);
        var ready = new Vector3(.145f, -.133f + .003f * breath, .386f);
        var lowered = Quaternion.Euler(12 + 4 * swing + 7 * airborne, -13 + 3 * yawRate, -6);
        if(heavySelected)
        {
            carry = new Vector3(.455f+.013f*swing, -.347f+.012f*swing+.006f*breath, .365f);
            ready = new Vector3(.49f,-.18f+.006f*breath,.398f);
            lowered = Quaternion.Euler(7+3*swing+4*airborne,9+3*yawRate,-4);
            // With the shoulders reclined the rotary housing would otherwise
            // pass through the thighs. Keep it braced over the extended leg.
            carry = Vector3.Lerp(carry,new Vector3(.455f,-.076f,.399f),slide);
            ready = Vector3.Lerp(ready,new Vector3(.49f,-.058f,.415f),slide);
            lowered = Quaternion.Slerp(lowered,Quaternion.Euler(1,-8,-2),slide);
            fire.kick *= .42f * ScoutGear.RotorDrive;
        }
        // Follow the physical emitter with both hands. The rifle remains
        // attached to the palm; only the arm pose responds to the incline.
        Quaternion sight = Quaternion.identity;
        if (action && action.firePoint && !firstPerson && aim > 0)
        {
            Vector3 line = Quaternion.Inverse(frame) * action.firePoint.forward;
            sight = Quaternion.FromToRotation(Vector3.forward,line);
        }
        var orientation = Quaternion.Slerp(lowered,sight,aim);
        var pivot = Quaternion.Slerp(Quaternion.identity,sight,.46f*aim);
        var grip = Vector3.Lerp(carry, pivot*ready, aim);
        SeatWeapon(fire,pivot,ref grip,ref orientation);

        SupportPose(ref grip, ref orientation, out var contact, out var supportRotation);
        StowGrip(ref grip, ref orientation);
        Quaternion left = orientation * supportRotation;
        Quaternion right = orientation * ScoutGear.PalmRotation;
        Vector3 support = orientation * contact - left * ScoutGear.Socket;
        Vector3 palm = -(right * ScoutGear.Socket);
        // Shorten the shared reach on the extremes of a stride. This preserves
        // both points of contact instead of stretching one arm or sliding a hand.
        Vector3 middle = (arms[0].position + arms[1].position) * .5f;
        Vector3 shoulder = Quaternion.Inverse(frame) * (arms[1].position-middle);
        grip = FitGrip(grip, -support - shoulder, Reach(0), shoulder - palm, Reach(1));
        SolveArm(0, frame * (grip + support + shoulder), frame * left, frame);
        SolveArm(1, frame * (grip + palm - shoulder), frame * right, frame);
    }

    // Drop the hips onto the runners and lead with the outside heel. The
    // lower body follows the chute, but yaw at the torso remains available
    // for aiming. PoseArms then solves both hand contacts on the prop.
    void Slide(float mix, float breath)
    {
        Vector3 downhill = movement.SlideDirection;
        if (downhill.sqrMagnitude < .01f) return;
        Quaternion heading = Quaternion.Inverse(transform.rotation) * Quaternion.LookRotation(downhill);
        float pitch = Mathf.Clamp(movement.SlideSlope,0,45);
        Quaternion slope = heading * Quaternion.Euler(pitch,0,0);
        hips.localRotation = Quaternion.Slerp(hips.localRotation,slope,mix);
        var seat = slope * new Vector3(0,heavySelected?.215f:.19f,-.18f) - Vector3.up*movement.groundHeight;
        hips.localPosition = Vector3.Lerp(hips.localPosition,seat,mix);
        float turn = Mathf.Clamp(Mathf.DeltaAngle(heading.eulerAngles.y,0),-53,53);
        Quaternion spine = Quaternion.Euler(-28-pitch*.6f+breath*1.6f,turn+9,-6);
        chest.localRotation = Quaternion.Slerp(chest.localRotation,spine,mix);
        head.localRotation = Quaternion.Slerp(head.localRotation,Quaternion.Euler(24,turn*.22f-9,6),mix);
        for(int i=0;i<2;++i)
        {
            bool bent = i==(heavySelected?0:1);
            float side = i==0?-1:1;
            void Tilt(Transform b, float x, float y=0, float z=0) =>
                b.localRotation=Quaternion.Slerp(b.localRotation,Quaternion.Euler(x,y,z),mix);
            Tilt(thighs[i],bent?-132:-95,side*(bent?12:9));
            Tilt(calves[i],bent?88:13);
            Tilt(feet[i],bent?2:23,side*(bent?7:12));
            Tilt(skirts[i],15,0,side*54);
            Tilt(hems[i],-38);
        }
    }

    void ShoulderCharge(float weight)
    {
        // Rotate the rig only. The camera and control axes stay unchanged.
        Quaternion heading = Quaternion.Inverse(transform.rotation)*rush;
        hips.localRotation=Quaternion.Slerp(Quaternion.identity,heading,weight)*hips.localRotation;
        for(int i=0;i<2;++i)
        {
            bool bionic=i==1;
            arms[i].localRotation=Quaternion.Slerp(arms[i].localRotation,
                bionic?Quaternion.Euler(-19,12,25):Quaternion.Euler(10,-10,-20),weight);
            elbows[i].localRotation=Quaternion.Slerp(elbows[i].localRotation,
                bionic?Quaternion.Euler(-109,0,-13):Quaternion.Euler(-48,0,9),weight);
            hands[i].localRotation=Quaternion.Slerp(hands[i].localRotation,Quaternion.identity,weight);
        }
    }

    float Reach(int i) => elbows[i].localPosition.magnitude + hands[i].localPosition.magnitude - .013f;

    // Analytic two-link IK. Preserve the bind pose's small outboard offsets
    // and share the winding of the glove between lower arm and wrist.
    void SolveArm(int i, Vector3 toWrist, Quaternion wrist, Quaternion frame)
        => SolveArm(i,toWrist,wrist,frame,chest,arms,elbows,hands,fall);

    static void SolveArm(int i, Vector3 toWrist, Quaternion wrist, Quaternion frame,
        Transform chest, Transform[] arms, Transform[] elbows, Transform[] hands, float fall)
    {
        float side = i == 0 ? -1 : 1;
        Vector3 upper = elbows[i].localPosition, lower = hands[i].localPosition;
        float distance = Mathf.Max(.001f, toWrist.magnitude);
        Vector3 axis = toWrist / distance;
        float along = (upper.sqrMagnitude - lower.sqrMagnitude + distance*distance) / (2 * distance);
        float drop = Mathf.Sqrt(Mathf.Max(0, upper.sqrMagnitude - along*along));
        Vector3 pole = frame * new Vector3(side * (i == 0 ? .48f : .65f), -1, -.24f);
        Vector3 bend = Vector3.ProjectOnPlane(pole, axis);
        if (bend.sqrMagnitude < .0001f) bend = Vector3.ProjectOnPlane(frame * Vector3.back, axis);
        Vector3 toElbow = axis * along + bend.normalized * drop;
        Vector3 forearm = toWrist - toElbow;
        Quaternion torso = chest.rotation;
        Quaternion a = Quaternion.FromToRotation(torso * upper, toElbow) * torso;
        Quaternion b = Quaternion.Slerp(Quaternion.FromToRotation(a * lower, forearm) * a,
            Quaternion.FromToRotation(wrist * lower, forearm) * wrist, .58f);
        arms[i].localRotation = Quaternion.Slerp(Quaternion.Inverse(torso) * a, Quaternion.Euler(0,0,side*27), fall);
        elbows[i].localRotation = Quaternion.Slerp(Quaternion.Inverse(a) * b, Quaternion.Euler(-18,0,0), fall);
        hands[i].localRotation = Quaternion.Slerp(Quaternion.Inverse(b) * wrist, Quaternion.identity, fall);
    }

    // Hip, shoulder lean, spine, neck, left leg (thigh, shin, boot), right leg,
    // free arm, elbow, carry arm, elbow and split coat. All angles local, in degrees.
    static readonly float[,] RollKeys =
    {
        {   3,  0, 12,  -5,  -48, 65,-20,  -32, 54,-25,  -10,-22, -9,-62, -18 },
        {   8,  0, 22,   4,  -67, 87,-29,  -44, 71,-36,   -2,-21,-14,-56, -23 },
        {  16,  0, 33,  11,  -92,107,-31,  -64, 99,-26,  -26,-20,-20,-52, -28 },
        {  33, -2, 39,  22, -106,116,-19,  -81,111, -3,  -62,-19,-25,-63, -32 },
        {  56, -4, 43,  39, -113,121, -5,  -85, 92, 12,  -88,-24,-28,-81, -38 },
        {  85,-12, 47,  54, -118,119,  7, -96, 93, 17,  -88,-65,-29,-98, -48 },
        { 121,-41, 46,  61, -124,124, 17, -114, 94, 24,  -55,-98,-36,-96, -57 },
        { 159,-49, 42,  63, -123,126, 19, -118,109, 26,  -27,-94,-41,-98, -69 },
        { 197,-38, 39,  60, -116,124, 20, -121,118, 20,  -23,-85,-49,-89, -77 },
        { 234,-17, 41,  58, -115,120, 18, -125,122, 18,  -28,-66,-51,-79, -82 },
        { 270,  2, 43,  42, -119,113, 12, -132,125, 10,  -39,-48,-44,-74, -89 },
        { 304,  5, 47,  29, -127,124, 17, -131,132,  7,  -56,-36,-37,-73,-100 },
        { 334,  3, 44,  17, -126,130, 23, -129,138,  6,  -74,-28,-32,-69,-104 },
        { 357,  1, 35,   9, -111,132, -4, -105,131,-13,  -72,-25,-29,-64, -91 },
        { 368,  0, 27,   3,  -92,108,-24,  -74,107,-32,  -48,-30,-24,-60, -60 },
        { 365,  0, 18,  -2,  -63, 81,-21,  -47, 70,-28,  -29,-29,-17,-57, -38 },
        { 360,  0, 10,  -3,  -37, 55,-18,  -32, 47,-15,  -16,-21,-10,-61, -19 }
    };

    // Required hip height every half key, sampled from the 11,076 skinned
    // vertices of Recon plus the pack and Aurora. The supporting point moves
    // from boot to palm, shoulder, back, hip, then boot. No runtime mesh reads.
    static readonly float[] RollSupport =
    {
        1.014f, .988f, .943f, .891f, .857f, .839f, .829f, .878f, .918f,
        .865f, .834f, .855f, .797f, .695f, .655f, .629f, .560f,
        .470f, .364f, .255f, .208f, .174f, .15f, .145f, .204f,
        .345f, .478f, .618f, .742f, .852f, .941f, .998f, 1.027f
    };

    static float RollSample(int channel, float frame)
    {
        int i = Mathf.FloorToInt(frame);
        float t = frame - i;
        float At(int index)
        {
            if (channel < 0) return RollSupport[Mathf.Clamp(index, 0, RollSupport.Length - 1)];
            return RollKeys[Mathf.Clamp(index, 0, RollKeys.GetLength(0) - 1), channel];
        }
        float a = At(i - 1), b = At(i), c = At(i + 1), d = At(i + 2);
        return b + .5f * t * (c - a + t * (2*a - 5*b + 4*c - d + t * (3*(b-c) + d-a)));
    }

    void Roll(float progress, float mix, Vector3 travel)
    {
        // Keep the camera and controls upright. For the rear hemisphere use
        // the reverse shoulder transfer instead of turning through 180 degrees.
        bool reverse = travel.z < -.0001f;
        if (reverse) travel = -travel;
        float heading = Mathf.Atan2(travel.x, travel.z) * Mathf.Rad2Deg;
        float frame = (reverse ? 1 - progress : progress) * (RollKeys.GetLength(0) - 1);
        float tuck = Mathf.Clamp01(Mathf.Min(frame, 16 - frame) / 5);
        // Spread the larger quarter turn over the full tuck and recovery,
        // keeping the torso aligned while the shoulder is on the ground.
        float alignFrames = Mathf.Lerp(4, 5.5f, Mathf.Abs(travel.x));
        float align = Mathf.SmoothStep(0, 1, Mathf.Min(frame, 16 - frame) / alignFrames);
        Quaternion yaw = Quaternion.AngleAxis(heading * align, Vector3.up);
        float Key(int k) => RollSample(k, frame);
        void Pose(Transform bone, Quaternion rotation) =>
            bone.localRotation = Quaternion.Slerp(bone.localRotation, rotation, mix);

        // Tuck the chin away from the floor, transferring weight diagonally
        // over the free shoulder as the carrying hand draws in to the chest.
        Pose(hips, Quaternion.AngleAxis(Key(0), Vector3.right) * Quaternion.AngleAxis(Key(1), Vector3.forward));
        hips.localRotation = yaw * hips.localRotation;
        Vector3 p = new Vector3(.075f * tuck, RollSample(-1, frame * 2) - movement.groundHeight, 0);
        if (heavySelected) p.y += .073f * tuck;
        hips.localPosition = Vector3.Lerp(hips.localPosition, yaw * p, mix);
        Pose(chest, Quaternion.Euler(Key(2), 0, 0));
        Pose(head, Quaternion.Euler(Key(3), 18 * tuck, 8 * tuck));
        for (int i = 0; i < 2; i++)
        {
            float s = i == 0 ? -1 : 1;
            int k = 4 + i * 3, j = 10 + i * 2;
            Pose(thighs[i], Quaternion.AngleAxis(7 * s, Vector3.forward) * Quaternion.AngleAxis(Key(k), Vector3.right));
            Pose(calves[i], Quaternion.Euler(Key(k + 1), 0, 0));
            Pose(feet[i], Quaternion.Euler(Key(k + 2), 8 * s, 0));
            Pose(arms[i], Quaternion.Euler(Key(j), 0, 7 * s));
            Pose(elbows[i], Quaternion.Euler(Key(j + 1), 0, -8 * s));
            Pose(hands[i], i == 0 ? Quaternion.identity : Quaternion.Euler(82, 0, 0) * ScoutGear.PalmRotation);
            Pose(skirts[i], Quaternion.Euler(Key(14), 0, 8 * s));
            Pose(hems[i], Quaternion.Euler(.26f * Key(14), 0, 0));
        }
    }

    static float Rock(float pitch)
    {
        float r = pitch * Mathf.Deg2Rad;
        return .150485f * Mathf.Sin(r) + (r > 0 ? .242985f : -.106864f) * (1 - Mathf.Cos(r));
    }

    // Analytic two-link solution in the pelvis frame. The rig's calf and ankle
    // have a small lateral offset, so roll around the hip before bending the knee.
    void PoseLeg(int i, Quaternion inverse, Vector3 pelvis)
    {
        FootPose pose = poses[i];
        Vector3 p = inverse * (pose.point - pelvis) - thighs[i].localPosition;
        Vector3 upper = calves[i].localPosition;
        Vector3 lower = feet[i].localPosition;
        float x = upper.x + lower.x;
        float height = Mathf.Sqrt(Mathf.Max(0, p.x * p.x + p.y * p.y - x * x));
        float roll = Mathf.Atan2(p.x, -p.y) - Mathf.Atan2(x, height);
        float cosine = (height * height + p.z * p.z - upper.y * upper.y - lower.y * lower.y) / (2 * upper.y * lower.y);
        float knee = Mathf.Acos(Mathf.Clamp(cosine, -1, 1));
        float pitch = Mathf.Atan2(-p.z, height) - Mathf.Atan2(-lower.y * Mathf.Sin(knee), -upper.y - lower.y * Mathf.Cos(knee));
        var thigh = Quaternion.AngleAxis(roll * Mathf.Rad2Deg, Vector3.forward) *
            Quaternion.AngleAxis(pitch * Mathf.Rad2Deg, Vector3.right);
        var shin = Quaternion.AngleAxis(knee * Mathf.Rad2Deg, Vector3.right);
        var ankle = Quaternion.Inverse(thigh * shin) * inverse * pose.rotation;
        thighs[i].localRotation = Quaternion.Slerp(thigh, Quaternion.Euler(-9, 0, i == 0 ? -10 : 10), fall);
        calves[i].localRotation = Quaternion.Slerp(shin, Quaternion.Euler(13, 0, 0), fall);
        feet[i].localRotation = Quaternion.Slerp(ankle, Quaternion.identity, fall);
    }
}
}
