namespace Frontier.Campaign
{
using UnityEngine;

public partial class EnemyAttack : MonoBehaviour
{
    public PlayerHealth player;
    public float attackRange = 2.5f;
    public float damage = 10f;
    public float attackCooldown = 1.5f;
    public bool UseTelegraph { get; set; }
    public float Charge { get; private set; }
    public float LastStrikeTime { get; private set; } = -10f;
    public bool IsVolley { get; private set; }
    public bool IsRush { get; private set; }
    public bool Rushing { get; private set; }
    public Vector3 Aim { get; private set; }

    // The hybrid and the organic hunter plant their feet before a single
    // sweep. Their animated limbs and the hit test share this locked arc.
    public bool CloseFighter { get; set; }
    public float MeleeWindup => CloseFighter ? Charge : 0f;
    public float MeleeAge => meleeImpact < 0f ? 10f : Time.time-meleeImpact;
    public Vector3 MeleeDirection { get; private set; }
    bool Biting => motor && motor.Role==EnemyRole.Skitter;
    public float MeleeReach => colonyMap switch
    {
        3 => 2.78f, 4 => 2.45f, 5 => Biting ? 2.32f : 2.84f,
        6 => Biting ? 2.46f : 2.62f, 7 => 2.91f, 8 => 2.63f,
        9 => Biting ? 2.22f : 2.76f, 10 => 2.95f,
        _ => Biting ? 2.08f : 2.17f
    };
    public float MeleeHalfAngle => colonyMap switch
    {
        3 => 68f, 4 => 54f, 5 => Biting ? 37f : 84f,
        6 => Biting ? 32f : 61f, 7 => 78f, 8 => 58f,
        9 => Biting ? 41f : 73f, 10 => 64f,
        _ => Biting ? 34f : 52f
    };
    const float MeleeStart = 1.95f, MeleeHeight = .72f;
    // On the slide and upper catwalk the deck may rise almost a metre
    // between adjacent actors. Check jumping separately from the grade.
    static bool MeleeLevel(Vector3 a,Vector3 b) =>
        Mathf.Abs(b.y-a.y)<=1.36f && b.y-1-CommandBridge.Surface(b)<MeleeHeight;
    float meleeImpact = -1;
    bool swipePlayed;

    float chargeStart, warningTime, nextAttackTime, rushDuration, rushLength, rushProgress, hitPoints;
    Vector3 rushAxis;
    bool struck;
    int fissure, previousPhase, sequence, attackPhase;
    EnemyMovement motor;
    HangarRoutes group;
    DeckPulse mark;
    EnemyHealth health;
    float RushRadius => ColonyBoss ? 2.9f : IsBoss ? 2.45f : colonyMap switch
    {
        3 => 1.32f, 4 => 1.48f, 7 => 1.53f, 8 => 1.25f, 10 => 1.4f, _ => 1.27f
    };
    public Vector3 RushDirection => rushAxis;
    bool IsBoss => motor && (motor.Role == EnemyRole.Regent || motor.Role == EnemyRole.Titan);

    int colonyMap, colonyKind;
    float exposedUntil;
    ColonyAttack pattern;
    internal Vector3 ArenaCenter { get; private set; }
    internal bool ColonyBoss => colonyMap != 0 && colonyKind >= 3;
    internal float PatrolRadius => colonyKind==3 ? 5.2f : colonyMap switch
    {
        4 when attackPhase==3 => 0f,
        5 => 4.25f, 6 => 11.6f, 7 => 6.4f, 8 => 12f, 9 => 7.5f,
        10 => attackPhase==3 ? 1.6f : 6.4f, _ => 10.5f
    };
    public bool Exposed => Time.time < exposedUntil;

    public void ConfigureColony(int map, int kind, Vector3 arenaCenter)
    {
        colonyMap = map;
        colonyKind = kind;
        arenaCenter.y = 1;
        ArenaCenter = arenaCenter;
        if (!player.TryGetComponent(out pattern)) pattern=player.gameObject.AddComponent<ColonyAttack>();
    }

