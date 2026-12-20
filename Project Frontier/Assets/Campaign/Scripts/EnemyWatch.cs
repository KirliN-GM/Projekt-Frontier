namespace Frontier.Campaign
{
using UnityEngine;

// Sentries and patrols exist from landing, but don't occupy combat turns until
// the encounter controller releases them. A retreat stops the patrol for good:
// nobody slides through walls to find a stale waypoint after a firefight.
internal enum WatchDuty { Alert, Lookout, Unaware, Patrol, RearGuard, Flank }

public partial class EnemyMovement
{
    WatchDuty duty;
    Vector3 watchAxis, post, farPost;
    float stopUntil, scanSeed;
    bool returning;

    internal void PostGuard(WatchDuty task, Vector3 advance, int seed)
    {
        duty=task;
        post=transform.position;
        post.y=1;
        float side=(seed&1)==0 ? 1 : -1;
        scanSeed=seed*.8463f;
        Vector3 lateral=Vector3.Cross(Vector3.up,advance)*side;
        watchAxis=task switch
        {
            WatchDuty.Unaware => advance+.16f*lateral,
            WatchDuty.Flank => lateral-.23f*advance,
            WatchDuty.RearGuard => advance+.54f*lateral,
            _ => -advance+.34f*lateral
        };
        watchAxis.Normalize();
        if(task==WatchDuty.Patrol)
        {
            // Choose the longest clear strip beside the post. Test the same
            // collision plane used for movement and never step over a ledge.
            float longest=.76f;
            for(int i=0;i<4;i++)
            {
                var axis=i==0?lateral:i==1?-lateral:i==2?-advance:advance;
                float len=3.45f+(seed%4)*.43f;
                if(Physics.SphereCast(post,.79f,axis,out var hit,len,obstacles,QueryTriggerInteraction.Ignore))
                    len=hit.distance-.12f;
                for(float d=.45f;d<len;d+=.45f)
                    if(Mathf.Abs(CommandBridge.Surface(post+axis*d)-CommandBridge.Surface(post+axis*(d-.45f)))>.73f)
                    { len=d-.45f; break; }
                if(len<=longest) continue;
                longest=len; watchAxis=axis; farPost=post+axis*len;
            }
            if(longest<=.76f)duty=WatchDuty.Lookout;
        }
        transform.rotation=Quaternion.LookRotation(watchAxis);
    }

    internal Vector3 WatchDirection
    {
        get
        {
            if(enabled || duty==WatchDuty.Alert)
                return target ? target.position-transform.position : transform.forward;
            float arc=duty==WatchDuty.Lookout?47:duty==WatchDuty.Flank?27:9;
            return Quaternion.Euler(0,arc*Mathf.Sin(Time.time*.93f+scanSeed),0)*watchAxis;
        }
    }

    internal bool Detect(Vector3 gap, float radius)
    {
        float sq=gap.sqrMagnitude;
        if(sq<=4.2f*4.2f)return true;
        if(duty==WatchDuty.Alert)return sq<=radius*radius;
        if(duty==WatchDuty.RearGuard)
            return sq<11*11 && Vector3.Dot(-gap,watchAxis)>0;
        if(duty==WatchDuty.Flank)return sq<9.3f*9.3f;
        if(duty==WatchDuty.Lookout && sq<10*10)return true;
        if(sq>radius*radius || !target)return false;
        gap.y=0;
        float opening=duty==WatchDuty.Unaware?.62f:.29f;
        return Vector3.Dot(WatchDirection,-gap.normalized)>opening &&
            !ArenaObstacleMotion.BlocksSight(transform.position,target.position);
    }

    // Called once per player, even though the movement components of the
    // waiting creatures are asleep. The distant baked sentries stay static.
    internal static void Patrol(Transform hero)
    {
        if(Time.deltaTime<=0 || ShuttleFlight.Active)return;
        for(int i=0;i<Occupied.Count;i++)
        {
            var unit=Occupied[i];
            if(!unit || (unit.agent && unit.agent.Returning) || unit.duty!=WatchDuty.Patrol || unit.enabled || unit.target!=hero ||
               Time.time<unit.stopUntil || Time.time<unit.stunnedUntil)continue;
            Vector3 from=unit.transform.position;
            float ds=(hero.position-from).sqrMagnitude;
            if(ds>29*29 || ds<2.1f*2.1f) continue;
            from.y=1;
            var to=unit.returning?unit.post:unit.farPost;
            float step=Mathf.Min(.115f,unit.moveSpeed*.32f*Time.deltaTime);
            Vector3 delta=Vector3.ClampMagnitude(to-from,step);
            var p=unit.LimitTravel(from,ArenaObstacleMotion.Move(from,delta,.67f));
            if((p-from).sqrMagnitude<.0000001f || (to-p).sqrMagnitude<.001f)
            {
                unit.returning=!unit.returning;
                unit.watchAxis=-unit.watchAxis;
                unit.stopUntil=Time.time+.76f;
            }
            p.y+=CommandBridge.Surface(p);
            unit.transform.position=p;
        }
    }
}
}
