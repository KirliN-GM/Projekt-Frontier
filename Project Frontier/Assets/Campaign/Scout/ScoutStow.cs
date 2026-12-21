namespace Frontier.Campaign
{
using UnityEngine;

public sealed partial class ScoutMotion
{
    // Swap only the prop at the latch. A real shot always wins on its own
    // frame, without changing damage, fire cadence or the aim transform.
    internal const float LowReady = .26f;
    struct Carry
    {
        internal float phase;
        internal bool swapping, stored;
        internal bool Active => swapping || stored || phase > LowReady;

        internal void Tick(float dt, bool change, bool toggle, bool interrupt, float sprint)
        {
            if (interrupt) { this = default; return; }
            if (change)
            {
                stored = false;
                swapping = phase < 1;
            }
            else if (toggle && !swapping) stored = !stored;

            float target = stored || swapping ? 1 : LowReady * Mathf.Clamp01(sprint);
            float duration = target > phase ? .36f : .28f;
            phase = Mathf.MoveTowards(phase, target, dt / duration);
            if (phase >= 1) swapping = false;
        }
    }

    Carry carryPose;
    GearCopy equippedWeapon;
    bool StowActive => carryPose.Active;

    void ResetStow()
    {
        equippedWeapon = null;
        carryPose = default;
        gear?.SetStow(0, false);
    }

    void UpdateStow(float dt, float sprint)
    {
        if (gear == null) return;
        // Observe the accepted equipment, not the input. This catches the
        // mobile button and R, and ignores a rejected or empty reserve slot.
        var current = gear.CurrentWeapon(health);
        bool change = current != null && equippedWeapon != null && equippedWeapon != current;
        equippedWeapon = current;
        bool available = action && action.isActiveAndEnabled && !dead && !movement.IsDodging &&
            !movement.IsSliding && !HeavyPilot.Charging && !MissionTravel.Busy && !ShuttleFlight.Active;
        bool toggle = available && !GestureActive && Input.GetKeyDown(KeyCode.B);
        // ApplyGear has already cancelled the outgoing reload. Preserve a shot
        // recorded on the new weapon earlier in this same frame.
        bool fired = available && action.LastActionTime == Time.time;
        if ((change || toggle) && !fired) ResetHandling();
        bool interrupt = !available || action.ReloadProgress >= 0 || fired;
        float run = GestureActive || jumping || aim > .01f || exchangeWeight > 0 ? 0 : sprint;
        carryPose.Tick(dt, change, toggle, interrupt, run);
        gear.SetStow(carryPose.phase, carryPose.swapping);
    }

    void StowGrip(ref Vector3 grip, ref Quaternion orientation)
    {
        float t = RampGrip(carryPose.phase, 0, .51f);
        if (t <= 0) return;
        // During a sprint both hands stay braced, including the heavy yoke.
        var pocket = heavySelected ? new Vector3(.45f,-.35f,.295f) : new Vector3(.205f,-.307f,.23f);
        var tilt = heavySelected ? Quaternion.Euler(33,14,-9) : Quaternion.Euler(43,-25,-14);
        grip = Vector3.Lerp(grip, pocket, t);
        orientation = Quaternion.Slerp(orientation, tilt, t);
    }

    void FinishStow(float swing)
    {
        float t = carryPose.phase;
        if (t <= LowReady || firstPerson || gear == null) return;
        // Free the support arm before guiding the receiver round the outside
        // of the shoulder. The trigger hand lets go once the sling catches it.
        float travel = RampGrip(t, .35f, .82f);
        var grip = hands[1].TransformPoint(ScoutGear.Socket);
        var rotation = hands[1].rotation * Quaternion.Inverse(ScoutGear.PalmRotation);
        var latch = heavySelected ? new Vector3(.21f,.36f,-.31f) : new Vector3(.154f,.34f,-.45f);
        var around = Vector3.right * ((heavySelected ? .43f : .39f) * 4 * travel * (1-travel));
        var point = Vector3.Lerp(grip, chest.TransformPoint(latch), travel) + chest.TransformVector(around);
        var turn = Quaternion.Slerp(rotation, chest.rotation * Quaternion.AngleAxis(-34, Vector3.forward) * Quaternion.Euler(90,0,0), travel);
        if (travel > 0 && t < 1)
        {
            var palm = turn * ScoutGear.PalmRotation;
            var target = point - palm * ScoutGear.Socket - arms[1].position;
            SolveArm(1, Vector3.ClampMagnitude(target, Reach(1)), palm, transform.rotation);
        }
        for (int i = 0; i < 2; i++)
        {
            float release = i == 0 ? RampGrip(t, LowReady, .58f) : RampGrip(t, .79f, 1);
            if (release <= 0) continue;
            float side = i == 0 ? -1 : 1;
            var swingArm = Quaternion.Euler(8 + 22 * side * swing, 7 * side, 6 * side);
            arms[i].localRotation = Quaternion.Slerp(arms[i].localRotation, swingArm, release);
            elbows[i].localRotation = Quaternion.Slerp(elbows[i].localRotation, Quaternion.Euler(-22,0,0), release);
            hands[i].localRotation = Quaternion.Slerp(hands[i].localRotation, Quaternion.identity, release);
        }
        gear.Sling(point, turn);
    }

#if UNITY_EDITOR
    internal static void VerifyStow()
    {
        foreach (float fps in new[] { 24f, 60f, 120f })
        {
            float dt = 1 / fps;
            var pose = new Carry();
            void Assert(bool valid)
            {
                if (!valid) throw new System.InvalidOperationException("Weapon stow at " + fps + " FPS");
            }
            for (int i = 0; i < fps; i++) pose.Tick(dt, false, false, false, 1);
            Assert(!pose.Active && pose.phase == LowReady);
            pose.Tick(dt, true, false, false, 0);
            Assert(pose.swapping);
            for (int i = 0; i < fps && pose.swapping; i++) pose.Tick(dt, false, false, false, 0);
            Assert(!pose.swapping && pose.phase == 1);
            for (int i = 0; i < fps; i++) pose.Tick(dt, false, false, false, 0);
            Assert(!pose.Active && pose.phase == 0);
            for (int i = 0; i < fps; i++) pose.Tick(dt, false, i == 0, false, 0);
            Assert(pose.stored && pose.phase == 1);
            pose.Tick(dt, false, true, false, 0);
            Assert(!pose.stored && pose.phase < 1);
            pose.Tick(dt, true, false, true, 0);
            Assert(!pose.Active && pose.phase == 0);
        }
    }
#endif
}

internal sealed partial class ScoutGear
{
    float stowPhase;
    bool changingWeapon;

    internal GearCopy CurrentWeapon(PlayerHealth health)
    {
        if (!pilot && !health.TryGetComponent(out pilot)) return null;
        var bag = pilot.Gear;
        return bag != null && (uint)bag.active < bag.items.Count ? bag.Current : null;
    }

    internal void SetStow(float phase, bool changing)
    {
        if (stowPhase > ScoutMotion.LowReady && phase <= ScoutMotion.LowReady && !view && emitter)
            emitter.transform.SetLocalPositionAndRotation(Socket, Quaternion.Inverse(PalmRotation));
        stowPhase = phase;
        changingWeapon = changing;
    }

    internal void Sling(Vector3 position, Quaternion rotation)
    {
        // Keep all feed, rotor and skin attachments on the original prop.
        if (emitter && !view) emitter.transform.SetPositionAndRotation(position, rotation);
    }

    void FrameStow(Transform gun, float framing)
    {
        if (stowPhase <= 0) return;
        float t = Mathf.SmoothStep(0, 1, stowPhase);
        var pocket = new Vector3(.23f, -(heavy ? 1.14f : .96f) * framing, .24f);
        gun.SetLocalPositionAndRotation(Vector3.Lerp(gun.localPosition, pocket, t),
            Quaternion.Slerp(gun.localRotation, Quaternion.Euler(56,24,-21), t));
    }
}
}
