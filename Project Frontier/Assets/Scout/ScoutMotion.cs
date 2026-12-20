using UnityEngine;

[DefaultExecutionOrder(40)]
public sealed class ScoutMotion : MonoBehaviour
{
    internal int BootContact => Mathf.FloorToInt(phase / Mathf.PI + .5f) & 1;
    public Transform hips, chest, head;
    public Transform[] thighs, calves, feet, arms, elbows, hands, skirts, hems;
    public PlayerMovement movement;
    public PlayerHealth health;
    public WeaponShooting action;
    Vector3 previous, rest;
    float phase, stride, airborne, lean, fall, lastYaw, yawRate, sidestep, forward, clock;
    float lastHit, healthBefore;
    Vector2 cloth, velocity;

    void Awake()
    {
        rest = hips.localPosition;
        previous = transform.position;
        lastYaw = transform.eulerAngles.y;
        healthBefore = health.CurrentHealth;
    }

    void LateUpdate()
    {
        float dt = Time.deltaTime;
        if (dt <= 0) return;
        clock += dt;
        Vector3 delta = transform.InverseTransformDirection(transform.position - previous);
        previous = transform.position;
        delta.y = 0;
        if (delta.sqrMagnitude > 2.25f) delta = Vector3.zero;
        float speed = Mathf.Clamp01(delta.magnitude / dt / movement.moveSpeed);
        float k = 1 - Mathf.Exp(-14 * dt);
        yawRate = Mathf.Lerp(yawRate, Mathf.Clamp(Mathf.DeltaAngle(lastYaw, transform.eulerAngles.y) / dt / 120, -1, 1), k);
        lastYaw = transform.eulerAngles.y;
        if (health.CurrentHealth < healthBefore) lastHit = .2f;
        healthBefore = health.CurrentHealth;
        lastHit = Mathf.Max(0, lastHit - dt);
        fall = Mathf.MoveTowards(fall, health.IsDead ? 1 : 0, dt * 2.8f);
        stride = Mathf.Lerp(stride, speed, k);
        airborne = Mathf.Lerp(airborne, movement.IsJumping ? 1 : 0, k);
        float roll = movement.DodgeProgress;
        lean = Mathf.SmoothStep(0, 1, Mathf.Min(roll, 1-roll) * 5f);
        Vector3 dir = delta.normalized;
        sidestep = Mathf.Lerp(sidestep, dir.x, k);
        forward = Mathf.Lerp(forward, dir.z, k);
        phase += delta.magnitude * 2.15f + Mathf.Abs(yawRate) * dt * 6;
        float step = Mathf.Sin(phase), bounce = Mathf.Abs(Mathf.Cos(phase));
        float walk = Mathf.Max(stride, .32f*Mathf.Abs(yawRate)) * (1-airborne) * (1-fall) * (1-lean);
        float breath = Mathf.Sin(clock * 2.7f);
        hips.localPosition = rest + new Vector3(.026f * step * walk, .009f * breath - .06f * bounce * walk - .31f * lean - .76f * fall, 0);
        hips.localRotation = Quaternion.Euler(-87*fall, -8*step*walk, 3*step*walk - lean*sidestep*20);
        // Rotate the rig around a horizontal axis while the camera and collider stay upright.
        if (movement.IsDodging)
        {
            Vector3 local = transform.InverseTransformDirection(movement.DodgeDirection);
            Vector3 axis = Vector3.Cross(Vector3.up, local).normalized;
            hips.localRotation = Quaternion.AngleAxis(360 * Mathf.SmoothStep(0, 1, roll), axis) * hips.localRotation;
        }
        chest.localRotation = Quaternion.Euler(3 + 9*stride + 55*lean + 6*airborne - lastHit*60,
            16*step*walk, -5*yawRate - 6*sidestep);
        head.localRotation = Quaternion.Euler(-7*stride + breath*1.6f + 32*lean + 18*fall, 10*yawRate - 8*step*walk, 0);
        Vector2 target = new Vector2(-14*sidestep - 16*yawRate, 5 + 21*forward + 22*airborne + 16*lean);
        cloth = Vector2.SmoothDamp(cloth, target, ref velocity, .155f);
        if(action) action.Pose(stride,step);
        for (int i=0; i<2; i++)
        {
            float s = i==0 ? -1 : 1;
            float swing = s*step*walk;
            float bend = Mathf.Max(0, s*Mathf.Cos(phase)) * walk;
            thighs[i].localRotation = Quaternion.Euler(-38*swing*forward - 16*bend - (29+s*18)*airborne - 105*lean - 9*fall, 0, 30*swing*sidestep + s*(2+lean*13));
            calves[i].localRotation = Quaternion.Euler(4 + 56*bend + 45*airborne + 128*lean + 13*fall,0,0);
            feet[i].localRotation = Quaternion.Euler(-22*bend + 10*swing*forward - 9*lean,0,0);
            arms[i].localRotation = Quaternion.Euler(26*swing*forward - 62*lean,0,s*(9+25*airborne+21*fall));
            elbows[i].localRotation = Quaternion.Euler(-13-35*stride-65*lean-5*breath, s*4,-s*6);
            // Stable carry pose, independent of shot timing.
            float hold = (1-lean)*(1-fall);
            Vector3 targetHand = chest.TransformPoint(i==0 ? new Vector3(.02f,.034f,.475f) : new Vector3(.155f,.003f,.226f));
            if(action) targetHand=action.Hand(i,targetHand);
            Vector3 reach = targetHand-arms[i].position;
            float upper=elbows[i].localPosition.magnitude, lower=hands[i].localPosition.magnitude;
            float distance=Mathf.Clamp(reach.magnitude,.01f,upper+lower-.001f);
            float along=(upper*upper-lower*lower+distance*distance)/(2*distance);
            Vector3 pole=Vector3.ProjectOnPlane(chest.TransformDirection(new Vector3(s*.7f,-1,0)),reach).normalized;
            Vector3 joint=reach.normalized*along+pole*Mathf.Sqrt(Mathf.Max(0,upper*upper-along*along));
            Quaternion lift=Quaternion.FromToRotation(elbows[i].position-arms[i].position,joint);
            arms[i].rotation=Quaternion.Slerp(arms[i].rotation,lift*arms[i].rotation,hold);
            Quaternion bendArm=Quaternion.FromToRotation(hands[i].position-elbows[i].position,targetHand-elbows[i].position);
            elbows[i].rotation=Quaternion.Slerp(elbows[i].rotation,bendArm*elbows[i].rotation,hold);
            hands[i].localRotation = Quaternion.Euler(5*breath,0,s*3);
            skirts[i].localRotation = Quaternion.Euler(Mathf.Lerp(Mathf.Max(0,cloth.y*.54f+12*swing),-73,lean),5*s*step*walk,cloth.x*.6f+s*(4+4*walk));
            hems[i].localRotation = Quaternion.Euler(Mathf.Lerp(cloth.y*.68f+7*Mathf.Sin(phase+s)*walk+2*breath,103,lean),0,cloth.x*.4f+s*(3+airborne*8));
        }
    }
}