    void Expose(float seconds)
    {
        exposedUntil=Mathf.Max(exposedUntil,Time.time+seconds);
        nextAttackTime=Mathf.Max(nextAttackTime,exposedUntil);
    }

    void Awake()
    {
        motor = GetComponent<EnemyMovement>();
        health = GetComponent<EnemyHealth>();
    }

    void OnDisable()
    {
        ResetDuel();
        if (pattern) pattern.Cancel(this);
        exposedUntil=0;
        CancelSwing();
        Charge = 0;
        Rushing = false;
        if (mark) mark.Clear(false);
    }

    internal void Stagger(float until)
    {
        if (pattern) pattern.Cancel(this);
        if (ColonyBoss && (Rushing || Charge>0)) Expose(colonyKind==3 ? 1.8f : 1.25f);
        CancelSwing();
        Charge = 0;
        Rushing = false;
        nextAttackTime = Mathf.Max(nextAttackTime,until);
        if (mark) mark.Clear(false);
    }

    void CancelSwing()
    {
        if (CloseFighter && Charge > 0 && group)
            group.NextWarning = Mathf.Max(group.NextWarning,Time.time+.32f);
        meleeImpact = -1;
        swipePlayed = false;
    }

    int Phase()
    {
        if (!IsBoss) return 0;
        float fraction = health.CurrentHealth / health.maxHealth;
        return fraction > 2f/3 ? 1 : fraction > 1f/3 ? 2 : 3;
    }

    internal bool InReach()
    {
        if (!isActiveAndEnabled || !player || player.IsDead || Time.time < nextAttackTime ||
            (motor && (motor.IsEvading || motor.InCover))) return false;
        if (Charge > 0) return true;
        Vector3 position = transform.position;
        Vector3 goal = player.transform.position;
        if (CloseFighter)
        {
            Vector3 gap = goal-position;
            if (!MeleeLevel(position,goal)) return false;
            gap.y = 0;
            return gap.sqrMagnitude<=MeleeStart*MeleeStart &&
                !ArenaObstacleMotion.BlocksSight(position,goal);
        }
        return (position - goal).sqrMagnitude <= attackRange * attackRange &&
            (IsBoss || !ArenaObstacleMotion.BlocksSight(position, goal));
    }

