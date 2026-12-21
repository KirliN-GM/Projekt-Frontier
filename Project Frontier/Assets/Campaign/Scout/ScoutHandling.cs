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

    // Offsets live on the visible skeleton only. Pelvis and grip distances
    // are in metres, torso and weapon roll in degrees. The stock travels first,
    // then the shoulder absorbs the impulse and the stock settles back.
    struct FirePose
    {
        internal Vector3 pelvis, torso, neck, grip;
        internal float roll, kick;
    }

    static FirePose SampleFire(FrontierRole role, float age, float brace, float weight,
        float travel, float flash, bool laser)
    {
        if (weight <= 0 || (brace <= 0 && flash <= 0)) return new FirePose { kick=flash };
        Vector3 seat, spine, hold;
        float cant, strength, returnTime;
        switch (role)
        {
            case FrontierRole.Scout:
                // Long sight line. Sink onto the rear leg, cheek against the stock.
                seat=new(-.023f,-.062f,-.022f); spine=new(8,10,-7);
                hold=new(-.035f,.028f,.018f); cant=-2; strength=1.14f; returnTime=.15f;
                break;
            case FrontierRole.Assault:
                // Square the shoulders and drive the rifle forward in bursts.
                seat=new(.006f,-.041f,.038f); spine=new(12,-11,2);
                hold=new(-.015f,.009f,.034f); cant=3; strength=.87f; returnTime=.097f;
                break;
            case FrontierRole.Medic:
                // Tuck the compact stock in and keep the off side free.
                seat=new(.026f,-.019f,-.004f); spine=new(3,5,7);
                hold=new(-.042f,-.018f,-.056f); cant=-12; strength=.53f; returnTime=.069f;
                break;
            case FrontierRole.Technician:
                // Take the belt-fed receiver's weight on the support side.
                seat=new(-.039f,-.074f,.014f); spine=new(7,-4,-8);
                hold=new(.032f,-.034f,-.024f); cant=8; strength=1.04f; returnTime=.124f;
                break;
            default:
                // Counterbalance the rotary yoke. The capacitor has less kick.
                seat=new(-.052f,-.083f,.028f); spine=new(9,-15,4);
                hold=new(-.027f,-.011f,.021f); cant=-4;
                strength=laser ? .58f : .91f; returnTime=.108f;
                break;
        }
        float set = brace * weight;
        float planted = set * (1-.62f*travel);
        float stroke = 1-RampGrip(age,.005f,returnTime);
        float rebound = RampGrip(age,.61f*returnTime,returnTime)
            * (1-RampGrip(age,returnTime,1.42f*returnTime));
        float shoulder = strength * set * (.2f+.8f*RampGrip(age,0,.033f))
            * (1-RampGrip(age,.04f,returnTime+.072f));
        Vector3 turn = spine*set + new Vector3(-4.4f,3.8f,-2.1f)*shoulder;
        return new FirePose
        {
            pelvis = seat*planted + new Vector3(0,-.009f,-.015f)*shoulder,
            torso = turn,
            neck = new Vector3(-.72f*turn.x,-turn.y,-.46f*turn.z),
            grip = hold*set,
            roll = cant*set - 3.2f*shoulder,
            kick = Mathf.Lerp(flash,strength*(stroke-.095f*rebound),weight)
        };
    }

    static void SeatWeapon(in FirePose pose, Quaternion pivot, ref Vector3 grip, ref Quaternion orientation)
    {
        grip += pivot * pose.grip;
        // Roll about the sight axis, preserving its direction. Both wrist
        // targets are computed afterwards on the same rigid weapon.
        if (pose.roll!=0) orientation *= Quaternion.AngleAxis(pose.roll,Vector3.forward);
        grip += orientation * Vector3.back * (.078f*pose.kick);
    }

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
        int fired = VerifyFire();
        int samples = VerifyGrips();
        Debug.Log($"Frontier / Animacje postaci OK / 5 klas, skok, lądowanie, bezczynność, interakcje, umiejętności, zmiana broni, dźwięk, podłoże, trafienia, śmierć, przeładowanie, chwyt x {samples}, walka x {fired}");
    }

    static int VerifyFire()
    {
        int count=0;
        var roles=(FrontierRole[])System.Enum.GetValues(typeof(FrontierRole));
        foreach (var role in roles)
        {
            bool titan=role==FrontierRole.Heavy;
            var start=SampleFire(role,0,1,1,0,1,false);
            var absorb=SampleFire(role,.034f,1,1,0,1,false);
            var settled=SampleFire(role,.23f,1,1,0,0,false);
            var running=SampleFire(role,.23f,1,1,1,0,false);
            var clear=SampleFire(role,0,1,0,0,0,false);
            if (start.kick<.5f || absorb.kick>=start.kick || settled.kick!=0 ||
                absorb.pelvis.z>=start.pelvis.z || start.pelvis.z>=settled.pelvis.z ||
                running.pelvis.sqrMagnitude>=settled.pelvis.sqrMagnitude ||
                clear.torso!=Vector3.zero || clear.grip!=Vector3.zero || clear.pelvis!=Vector3.zero ||
                clear.kick!=0 || clear.roll!=0 ||
                (titan && SampleFire(role,0,1,1,0,1,true).kick>=start.kick))
                throw new System.InvalidOperationException("Recoil, recovery or interruption: "+role);
            foreach (var other in roles)
            {
                if (other==role) break;
                var test=SampleFire(other,.23f,1,1,0,0,false);
                if ((settled.torso-test.torso).sqrMagnitude<9 || (settled.grip-test.grip).sqrMagnitude<.0001f)
                    throw new System.InvalidOperationException($"Identical firing stance: {role}/{other}");
            }
            float max=titan ? .654f : .554f;
            foreach (int fps in new[] { 30,60,120 })
            foreach (int pitch in new[] { -75,0,75 })
            foreach (int travel in new[] { 0,1 })
            for (int step=0;step<=fps/2;step++)
            {
                float t=step/(float)fps;
                var fire=SampleFire(role,t,1,1,travel,1,false);
                var spine=Quaternion.Euler(12,25,-7)*Quaternion.Euler(fire.torso);
                var shoulder=spine*Vector3.right*(titan ? .30f : .228f);
                var sight=Quaternion.Euler(pitch,0,0);
                var pivot=Quaternion.Euler(.46f*pitch,0,0);
                var goal=pivot*(titan ? new Vector3(.49f,-.18f,.398f) : new Vector3(.145f,-.133f,.386f));
                var rot=sight;
                if (titan) fire.kick*=.42f;
                SeatWeapon(fire,pivot,ref goal,ref rot);
                AlignGrip(role,false,-1,0,ref goal,ref rot,out var contact,out var palm);
                var left=rot*(palm*ScoutGear.Socket-contact)-shoulder;
                var right=rot*(ScoutGear.PalmRotation*ScoutGear.Socket)+shoulder;
                var fit=FitGrip(goal,left,max,right,max);
                float l=(fit-left).magnitude, r=(fit-right).magnitude;
                if (!(l<=max+.0001f && r<=max+.0001f && l>.047f && r>.047f &&
                    (rot*Vector3.forward-sight*Vector3.forward).sqrMagnitude<.000001f &&
                    fire.pelvis.magnitude<.115f && fire.kick>=-.12f && fire.kick<=1.15f))
                    throw new System.InvalidOperationException($"Firing pose: {role}, pitch {pitch}, {fps} fps, frame {step}, {l}/{r}");
                count++;
            }
        }
        return count;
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
