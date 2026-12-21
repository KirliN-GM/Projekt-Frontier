namespace Frontier.Campaign
{
using UnityEngine;

public sealed partial class ScoutMotion
{
    internal enum Gesture { None, Gather, Operate, Wave, Orb, Special }

    // Wrist targets use fractions of the pilot's own arm length, measured
    // from the left shoulder. The same paths fit both skeletons.
    struct MotionCue
    {
        public Vector3 hand;
        public float roll, pitch, yaw, weight;
    }

    MotionCue cue, previousCue;
    Gesture gesture;
    float gestureAge, gestureSide;
    bool GestureActive => gesture != Gesture.None || cue.weight > 0;

    internal static void Interact(Component actor, Vector3 target, bool gather)
    {
        if (!actor) return;
        var local = actor.transform.InverseTransformDirection(target - actor.transform.position);
        float side = Mathf.Clamp(local.x / Mathf.Max(.4f, local.magnitude), -1, 1);
        PlayGesture(actor, gather ? Gesture.Gather : Gesture.Operate, side);
    }

    // Called only by successful gameplay actions, never by polling an input
    // button. No changes to cooldowns, movement, rewards or projectile timing.
    internal static void PlayGesture(Component actor, Gesture kind, float side = 0)
    {
        if (!actor) return;
        var radio = actor.GetComponentInParent<PilotRadio>();
        if (radio) radio.Act(kind);
        var rig = actor.GetComponentInChildren<ScoutMotion>();
        if (!rig || !rig.isActiveAndEnabled) return;
        // The support hand can interrupt a cosmetic magazine exchange.
        if (rig.action && rig.action.ReloadProgress >= 0) rig.action.ResetReload();
        rig.previousCue = rig.cue;
        rig.gesture = kind;
        rig.gestureAge = 0;
        rig.gestureSide = side;
        if (kind == Gesture.Special && HeavyPilot.Role == FrontierRole.Scout && rig.gear != null)
            rig.gear.CloakAt = Time.time + .35f;
    }

    void ResetGestures()
    {
        gesture = Gesture.None;
        previousCue = cue = default;
        if (gear != null) gear.CloakAt = 0;
    }

    static float CueDuration(Gesture kind, FrontierRole role) => kind switch
    {
        Gesture.Gather => .69f,
        Gesture.Operate => .63f,
        Gesture.Wave => role == FrontierRole.Heavy ? .41f : .52f,
        Gesture.Orb => role == FrontierRole.Heavy ? .76f : .46f,
        _ => .71f
    };

    static MotionCue SampleCue(Gesture kind, FrontierRole role, float t, float side)
    {
        float reach = RampGrip(t,.18f,.54f);
        float stroke = RampGrip(t,.18f,.37f) - RampGrip(t,.39f,.66f);
        Vector3 hand;
        float roll, pitch, yaw;
        if (kind == Gesture.Gather)
        {
            // Scoop, then draw the sample up to the chest.
            hand = Vector3.Lerp(new(.06f+.26f*side,-.74f,.56f), new(.19f,-.21f,.31f), RampGrip(t,.36f,.74f));
            pitch = 23 - 18*reach;
            yaw = 10 + 16*side;
            roll = 25 + 93*reach;
        }
        else if (kind == Gesture.Operate)
        {
            // Two deliberate touches on a console, with a small lateral shift.
            float tap = stroke + RampGrip(t,.48f,.64f) - RampGrip(t,.67f,.83f);
            hand = new(.04f+.24f*side-.12f*reach, -.14f+.13f*reach, .56f+.34f*tap);
            pitch = 6 + 4*tap;
            yaw = 11 + 12*side;
            roll = 47 - 27*reach;
        }
        else if (kind == Gesture.Special)
        {
            // Cloak switch at the temple, assault fist pump, healing pulse
            // swept towards the ground, or a palm-up drone launch.
            (hand,roll,pitch,yaw) = role switch
            {
                FrontierRole.Scout => (new Vector3(.10f,.21f,.21f+.15f*reach), 27f, 9f, -12f),
                FrontierRole.Assault => (new Vector3(-.25f,.19f+.54f*stroke,.39f), 91f, -7f, -15f),
                FrontierRole.Medic => (new Vector3(.16f-.64f*reach,.05f-.59f*reach,.53f), 13f, 15f, 8f),
                _ => (new Vector3(-.27f,-.24f+.61f*reach,.41f+.30f*reach), 149f, -6f, -9f)
            };
        }
        else if (role == FrontierRole.Heavy)
        {
            // Reinforce the charge pose, or crank the Cyclone's power lever.
            bool rush = kind == Gesture.Wave;
            hand = rush ? new(-.22f,.13f,.64f) : new(.20f,-.26f+.21f*stroke,.66f-.35f*reach);
            pitch = rush ? 15 : -7*reach;
            yaw = rush ? -10 : 9;
            roll = rush ? 32 : 85 + 49*reach;
        }
        else
        {
            // Class-specific launch planes for the two shared abilities.
            (float height,float width,float twist) = role switch
            {
                FrontierRole.Scout => (.22f,.46f,31f),
                FrontierRole.Assault => (-.02f,.72f,80f),
                FrontierRole.Medic => (-.33f,.54f,14f),
                _ => (.09f,.64f,137f)
            };
            bool wave = kind == Gesture.Wave;
            hand = wave ? new(.12f-width*reach,height,.57f) :
                new(-.14f+width*.27f,height*(1-reach),.39f+.55f*stroke);
            pitch = wave ? 7 : -5*stroke;
            yaw = wave ? 13-27*reach : 14*stroke;
            roll = twist + (wave ? 29*reach : -24*stroke);
        }
        return new MotionCue { hand=hand, roll=roll, pitch=pitch, yaw=yaw,
            weight=RampGrip(t,0,.2f)*(1-RampGrip(t,.72f,1)) };
    }

    void UpdateGestures(float dt)
    {
        if (!GestureActive) return;
        if (dead || MissionTravel.Busy || ShuttleFlight.Active) { ResetGestures(); return; }
        if ((StowActive && !carryPose.stored) || movement.IsDodging || movement.IsSliding || (action && action.ReloadProgress >= 0))
            gesture = Gesture.None;
        if (gesture == Gesture.None)
        {
            cue.weight = Mathf.MoveTowards(cue.weight,0,dt*12);
            return;
        }
        gestureAge += dt;
        float t = gestureAge / CueDuration(gesture,dressedRole);
        if (t >= 1) { ResetGestures(); return; }
        cue = SampleCue(gesture,dressedRole,t,gestureSide);
        if (previousCue.weight > 0 && t < .2f)
        {
            float mix = cue.weight;
            cue.hand = Vector3.Lerp(previousCue.hand,cue.hand,mix);
            cue.roll = Mathf.Lerp(previousCue.roll,cue.roll,mix);
            cue.pitch = Mathf.Lerp(previousCue.pitch,cue.pitch,mix);
            cue.yaw = Mathf.Lerp(previousCue.yaw,cue.yaw,mix);
            cue.weight = Mathf.Lerp(previousCue.weight,1,mix);
        }
    }

    void ApplyGesture()
    {
        float w = cue.weight;
        if (w <= 0) return;
        var frame = transform.rotation;
        var trigger = hands[1].position;
        var free = hands[0].position;
        var right = hands[1].rotation;
        var left = hands[0].rotation;
        // The trigger hand stays with the weapon while the torso leans.
        chest.localRotation *= Quaternion.Euler(w*cue.pitch,w*cue.yaw,0);
        head.localRotation *= Quaternion.Euler(-.33f*w*cue.pitch,-.42f*w*cue.yaw,0);
        var target = frame * cue.hand * Reach(0);
        var turn = Quaternion.LookRotation(target,frame*Vector3.up) *
            Quaternion.AngleAxis(cue.roll,Vector3.forward) * Quaternion.Euler(-90,0,0);
        var toWrist = Vector3.Lerp(free-arms[0].position,target,w);
        SolveArm(0,Vector3.ClampMagnitude(toWrist,Reach(0)),Quaternion.Slerp(left,turn,w),frame);
        // When the weapon is already stowed, let the sling follow the torso.
        if (!carryPose.stored)
            SolveArm(1,Vector3.ClampMagnitude(trigger-arms[1].position,Reach(1)),right,frame);
        if (firstPerson) gear?.PoseGesture(cue.hand,cue.roll,w);
    }

#if UNITY_EDITOR
    internal static void VerifyGestures()
    {
        int count = 0;
        var roles = new[] { FrontierRole.Scout, FrontierRole.Assault, FrontierRole.Medic,
                            FrontierRole.Technician, FrontierRole.Heavy };
        foreach (var role in roles)
        foreach (var kind in new[] { Gesture.Gather, Gesture.Operate, Gesture.Wave, Gesture.Orb, Gesture.Special })
        {
            if (role == FrontierRole.Heavy && kind == Gesture.Special) continue;
            if (kind is Gesture.Wave or Gesture.Orb or Gesture.Special)
            {
                var pose = SampleCue(kind,role,.36f,0);
                foreach (var other in roles)
                {
                    if (other == role) break;
                    var compare = SampleCue(kind,other,.36f,0);
                    if (pose.hand == compare.hand && pose.roll == compare.roll)
                        throw new System.InvalidOperationException($"Identical {kind} gesture: {role}/{other}");
                }
            }
            foreach (float side in new[] { -1f, 0f, 1f })
            for (int step=0;step<=100;step++)
            {
                var sample = SampleCue(kind,role,.01f*step,side);
                if (!(sample.hand.z > .1f && sample.hand.sqrMagnitude <= 1 &&
                    sample.weight >= 0 && sample.weight <= 1) ||
                    ((step==0 || step==100) && sample.weight != 0) ||
                    (step==50 && sample.weight != 1))
                    throw new System.InvalidOperationException($"Gesture {kind}/{role} at {step}%, side {side}");
                count++;
            }
        }
        Debug.Log($"Frontier / gestures / {count} samples OK");
    }
#endif
}

internal sealed partial class ScoutGear
{
    // AI loses the target immediately. Only the local model stays visible
    // until the scout's wrist reaches the cloak switch.
    internal float CloakAt;
    bool CloakVisual => HeavyPilot.Hidden && Time.time >= CloakAt;

    internal void PoseGesture(Vector3 hand, float roll, float weight)
    {
        if (!view || !loader || !loader.enabled || !emitter) return;
        var gun = emitter.transform;
        float framing = Mathf.Tan(view.fieldOfView * Mathf.Deg2Rad * .5f) / .65f;
        var target = new Vector3(-.19f+.15f*hand.x, (-.15f+.15f*hand.y)*framing, .43f+.17f*hand.z);
        loaderContact = Vector3.Lerp(loaderContact, gun.InverseTransformPoint(view.transform.TransformPoint(target)), weight);
        loaderTwist = Quaternion.Slerp(loaderTwist, Quaternion.Euler(-19,16,roll), weight);
        PoseLoader(gun,framing);
    }
}
}
