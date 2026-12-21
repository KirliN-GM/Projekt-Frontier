namespace Frontier.Campaign
{
using UnityEngine;

// The portrait and the field rig share a clock-driven pose. All angles are
// additive, in degrees. Only the field rig has planted-foot IK for hip travel.
internal readonly struct PilotIdle
{
    internal readonly float breath, shift;
    internal readonly Vector3 chest, head;

    PilotIdle(float breath, float shift, Vector3 chest, Vector3 head)
    {
        this.breath = breath;
        this.shift = shift;
        this.chest = chest;
        this.head = head;
    }

    internal static PilotIdle Sample(FrontierRole role, float clock, float still)
    {
        // Breathing period, depth, time between scans and two gaze targets (yaw, pitch).
        return role switch
        {
            FrontierRole.Assault => Pose(clock, still, 2.85f, .96f, 8.6f, 18, 3, -15, -4),
            FrontierRole.Medic => Pose(clock, still, 3.75f, .87f, 10.1f, -16, 8, 21, 2),
            FrontierRole.Technician => Pose(clock, still, 3.35f, .93f, 9.3f, 14, 12, -20, -3),
            FrontierRole.Heavy => Pose(clock, still, 4.25f, 1.07f, 11.6f, 15, -5, -12, 4),
            _ => Pose(clock, still, 3.1f, .81f, 8.1f, -27, -4, 23, 3)
        };
    }

    // Ease into a look, hold it and take slightly longer to release it.
    static float Look(float t) => Mathf.SmoothStep(0, 1, t / .055f)
        * (1 - Mathf.SmoothStep(0, 1, (t - .115f) / .094f));

    static PilotIdle Pose(float clock, float still, float period, float depth, float scan,
        float yawA, float pitchA, float yawB, float pitchB)
    {
        // A shorter inhale and a slow exhale. The breath continues through
        // transitions, independently of the time the pilot has been stationary.
        float cycle = Mathf.Repeat(clock / period, 1);
        float breath = depth * Mathf.SmoothStep(-1, 1,
            cycle < .41f ? cycle / .41f : (1 - cycle) / .59f);
        float t = Mathf.Repeat(still / scan, 1);
        float a = Look(t - .17f), b = Look(t - .60f);
        float yaw = yawA * a + yawB * b;
        float pitch = pitchA * a + pitchB * b;
        // The chest follows the head by 180 ms, transferring weight over one
        // boot. Counter-rotate the neck so following does not overshoot the gaze.
        float follow = t - .18f / scan;
        float twist = .22f * (yawA * Look(follow - .17f) + yawB * Look(follow - .60f));
        float shift = .009f * Mathf.Sin(t * (2 * Mathf.PI)) + .0013f * twist;
        return new PilotIdle(breath, shift,
            new Vector3(-1.25f * breath, twist, -82 * shift),
            new Vector3(pitch + .68f * breath, yaw - twist, 45 * shift - .055f * yaw));
    }
}

public sealed partial class ScoutMotion
{
    float idleTime, idleBlend;
    PilotIdle idle;
    float idleWeightShift => idle.shift * idleBlend;

    void ResetIdle()
    {
        idleTime = idleBlend = 0;
        idle = default;
    }

    float IdleBreath(float dt, float hit, bool occupied)
    {
        bool handling = action && action.isActiveAndEnabled &&
            (Time.time - action.LastActionTime < .8f || action.ReloadProgress >= 0);
        bool calm = !occupied && !handling && !dead && !firstPerson && !jumping &&
            !movement.IsDodging && !movement.IsSliding && touchDown <= 0 && charge <= 0 &&
            hit <= .01f && aim <= .01f && stride < .015f && Mathf.Abs(yawRate) < .035f;
        idleBlend = Mathf.MoveTowards(idleBlend, calm ? 1 : 0, dt * (calm ? 1.8f : 8));
        if (idleBlend <= 0)
        {
            idleTime = 0;
            return Mathf.Sin(clock * 2.7f);
        }
        // Keep the last gaze while fading out. Resetting the scan before
        // blending out would snap the head straight ahead on the first step.
        idleTime += dt;
        idle = PilotIdle.Sample(dressedRole, clock, idleTime);
        return Mathf.Lerp(Mathf.Sin(clock * 2.7f), idle.breath, idleBlend);
    }

    void PoseIdle()
    {
        if (idleBlend <= 0) return;
        chest.localRotation *= Quaternion.Euler(idle.chest * idleBlend);
        head.localRotation *= Quaternion.Euler(idle.head * idleBlend);
    }

#if UNITY_EDITOR
    internal static void VerifyIdle()
    {
        foreach (FrontierRole role in System.Enum.GetValues(typeof(FrontierRole)))
        {
            var previousPose = PilotIdle.Sample(role, 0, 0);
            float left = 0, right = 0, inhale = 0, exhale = 0;
            for (int i = 1; i <= 24 * 60; i++)
            {
                var pose = PilotIdle.Sample(role, i / 60f, i / 60f);
                float turn = pose.head.y + pose.chest.y;
                if (!(Mathf.Abs(pose.shift) < .018f && Mathf.Abs(turn) < 28 &&
                    (pose.head - previousPose.head).magnitude < 2 &&
                    (pose.chest - previousPose.chest).magnitude < .6f &&
                    Mathf.Abs(pose.breath - previousPose.breath) < .05f))
                    throw new System.InvalidOperationException("Idle discontinuity: " + role + " frame " + i);
                left = Mathf.Min(left, turn);
                right = Mathf.Max(right, turn);
                inhale = Mathf.Max(inhale, pose.breath);
                exhale = Mathf.Min(exhale, pose.breath);
                previousPose = pose;
            }
            if (left > -10 || right < 10 || exhale > -.8f || inhale < .8f)
                throw new System.InvalidOperationException("Incomplete idle cycle: " + role);
        }
    }
#endif
}
}
