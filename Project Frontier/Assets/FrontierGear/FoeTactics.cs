using UnityEngine;
using Style = FoeCatalog.Style;
using Campaign = Frontier.Campaign;
using static UnityEngine.Mathf;

public sealed partial class FoeMotor
{
    // One short committed step. Never read player input or redirect an
    // attack after its warning has appeared. An open lane stays exploitable.
    enum Tactic : byte { Direct, Flank, FallBack, BreakAway }
    float thinkAt, remaining;
    int attacksAtWake;
    Vector3 course;

    void StopManeuver() => remaining = 0;

    static Tactic Choose(Style technique, int weight, float distance, float stop,
        bool hurt, bool attacked, bool screened)
    {
        if (technique == Style.Bomb) return Tactic.Direct;
        if (technique is Style.Shot or Style.Blast)
        {
            // Wounded shooters start giving ground sooner. Even a heavy
            // gunner can only retreat a single step before holding position.
            if (distance < Min(6,stop * (hurt ? .79f : .52f))) return Tactic.FallBack;
        }
        else if (weight == 0 && attacked && distance < 2.45f)
            return Tactic.BreakAway;
        return screened && distance > 4 && distance < 14 ? Tactic.Flank : Tactic.Direct;
    }

    static bool InLane(Vector3 offset, Vector3 axis, float distance, out float lateral)
    {
        lateral = Vector3.Dot(offset, Vector3.Cross(Vector3.up,axis));
        float ahead = Vector3.Dot(offset,axis);
        return Abs(offset.y) < .75f && ahead > .22f && ahead < Min(6,distance-.85f) &&
            Abs(lateral) < 2.15f;
    }

    // Only scan the active patrol, never every sleeping sentry in the level.
    // The front unit presses straight ahead. A follower opens a second lane
    // on the less crowded side instead of chasing its leader's back.
    bool Screened(Vector3 axis, float distance, ref float hand)
    {
        if (unit.Group == 0 || distance <= 4 || distance >= 14) return false;
        var active = Campaign.EnemyMovement.AlertUnits;
        float crowd = 0;
        bool found = false;
        for (int i=0; i<active.Count; i++)
        {
            var ally = active[i];
            if (!ally || ally == sentry || ally.target != unit.Target || ally.Stunned) continue;
            var mate = ally.agent;
            if (!mate || mate.Group != unit.Group || mate.Returning || mate.Dead || mate.Boss) continue;
            if (!InLane(ally.transform.position-actor.position,axis,distance,out float offset)) continue;
            crowd += offset;
            found = true;
        }
        if (Abs(crowd) > .05f) hand = -Sign(crowd);
        return found;
    }

    static Vector3 Heading(Tactic order, Vector3 axis, float hand)
    {
        var wing = Vector3.Cross(Vector3.up,axis)*hand;
        return order switch {
            Tactic.Flank => (.54f*axis+wing).normalized,
            Tactic.FallBack => (.38f*wing-axis).normalized,
            Tactic.BreakAway => (wing-.62f*axis).normalized,
            _ => axis
        };
    }

    bool Maneuver(Vector3 p, Vector3 axis, float distance, float stop, Style technique, float step)
    {
        // Preserve the tutorial sentries, other game modes and boss scripts.
        if (!sentry || unit.Boss || (unit.Map == 1 && unit.Group == 0)) return false;
        float now = Time.time;
        if (remaining <= 0)
        {
            if (now < thinkAt) return false;
            thinkAt = now + .28f + seed*.17f;
            if (distance >= 14 || technique == Style.Bomb || OnGantry ||
                Abs(actor.position.y-unit.Target.position.y) > 1.15f) return false;
            float hand = side;
            bool screened = Screened(axis,distance,ref hand);
            Tactic order = Choose(technique,unit.Weight,distance,stop,unit.Wounded,
                unit.AttacksStarted > attacksAtWake,screened);
            if (order == Tactic.Direct) return false;

            float span = order == Tactic.Flank ? 2.45f : order == Tactic.FallBack ? 1.85f : 1.15f;
            for (int i=0; i<2; i++, hand=-hand)
            {
                var heading = Heading(order,axis,hand);
                var end = p+heading*span;
                if (!Open(p,end,unit.Radius,walls) ||
                    Abs(unit.Ground(end)+1-actor.position.y) > .32f ||
                    (Constrain(p,end)-p).sqrMagnitude < .64f*span*span) continue;
                course = heading;
                remaining = span;
                thinkAt = now + 2.7f + unit.Weight*.48f + seed*.7f;
                break;
            }
            if (remaining <= 0) return false;
        }
        // The player can cut across or block a planned route. Never extend
        // the time budget if another unit or a moving barrier intercepts it.
        float stride = Min(remaining,step*.86f);
        remaining -= stride;
        Vector3 moved = Travel(p,course*stride,false);
        if (Vector3.Dot(moved,course) < stride*.48f) StopManeuver();
        return true;
    }

#if UNITY_EDITOR
    internal static void VerifyTactics(Vector3 origin,int mask)
    {
        void Check(bool ok,string part)
        {
            if (!ok) throw new System.InvalidOperationException("Frontier / Tactics / "+part);
        }
        var axis = Vector3.forward;
        var peer = axis*2 + Vector3.right;
        Check(InLane(peer,axis,9,out float right) && right>0 &&
            !InLane(-peer,axis,9,out _) && !InLane(peer+Vector3.up*4.5f,axis,9,out _) &&
            !InLane(peer,axis,2.4f,out _),"squad lane and elevation");
        Check(Choose(Style.Shot,1,5,8,true,false,false)==Tactic.FallBack &&
            Choose(Style.Shot,1,5,8,false,false,false)==Tactic.Direct &&
            Choose(Style.Blast,2,3,8,false,false,false)==Tactic.FallBack,"pressure");
        Check(Choose(Style.Cut,0,2,1.8f,false,true,false)==Tactic.BreakAway &&
            Choose(Style.Cut,0,2,1.8f,false,false,false)==Tactic.Direct &&
            Choose(Style.Cut,2,2,1.8f,false,true,false)==Tactic.Direct &&
            Choose(Style.Bomb,0,2,1.8f,true,true,true)==Tactic.Direct,"light melee and charge");
        var order = Choose(Style.Dash,1,8,4,true,false,true);
        Vector3 course = Heading(order,axis,-1);
        Check(order==Tactic.Flank && course.x<0 && course.z>0 &&
            Approximately(course.magnitude,1) && Heading(Tactic.BreakAway,axis,1).z<0,"flank");
        // VerifyCover has placed a solid exactly six metres along this axis.
        var spot = origin+axis*4;
        var escape = Heading(Tactic.FallBack,-axis,1)*1.85f;
        Check(!Open(spot,spot+escape,.56f,mask) && Open(origin,origin+escape,.56f,mask),"blocked retreat");
        Debug.Log("Frontier / Tactics / OK / flank, spacing, elevation, pressure, disengage and wall");
    }
#endif
}
