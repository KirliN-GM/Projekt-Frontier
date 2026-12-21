namespace Frontier.Campaign
{
using UnityEngine;

public sealed partial class ScoutMotion
{
    // Values describe the knee drop, the delay before the torso follows and
    // which shoulder leads. A negative tilt ends on the back, positive prone.
    readonly struct Collapse
    {
        public readonly float seconds, tilt, turn, sink, delay, spread;
        public Collapse(float seconds, float tilt, float turn, float sink, float delay, float spread)
        {
            this.seconds=seconds; this.tilt=tilt; this.turn=turn;
            this.sink=sink; this.delay=delay; this.spread=spread;
        }
    }

    static Collapse Style(FrontierRole role)
    {
        switch (role)
        {
            case FrontierRole.Assault:    return new Collapse(.85f, 90, 12, .23f, .10f, 62); // reach forward
            case FrontierRole.Medic:      return new Collapse(1.13f, 90,-30,.47f, .34f, 32); // knees first
            case FrontierRole.Technician: return new Collapse(1.04f,-90,-49,.36f, .24f, 29); // twist to the left
            case FrontierRole.Heavy:      return new Collapse(1.23f,-90,  4,.42f, .27f, 55); // wide stance
            default:                      return new Collapse(.79f,-90, 36, .19f, .08f, 72); // roll right
        }
    }

    int seenImpact;
    float hitAge, hitStrength, reaction, deathAge, airDrop, deathTime, deathTurn;
    Vector3 recoilAxis;
    Quaternion groundFrame;
    Collapse collapse;

    static float EaseReaction(float a, float b, float t) =>
        Mathf.SmoothStep(0f,1f,Mathf.InverseLerp(a,b,t));

    static float ImpactScale(float loss, float maximum) =>
        Mathf.Clamp01(1.9f*Mathf.Sqrt(Mathf.Max(0,loss)/Mathf.Max(1f,maximum)));

    static float HitPulse(float t) =>
        EaseReaction(0,.044f,t)*(1f-EaseReaction(.05f,.34f,t));

    void ResetReactions()
    {
        seenImpact = health ? health.ImpactSequence : 0;
        hitAge = hitStrength = reaction = deathAge = airDrop = deathTime = fall = 0;
        recoilAxis = Vector3.back;
    }

    float UpdateReactions(float dt)
    {
        if (seenImpact != health.ImpactSequence)
        {
            seenImpact = health.ImpactSequence;
            recoilAxis = transform.InverseTransformDirection(health.ImpactImpulse).normalized;
            if (recoilAxis.sqrMagnitude < .01f) recoilAxis = Vector3.back;
            hitStrength = Mathf.Max(reaction,ImpactScale(health.ImpactLoss,health.MaxHealth));
            hitAge = Mathf.Min(.044f,dt + .044f*reaction);
        }
        else hitAge += dt;
        if (dead)
        {
            if (deathAge == 0) StartCollapse();
            deathAge += dt;
            deathTime = Mathf.Clamp01((deathAge - .45f*Mathf.Sqrt(airDrop/14f))/collapse.seconds);
            fall = EaseReaction(0,.3f,deathTime);
        }
        reaction = hitStrength*HitPulse(hitAge)*(1f-fall);
        return reaction;
    }

    void ReactToHit()
    {
        if (reaction <= 0) return;
        Vector3 r = recoilAxis * (reaction * (heavySelected ? .72f : 1f));
        chest.localRotation *= Quaternion.Euler(16*r.z - 5*r.y, -9*r.x, -17*r.x);
        head.localRotation *= Quaternion.Euler(-8*r.z, 7*r.x, 6*r.x);
    }

    // Only the rendered rig falls. Movement and the respawn timer remain
    // controlled by the gameplay components, even when killed mid-jump.
    void StartCollapse()
    {
        collapse = Style(dressedRole);
        deathTurn = collapse.turn + recoilAxis.x * 22f;
        Vector3 foot = transform.position - Vector3.up*movement.groundHeight;
        float floor = movement.SupportHeight;
        groundFrame = Quaternion.identity;
        if (footingMask==0) footingMask=LayerMask.GetMask("Ground","ArenaObstacle");
        if (Physics.Raycast(foot+Vector3.up*.12f,Vector3.down,out var surface,12f,footingMask,QueryTriggerInteraction.Ignore)
            && surface.normal.y > .55f)
        {
            floor = surface.point.y;
            groundFrame = Quaternion.FromToRotation(Vector3.up,transform.InverseTransformDirection(surface.normal));
        }
        airDrop = Mathf.Max(0,foot.y-floor);
    }

    void PoseDeath()
    {
        float t = deathTime;
        float kneel = EaseReaction(0,.37f,t);
        float tip = EaseReaction(collapse.delay,.77f,t);
        float land = EaseReaction(.51f,.82f,t);
        float bounce = EaseReaction(.77f,.85f,t)*(1f-EaseReaction(.85f,1,t));
        float sign = Mathf.Sign(collapse.tilt);
        float height = Mathf.Lerp(rest.y + movement.groundHeight - collapse.sink*kneel,
            heavySelected ? .23f : .173f,tip) + (heavySelected ? .024f : .047f)*bounce;
        Quaternion frame = groundFrame*Quaternion.Euler(0, deathTurn*EaseReaction(0,.7f,t),0);
        Vector3 seat = frame*new Vector3(0,height,sign*.29f*tip - .12f*kneel*(1-tip));
        seat.y -= movement.groundHeight;
        hips.localPosition = Vector3.Lerp(hips.localPosition,seat,fall)
            - Vector3.up*Mathf.Min(airDrop,14f*deathAge*deathAge);
        hips.localRotation = Quaternion.Slerp(hips.localRotation,frame*Quaternion.Euler(
            collapse.tilt*tip - sign*4*bounce,0,-.3f*deathTurn*(1-tip)),fall);
        float fold = kneel*(1-tip);
        BlendJoint(chest, 23*fold - 4*sign*bounce, -deathTurn*.42f*(1-land),0,fall);
        BlendJoint(head, 19*fold - sign*8*bounce, Mathf.Sign(deathTurn)*42*land, 0,fall);
        Vector3 floor = transform.position - Vector3.up*(movement.groundHeight+airDrop);
        Vector3 normal = transform.rotation*(groundFrame*Vector3.up);
        for (int i=0;i<2;i++)
        {
            float side = i==0 ? -1 : 1;
            float bend = (38+collapse.sink*71)*fold;
            float relax = (sign>0 ? 4 : 11) + (i==0 ? 2 : 0);
            BlendJoint(thighs[i],-bend-relax*tip,0,side*(heavySelected ? 19 : 10),fall);
            BlendJoint(calves[i],2*bend + (2*relax+3)*tip,0,0,fall);
            BlendJoint(feet[i],-bend*.64f,side*21,0,fall);
            float reach = (sign>0 ? 72 : 26)*(1-land);
            BlendJoint(arms[i],-reach,0,side*(collapse.spread + 12*fold - 9*land),fall);
            BlendJoint(elbows[i],Mathf.Lerp(-48,sign>0 ? -4 : -14,land),0,side*9,fall);
            BlendJoint(hands[i],0,0,0,fall);
            // Stop the inner knee, elbow and wrist on the support plane,
            // retaining bone lengths through the transition to the final pose.
            AboveFloor(thighs[i],calves[i],floor,normal,.085f);
            AboveFloor(calves[i],feet[i],floor,normal,sign>0 ? .115f+.09f*tip : .115f);
            AboveFloor(arms[i],elbows[i],floor,normal,.085f);
            AboveFloor(elbows[i],hands[i],floor,normal,i==1 ? .13f : .065f);
        }
        hands[1].rotation = Quaternion.Slerp(hands[1].rotation,
            transform.rotation*frame*Quaternion.Euler(0,sign>0 ? 148 : 30,90)*ScoutGear.PalmRotation,land);
    }

    static void AboveFloor(Transform joint,Transform end,Vector3 floor,Vector3 up,float clearance)
    {
        float rise = clearance - Vector3.Dot(joint.position-floor,up);
        Vector3 limb = end.position-joint.position;
        if (Vector3.Dot(limb,up)>=rise) return;
        Vector3 plane = Vector3.ProjectOnPlane(limb,up);
        if (plane.sqrMagnitude < .000001f) plane = Vector3.ProjectOnPlane(joint.right,up);
        float reach = Mathf.Sqrt(Mathf.Max(0,limb.sqrMagnitude-rise*rise));
        Vector3 corrected = plane.normalized*reach + up*rise;
        joint.rotation = Quaternion.FromToRotation(limb,corrected)*joint.rotation;
    }

    static void BlendJoint(Transform joint,float pitch,float yaw,float roll,float weight)
    {
        joint.localRotation = Quaternion.Slerp(joint.localRotation,Quaternion.Euler(pitch,yaw,roll),weight);
    }

#if UNITY_EDITOR
    internal static void VerifyReactions()
    {
        if (ImpactScale(0,100)!=0 || ImpactScale(10,200)>=ImpactScale(10,100) ||
            ImpactScale(100,100)!=1 || HitPulse(0)!=0 || HitPulse(.045f)<.99f || HitPulse(.34f)!=0)
            throw new System.InvalidOperationException("Impact strength or timing is invalid.");
        for (int i=0;i<5;i++)
        {
            var c = Style((FrontierRole)i);
            if (c.seconds<.6f || c.seconds>1.5f || Mathf.Abs(c.tilt)!=90 ||
                EaseReaction(c.delay,.77f,0)!=0 || EaseReaction(c.delay,.77f,1)!=1)
                throw new System.InvalidOperationException("Collapse does not settle horizontally.");
            for (int j=0;j<i;j++)
                if (Style((FrontierRole)j).turn==c.turn)
                    throw new System.InvalidOperationException("Duplicate collapse direction.");
        }
    }
#endif
}
}
