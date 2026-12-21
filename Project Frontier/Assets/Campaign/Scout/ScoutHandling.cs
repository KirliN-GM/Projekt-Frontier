namespace Frontier.Campaign
{
using UnityEngine;

public sealed partial class ScoutMotion
{
    float exchange = -1, exchangeWeight;
    bool cell;

    void ResetHandling()
    {
        exchange = -1;
        exchangeWeight = 0;
        if (action) action.ResetReload();
        gear?.SetReload(-1, false);
    }

    void UpdateHandling(float dt)
    {
        bool ready = action && action.isActiveAndEnabled && !dead && !movement.IsDodging &&
            !movement.IsSliding && !movement.IsJumping && !HeavyPilot.Charging;
        if (!ready && action) action.ResetReload();
        float t = ready ? action.ReloadProgress : -1;
        cell = action && action.LaserFeed;
        if (t >= 0)
        {
            exchange = t;
            exchangeWeight = 1;
        }
        else
        {
            // Mirror the cartridge's 100 ms settling motion on interruption.
            exchangeWeight = dead ? 0 : Mathf.MoveTowards(exchangeWeight, 0, dt * 10);
            if (exchangeWeight <= 0) exchange = -1;
        }
        gear?.SetReload(t, cell);
    }

    static float RampGrip(float t, float a, float b) =>
        Mathf.SmoothStep(0, 1, Mathf.InverseLerp(a,b,t));

    void SupportPose(ref Vector3 grip, ref Quaternion orientation, out Vector3 contact, out Quaternion palm)
    {
        AlignGrip(dressedRole, cell, exchange, exchangeWeight, ref grip, ref orientation, out contact, out palm);
    }

    static void AlignGrip(FrontierRole role, bool laser, float t, float fade, ref Vector3 grip,
        ref Quaternion orientation, out Vector3 contact, out Quaternion palm)
    {
        bool titan = role == FrontierRole.Heavy;
        contact = titan ? ScoutGear.CycloneSupportCenter : ScoutGear.SupportCenter;
        palm = ScoutGear.SupportRotation;
        // The forearm rests further along the long barrel. The SMG has a short handguard.
        if (!titan)
        {
            contact.z = role switch
            {
                FrontierRole.Scout => .212f,
                FrontierRole.Medic => .151f,
                FrontierRole.Technician => .174f,
                _ => .187f
            };
            contact.y += .017f;
        }
        if (t < 0 || fade <= 0) return;
        float hold = RampGrip(t,0,.19f) * (1 - RampGrip(t,.77f,1)) * fade;
        float grasp = RampGrip(t,0,.20f) * (1 - RampGrip(t,.76f,1)) * fade;
        float pull = RampGrip(t,.2f,.45f) * (1 - RampGrip(t,.5f,.68f));
        float lockIn = RampGrip(t,.67f,.72f) * (1 - RampGrip(t,.72f,.81f));
        // Roll the magazine well towards the off hand. The other hand retains
        // the grip and absorbs the small impulse as the magazine latches.
        float roll = titan ? -31 : laser ? -48 : -38;
        var turn = Quaternion.Euler((titan ? -6 : -9) + 3*pull - 3*lockIn, titan ? 12 : 21, roll);
        var pocket = titan ? new Vector3(.334f,-.163f,.297f) : new Vector3(.084f,-.174f,.298f);
        pocket.y += .012f * pull + .014f * lockIn;
        grip = Vector3.Lerp(grip, pocket, hold);
        orientation = Quaternion.Slerp(orientation, turn, hold);
        var seated = ScoutGear.FeedContact(role, 0, laser);
        var feed = Vector3.Lerp(seated, ScoutGear.FeedContact(role, t, laser), fade);
        contact = Vector3.Lerp(contact, feed, grasp);
        // Sweep under the handguard on the way in and out, never through it.
        contact += new Vector3(-.044f,-.043f,0) * (4*grasp*(1-grasp));
        float tilt = RampGrip(t,.29f,.45f) * (1 - RampGrip(t,.50f,.62f)) * fade;
        var cartridge = Quaternion.Euler(tilt*(laser ? -16 : 12), tilt*15, tilt*(titan ? -11 : 18));
        palm = Quaternion.Slerp(palm, cartridge * Quaternion.Euler(-14,28,81) * Quaternion.Euler(-90,0,0), grasp);
    }

    // Both wrist targets move with the same rigid gun. Find its nearest position
    // inside both reach spheres, including at a steep pitch or while strafing.
    static Vector3 FitGrip(Vector3 target, Vector3 left, float l, Vector3 right, float r)
    {
        Vector3 u = target - left, v = target - right;
        if (u.sqrMagnitude <= l*l && v.sqrMagnitude <= r*r) return target;
        var a = left + Vector3.ClampMagnitude(u,l);
        if ((a-right).sqrMagnitude <= r*r) return a;
        var b = right + Vector3.ClampMagnitude(v,r);
        if ((b-left).sqrMagnitude <= l*l) return b;
        Vector3 axis = right - left;
        float d = axis.magnitude;
        // If a custom rig cannot span the weapon, prioritise the trigger.
        if (d >= l+r || d < .00001f) return right + (left-right).normalized*r;
        axis /= d;
        float x = (l*l-r*r+d*d)/(2*d);
        Vector3 center = left + x*axis;
        Vector3 radial = Vector3.ProjectOnPlane(target-center,axis);
        if (radial.sqrMagnitude < .000001f)
            radial = Vector3.Cross(axis, Mathf.Abs(axis.y) < .9f ? Vector3.up : Vector3.forward);
        return center + radial.normalized*Mathf.Sqrt(Mathf.Max(0,l*l-x*x));
    }

#if UNITY_EDITOR
    [UnityEditor.MenuItem("Frontier/Test animacji postaci")]
    public static void VerifyAnimations()
    {
        VerifyFooting();
        VerifyReactions();
        ReloadGesture.Verify();
        VerifyAir();
        VerifyIdle();
        VerifyGestures();
        VerifyStow();
        Frontier.Campaign.ReloadAudio.Verify();
        int samples = VerifyGrips();
        Debug.Log("Frontier / Animacje postaci OK / 5 klas, skok, lądowanie, bezczynność, interakcje, umiejętności, zmiana broni, dźwięk, podłoże, trafienia, śmierć, przeładowanie, chwyt x " + samples);
    }

    internal static int VerifyGrips()
    {
        int count = 0;
        for (int c=0;c<5;c++)
        for (int type=0;type<2;type++)
        for (int pitch=-75;pitch<=75;pitch+=25)
        for (int step=-1;step<=100;step++)
        {
            var role = (FrontierRole)c;
            bool titan = role == FrontierRole.Heavy;
            float t = step*.01f;
            float max = titan ? .654f : .554f;
            var shoulder = Quaternion.Euler(12,25,-7) * Vector3.right * (titan ? .30f : .228f);
            var rot = Quaternion.Euler(pitch,0,0);
            var goal = Quaternion.Euler(.46f*pitch,0,0) * (titan ?
                new Vector3(.49f,-.18f,.398f) : new Vector3(.145f,-.133f,.386f));
            AlignGrip(role,type==1,t,1,ref goal,ref rot,out var contact,out var palm);
            Vector3 a = rot*(palm*ScoutGear.Socket - contact) - shoulder;
            Vector3 b = rot*(ScoutGear.PalmRotation*ScoutGear.Socket) + shoulder;
            Vector3 fit = FitGrip(goal,a,max,b,max);
            float l = (fit-a).magnitude, r = (fit-b).magnitude;
            if (!(l <= max+.0001f && r <= max+.0001f && l > .047f && r > .047f) ||
                (step>=20 && step<=76 && (contact - ScoutGear.FeedContact(role,t,type==1)).sqrMagnitude > .000001f))
                throw new System.InvalidOperationException("Grip " + role + " at " + pitch + "/" + t + " " + l + "/" + r);
            count++;
        }
        return count;
    }
#endif
}
}