    void Update()
    {
        if (Time.timeScale == 0) return;
        if (gustUntil>Time.time)WindImpulse();
        if (Rushing)
        {
            if(!player || player.IsDead) { Rushing=false; return; }
            AdvanceRush();
            return;
        }
        if (!InReach())
        {
            if (Charge>0 && pattern) pattern.Cancel(this);
            if (CloseFighter && (Charge>0 || !player || player.IsDead)) CancelSwing();
            if (Charge > 0 && group)
                group.NextWarning = Mathf.Max(group.NextWarning,Time.time+.32f);
            if (Charge > 0 && mark) mark.Clear(false);
            Charge = 0;
            return;
        }
        if(!UseTelegraph && !CloseFighter)
        {
            nextAttackTime=Time.time+attackCooldown;
            player.TakeDamageFrom(damage,transform.position);
            return;
        }
        if (!group || group.transform != player.transform) player.TryGetComponent(out group);
        if(Charge<=0)
        {
            if ((group && Time.time < group.NextWarning) || AlienOrb.InFlight(player) ||
                !EnemyMovement.HasTurn(this)) return;
            Prepare();
        }
        Charge=Mathf.Clamp((Time.time-chargeStart)/warningTime,.001f,1);
        // A brief tracking period is followed by a fixed target a player can leave.
        if(IsVolley && Charge<.38f) Aim=player.transform.position;
        if(pattern && pattern.OwnedBy(this)) Aim=pattern.Advance(Charge,player.transform.position);
        if (CloseFighter && !swipePlayed && (1-Charge)*warningTime<=.14f)
        {
            swipePlayed = true;
            HangarSignals.Emit(HangarSignals.Cue.Swipe,transform.position);
        }
        if(mark && !IsVolley && !CloseFighter) mark.Show(Charge);
        if(Charge<1) return;
        Charge=0;
        LastStrikeTime=Time.time;
        float difficulty=group?group.Difficulty:1;
        hitPoints=damage*Mathf.Lerp(.4f,1,difficulty);
        if(IsBoss) hitPoints*=StrikeWeight();
        float recovery=IsBoss ? DuelRecovery() : Mathf.Max(attackCooldown-warningTime,2.1f-difficulty);
        nextAttackTime=Time.time+recovery;
        if(group) group.NextWarning=Time.time+Mathf.Lerp(1.45f,.60f,difficulty);
        if (CloseFighter)
        {
            Swing();
            if ((colonyMap==5 || colonyMap==7 || colonyMap==9) && !Biting) Expose(1.12f);
        }
        else if(IsVolley) Volley(difficulty);
        else if(IsRush)
        {
            if (pattern) pattern.Cancel(this);
            if(mark) mark.Clear(true);
            Rushing=true; rushProgress=0; struck=false;
            rushDuration=IsBoss?DuelRushDuration:.37f;
            if(colonyMap==4 && !IsBoss) rushDuration=.54f;
            if(colonyMap>=6 && !IsBoss) rushDuration=colonyMap==7 ? .59f : .47f;
            nextAttackTime+=rushDuration;
            if(group) group.NextWarning=Mathf.Max(group.NextWarning,Time.time+rushDuration+.52f);
        }
        else if(pattern && pattern.OwnedBy(this))
        {
            bool hit=pattern.Resolve(player,hitPoints);
            if (colonyKind==3 && !hit) Expose(2.12f);
            else if (colonyKind==4) ResolveDuel(hit);
        }
        else if (colonyMap==0)
        {
            bool inside=mark && mark.Contains(player.transform.position);
            if(IsBoss && !inside) EvadedMark();
            if(mark)mark.Clear(true);
            if(inside)player.TakeDamageFrom(hitPoints,Aim);
        }
    }

    void Swing()
    {
        // Consume the committed attack even when the scout evades. A later
        // return to the arc cannot cause contact damage during recovery.
        meleeImpact = Time.time;
        Vector3 here = transform.position;
        Vector3 there = player.transform.position;
        Vector3 gap = there-here;
        if (!MeleeLevel(here,there) || player.IsInvulnerable) return;
        gap.y = 0;
        if (gap.sqrMagnitude>MeleeReach*MeleeReach ||
            Vector3.Dot(gap.normalized,MeleeDirection)<Mathf.Cos(MeleeHalfAngle*Mathf.Deg2Rad) ||
            ArenaObstacleMotion.BlocksSight(here,there)) return;
        if (player.TryGetComponent(out PlayerMovement scout) && scout.IsDodging) return;
        float hp = player.CurrentHealth;
        player.TakeDamageFrom(hitPoints,here);
        if (player.CurrentHealth<hp) HangarSignals.Emit(HangarSignals.Cue.ClawHit,here);
    }

