namespace Frontier.Campaign
{
using UnityEngine;

public sealed partial class ScoutMotion
{
    float airLoad, peakHeight, airPhase, impactWeight;
    bool steppedOff;

    // Load only affects the visible rig. Apex, travel and jump availability
    // remain entirely under PlayerMovement, even during impact recovery.
    static float SuitLoad(FrontierRole role) => role switch
    {
        FrontierRole.Scout => 0f,
        FrontierRole.Medic => .18f,
        FrontierRole.Assault => .45f,
        FrontierRole.Technician => .78f,
        FrontierRole.Heavy => 1f,
        _ => .45f
    };

    static float ImpactWeight(float drop, float load) =>
        Mathf.Min(1.2f, Mathf.Sqrt(Mathf.Max(0, drop) / FrontierMotion.JumpHeight)
            * Mathf.Lerp(.86f, 1.14f, load));

    static float RecoverySeconds(float load) => Mathf.Lerp(.27f, .4f, load);

    // SupportHeight is the take-off surface while airborne. Check the actual
    // deck below the boots on descent, including raised crates and catwalks.
    const float LandingProbeRange = 2.1f;
    float Clearance(Vector3 feet)
    {
        if (footingMask == 0) footingMask = LayerMask.GetMask("Ground", "ArenaObstacle");
        if (Physics.Raycast(feet + .025f * Vector3.up, Vector3.down, out var hit,
            LandingProbeRange + .025f, footingMask, QueryTriggerInteraction.Ignore) && hit.normal.y > .55f)
            return Mathf.Max(0, feet.y - hit.point.y);
        return LandingProbeRange;
    }

    static float FlightPhase(float age, float duration, bool descending, float clearance, out float weight)
    {
        float extension = descending ? Mathf.SmoothStep(1, 0, clearance / LandingProbeRange) : 0;
        weight = Mathf.SmoothStep(0, 1, age / .16f) * (1 - extension);
        return descending ? Mathf.Lerp(.5f, .96f, extension) : Mathf.Min(.5f, age / Mathf.Max(.01f, duration));
    }

    static ScoutStride.Pose AirLeg(float progress, bool leading, float forward, float load)
    {
        var pose = ScoutStride.Jump(progress, leading);
        // Keep the split narrow in standing jumps. Reach the leading boot
        // towards travel when moving, including a backwards jump.
        pose.depth *= (.58f + .42f * forward) * (1 - .18f * load);
        pose.depth += .09f * Mathf.Min(0, forward) * (leading ? 1 : -1);
        pose.lift *= 1.05f - .24f * load;
        pose.pitch *= 1 - .23f * load;
        return pose;
    }

    float SampleAir(float dt, out float landing, out float pushOff)
    {
        landing = pushOff = 0;
        if (!movement.IsJumping && !jumping && touchDown <= 0) return 0;
        Vector3 feet = movement.transform.position - Vector3.up * movement.groundHeight;
        if (!movement.IsJumping || dead)
        {
            if (jumping && !dead)
            {
                impactWeight = ImpactWeight(peakHeight - feet.y, airLoad);
                touchDown = 1;
            }
            jumping = false;
            airborne = 0;
            touchDown = dead ? 0 : Mathf.Max(0, touchDown - dt / RecoverySeconds(airLoad));
            if (touchDown > 0) landing = impactWeight * ScoutStride.Impact(1 - touchDown);
            return 0;
        }

        if (!jumping)
        {
            jumping = true;
            jumpTime = airPhase = touchDown = 0;
            airLoad = SuitLoad(dressedRole);
            peakHeight = movement.SupportHeight;
            takeOffPhase = phase;
            leadingLeg = phase < .5f ? 1 : 0;
            toContact = (leadingLeg == 1 ? .5f : 1f) - phase;
        }

        jumpTime += dt;
        peakHeight = Mathf.Max(peakHeight, feet.y);
        bool descending = feet.y < peakHeight - .001f;
        steppedOff = descending && peakHeight <= movement.SupportHeight + .001f;
        float target = FlightPhase(jumpTime, movement.jumpDuration, descending,
            descending ? Clearance(feet) : LandingProbeRange, out airborne);
        // Advance the gait continuously when running off a ledge or hitting
        // a low ceiling. Do not replay take-off when the floor drops away.
        airPhase = Mathf.MoveTowards(airPhase, Mathf.Max(airPhase, target), dt * 3);
        if (!descending && feet.y > movement.SupportHeight + .001f)
            pushOff = (.038f + .016f * airLoad) * Mathf.Sin(Mathf.PI * Mathf.Clamp01(jumpTime / .135f));
        return airPhase;
    }

#if UNITY_EDITOR
    internal static void VerifyAir()
    {
        static void Check(bool valid, string name)
        {
            if (!valid) throw new System.InvalidOperationException("Frontier / Jump / " + name);
        }
        foreach (FrontierRole role in new[] { FrontierRole.Scout, FrontierRole.Medic, FrontierRole.Assault,
            FrontierRole.Technician, FrontierRole.Heavy })
        {
            float load = SuitLoad(role);
            float impact = ImpactWeight(3, load);
            Check(ImpactWeight(0, load) == 0 && ImpactWeight(.25f, load) < impact &&
                impact < ImpactWeight(9, load) && ImpactWeight(9, load) <= 1.2f, "drop " + role);
            foreach (int fps in new[] { 30, 60, 120 })
            {
                float phase = 0, maxImpact = 0;
                int frames = Mathf.RoundToInt(.7f * fps);
                for (int i = 0; i <= fps; i++)
                {
                    float seconds = (float)i / fps;
                    float t = Mathf.Clamp01((float)i / frames);
                    float height = FrontierMotion.JumpHeight * Mathf.Sin(Mathf.PI * t);
                    float f = FlightPhase(seconds, .7f, t > .5f, height, out float weight);
                    Check(f >= phase && f <= 1 && weight >= 0 && weight <= 1, "phase " + role);
                    if (i == 0 || i >= frames) Check(weight < .001f, "contact " + role);
                    if (i == frames / 2) Check(weight > .99f, "apex " + role);
                    for (int leg = 0; leg < 2; leg++)
                    {
                        var pose = AirLeg(f, leg == 0, leg == 0 ? 1 : -1, load);
                        Check(pose.lift >= 0 && pose.lift < .5f && Mathf.Abs(pose.depth) < .36f, "boot " + role);
                    }
                    phase = f;
                    float response = ScoutStride.Impact(seconds / RecoverySeconds(load));
                    maxImpact = Mathf.Max(maxImpact, response);
                    if (seconds >= .41f) Check(response == 0, "settle " + role);
                }
                Check(maxImpact > .93f, "landing " + role);
            }
        }
        FlightPhase(1.2f, .7f, true, 4, out float drop);
        FlightPhase(.42f, .7f, true, .1f, out float deck);
        Check(drop > .99f && deck < .02f, "ledge / raised deck");
        float light = SuitLoad(FrontierRole.Scout), heavy = SuitLoad(FrontierRole.Heavy);
        Check(RecoverySeconds(light) < RecoverySeconds(heavy) &&
            AirLeg(.3f, true, 1, light).lift > AirLeg(.3f, true, 1, heavy).lift, "suit weight");
        Check(AirLeg(.3f, true, -1, light).depth < 0 && AirLeg(.3f, true, 1, light).depth > 0, "direction");
    }
#endif
}
}