    void Prepare()
    {
        chargeStart=Time.time;
        attackPhase=Phase();
        if(IsBoss) chargeHealth=health.CurrentHealth;
        if(previousPhase!=attackPhase) {sequence=0;previousPhase=attackPhase;}
        Aim=player.transform.position;
        var role=motor.Role;
        IsVolley=role==EnemyRole.Drone || role==EnemyRole.Seeker;
        IsRush=role==EnemyRole.Skitter || role==EnemyRole.Stalker;
        Vector3 here=transform.position;
        Vector3 to=Aim-here; to.y=0;
        float distance=to.magnitude;
        if (CloseFighter)
        {
            IsVolley = IsRush = false;
            swipePlayed = false;
            meleeImpact = -1;
            MeleeDirection = distance>.001f ? to/distance : transform.forward;
            float pressure = group ? group.Difficulty : 1f;
            warningTime = Biting ? Mathf.Lerp(.78f,.56f,pressure) : Mathf.Lerp(.91f,.65f,pressure);
            if (colonyMap==3) warningTime=.86f;
            if (colonyMap==4)
            {
                // Alternate the leading wing. The sweep effect reads this exact direction.
                MeleeDirection=Quaternion.Euler(0,sequence++%2==0 ? 26 : -26,0)*MeleeDirection;
                warningTime=.8f;
            }
            if (colonyMap==5) warningTime=Biting ? .69f : .985f;
            if (colonyMap>=6)
            {
                warningTime=colonyMap switch
                {
                    6 => Biting ? .74f : .85f, 7 => 1.04f, 8 => .84f,
                    9 => Biting ? .7f : .93f, _ => .89f
                };
                if(colonyMap==8 || colonyMap==10)
                {
                    float bias=colonyMap==8 ? 24 : 32;
                    MeleeDirection=Quaternion.Euler(0,sequence++%2==0?bias:-bias,0)*MeleeDirection;
                }
            }
            FrontierAbilityFX.Melee(this);
            HangarSignals.Emit(HangarSignals.Cue.Warning,here);
            return;
        }
        if(role==EnemyRole.Regent)
        {
            // Escalate only between attacks. A phase change never moves
            // an indicator after the scout has already reacted to it.
            IsRush=attackPhase==3 && sequence%3==0 && distance>4;
            IsVolley=!IsRush && sequence% (attackPhase==3?3:2) == (attackPhase==3?1:0);
            if(ArenaObstacleMotion.BlocksSight(here,Aim)) IsRush=IsVolley=false;
        }
        if (colonyMap!=0)
        {
            IsVolley=colonyKind==2 && (colonyMap==3 && !NereidaWorld.IsWet(Aim) ||
                colonyMap==6 && distance<5.4f || colonyMap==8 && sequence%2==1);
            IsRush=colonyKind==0;
            if (colonyKind==4)
            {
                bool lunge = colonyMap==3 && attackPhase==3 && sequence%2==0;
                bool dive = colonyMap==4 && attackPhase==1 && sequence%3!=2;
                bool slide=colonyMap==6 && attackPhase>1 && sequence%3==1;
                IsRush=(lunge || dive || slide) && distance>4 && distance<15 &&
                    (Aim-ArenaCenter).sqrMagnitude<15*15 && !ArenaObstacleMotion.BlocksSight(here,Aim);
            }
            if (!IsVolley && !IsRush)
            {
                warningTime=pattern.Begin(this,colonyMap,colonyKind,attackPhase,sequence++,Aim);
                HangarSignals.Emit(HangarSignals.Cue.Warning,here);
                return;
            }
        }
        sequence++;
        float difficulty=group?group.Difficulty:1;
        if(IsVolley)
            warningTime=IsBoss ? 1.58f-.16f*attackPhase : Mathf.Lerp(1.28f,.8f,difficulty);
        else
        {
            if(!mark) mark=gameObject.AddComponent<DeckPulse>();
            if(IsRush)
            {
                rushAxis=distance>.001f ? to/distance : transform.forward;
                float limit=IsBoss?13.5f:3.05f;
                if (colonyMap!=0 && !IsBoss) limit=colonyMap==4 || colonyMap==10 ? 8.3f :
                    colonyMap>=6 ? 6.95f : 6.1f;
                rushLength=Mathf.Min(limit,distance+.35f);
                if(Physics.SphereCast(here,IsBoss?1.8f:.48f,rushAxis,out var wall,rushLength,
                    LayerMask.GetMask("ArenaObstacle"),QueryTriggerInteraction.Ignore))
                    rushLength=Mathf.Max(0,wall.distance-.06f);
                warningTime=IsBoss?1.34f:Mathf.Lerp(1.1f,.685f,difficulty);
                if (colonyMap!=0 && !IsBoss)
                {
                    warningTime=colonyMap switch { 3=>.85f, 7=>1.07f, 8=>.93f, 10=>.9f, _=>1f };
                    pattern.BeginWake(this,colonyMap,rushAxis,rushLength);
                }
                mark.Lane(here,rushAxis,rushLength,RushRadius);
            }
            else if(role==EnemyRole.Titan)
            {
                warningTime=1.65f-attackPhase*.14f;
                mark.Fissure(Aim,here,attackPhase,fissure++);
            }
            else
            {
                warningTime=IsBoss?1.71f-attackPhase*.19f:1.12f;
                mark.Mark(Aim,attackPhase);
            }
        }
        HangarSignals.Emit(HangarSignals.Cue.Warning,here);
    }

    void Volley(float difficulty)
    {
        Vector3 face=Vector3.ProjectOnPlane(Aim-transform.position,Vector3.up).normalized;
        Vector3 source=transform.position+face*.54f;
        bool probe=motor.Role==EnemyRole.Seeker;
        if(probe && TryGetComponent(out DuneBeast beast)) source=beast.EyeWorld;
        if(colonyMap!=0 && TryGetComponent(out ColonyBeast creature)) source=creature.EyeWorld;
        if(IsBoss) source=transform.position+Vector3.up*.39f+face*1.35f;
        if(ArenaObstacleMotion.BlocksSight(transform.position,source)) return;
        Color tint=IsBoss ? new Color(1,.22f,.035f) : probe ? new Color(1,.06f,.19f) : new Color(.86f,.12f,1);
        float speed=IsBoss?11+attackPhase:Mathf.Lerp(5.4f,9.25f,difficulty);
        if(!IsBoss && (colonyMap==6 || colonyMap==8 || probe && colonyMap==0))
        {
            // Different gaps/speeds, single shared attack turn. Damage is split
            // between the centre and the flanking shots at point-blank range.
            Vector3 lineOut=Aim-source;
            bool ice=colonyMap==6, salvage=colonyMap==8;
            float angleOut=ice?31:salvage?14:12;
            var hue=ice?new Color(.14f,.77f,1):salvage?new Color(1,.51f,.11f):new Color(1,.14f,.19f);
            for(int j=-1;j<=1;j++)
            {
                if(j<0 && !ice && sequence%2==1 || j>0 && !ice && sequence%2==0)continue;
                var axis=Quaternion.Euler(0,j*angleOut,0)*lineOut;
                AlienOrb.Launch(source,source+axis,player,hitPoints*(ice?.53f:.73f),
                    speed*(ice?.98f:salvage?1.32f:.89f),ice?.20f:.26f,hue);
            }
            return;
        }
        AlienOrb.Launch(source,Aim,player,hitPoints,speed,IsBoss?.43f:.25f,tint);
        if(!IsBoss || attackPhase<2)return;
        // A diverging fan; distant dodges can pass through its gaps.
        Vector3 line=Aim-source;
        float angle=attackPhase==3?18:13;
        for(int side=-1;side<=1;side+=2)
            AlienOrb.Launch(source,source+Quaternion.Euler(0,side*angle,0)*line,player,hitPoints*.67f,
                speed*.9f,.33f,tint);
    }

    void AdvanceRush()
    {
        float t=Mathf.Clamp01((Time.time-LastStrikeTime)/rushDuration);
        float eased=t*t*(3-2*t);
        Vector3 from=transform.position;
        Vector3 to=motor.RushStep(rushAxis*((eased-rushProgress)*rushLength), IsBoss?1.8f:.47f);
        rushProgress=eased;
        Vector3 p=player.transform.position;
        Vector3 delta=to-from;
        float along=Mathf.Clamp01(Vector3.Dot(p-from,delta)/Mathf.Max(.000001f,delta.sqrMagnitude));
        Vector3 hit=from+delta*along;
        var gap=p-hit;gap.y=0;
        float reach=RushRadius;
        if (!struck && gap.sqrMagnitude<reach*reach && ((IsBoss && !ColonyBoss) || MeleeLevel(hit,p))
            && (!ColonyBoss || !player.IsInvulnerable)
            && !ArenaObstacleMotion.BlocksSight(hit,p))
        {
            struck=true;
            player.TakeDamageFrom(hitPoints,from);
        }
        if(t>=1 || struck)
        {
            Rushing=false;
            if(IsBoss)
            {
                if(!struck)Expose(colonyMap==6?2.54f:colonyMap==4?1.52f:1.8f);
                dodged=0;
            }
        }
    }
}
}
