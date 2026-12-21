using UnityEngine;
using C = Frontier.Campaign;
using static UnityEngine.Mathf;

// Owns the visual, defenses and attack timeline. Mission directors keep their
// existing activation, gates, objectives, checkpoints and death callbacks.
[DisallowMultipleComponent]
public sealed partial class FoeAgent : MonoBehaviour
{
    public int Id { get; private set; }
    public int Map { get; private set; }
    public int Group { get; private set; }
    public bool Campaign { get; private set; }
    public Transform Target { get; private set; }
    public int Weight => FoeCatalog.Units[Id].weight;
    public int Rank => FoeCatalog.Units[Id].rank;
    public bool Boss => Rank==3;
    public bool Active => Campaign ? sentry && sentry.enabled : walker && walker.enabled;
    public bool Dead { get; private set; }
    public bool TargetAlive => Campaign ? scout && !scout.IsDead && !scout.Hidden : pilot && !pilot.IsDead && !pilot.Hidden;
    public bool Returning => motor!=null && motor.Returning;
    public bool Evading => motor!=null && motor.Evading;
    public float Armor { get; private set; }
    public float MaxArmor { get; private set; }
    public float Radius { get; private set; }
    public float Speed { get; private set; }
    public float Life => Campaign ? guard.CurrentHealth : unit.CurrentHealth;
    float Capacity => Campaign ? guard.maxHealth : unit.maxHealth;
    public float Integrity => (Life+Armor)/Max(1,Capacity+MaxArmor);
    public bool Wounded => Armor<MaxArmor || Life<Capacity;
    public FoeDifficulty Difficulty => Rank switch {
        3=>FoeDifficulty.Boss, 2=>FoeDifficulty.Epic, 1=>FoeDifficulty.Elite, _=>FoeDifficulty.Standard
    };
    public int Experience => (Rank switch {3=>180,2=>85,1=>45,_=>25})+2*(Map-1);

    C.EnemyHealth guard;
    C.EnemyMovement sentry;
    C.PlayerHealth scout;
    EnemyHealth unit;
    EnemyMovement walker;
    PlayerHealth pilot;
    FoeRig rig;
    FoeMotor motor;
    FoeSound sound;
    Vector3 previous;
    float flash,fallStart;
    int lastArmor=-1;
    string armorHint;
    bool settled,bridge;

    public static FoeAgent Bind(GameObject obj,Transform player,int id,int map,bool campaign,int group=0)
    {
        if(obj.TryGetComponent(out FoeAgent existing))return existing;
        var a=obj.AddComponent<FoeAgent>();
        a.Id=id;a.Map=Max(1,map);a.Campaign=campaign;a.Group=group;a.Target=player;
        a.Setup();
        return a;
    }
    void Setup()
    {
        gameObject.name=Boss && Campaign && Map<=FoeCatalog.Bosses.Length && FoeCatalog.Bosses[Map-1].id==Id
            ? C.ColonyPath.BossName(Map) : FoeCatalog.Units[Id].name+(Group>0?" / "+Group:"");
        kit=FoeCatalog.Techniques(Id,Map);
        if(Campaign)
        {
            guard=GetComponent<C.EnemyHealth>();
            sentry=GetComponent<C.EnemyMovement>();
            scout=Target.GetComponent<C.PlayerHealth>();
            sentry.agent=this;
            guard.agent=this;
            GetComponent<C.EnemyAttack>().enabled=false;
            bridge=Target.TryGetComponent(out C.HangarRoutes _);
        }
        else
        {
            unit=GetComponent<EnemyHealth>();
            walker=GetComponent<EnemyMovement>();
            pilot=Target.GetComponent<PlayerHealth>();
            walker.agent=this;
            unit.agent=this;
            GetComponent<EnemyAttack>().enabled=false;
            bridge=Target.TryGetComponent(out HangarRoutes _);
        }
        var stats=FoeCatalog.Durability(Id,Map);
        Protection(stats.hp,stats.plating);
        float size=Weight switch { 0=>.86f,1=>1.06f,2=>1.32f,_=>2.16f };
        if(Id==23 || Id==12 || Id==18)size=1.04f;
        Radius=Weight switch {0=>.45f,1=>.56f,2=>.76f,_=>1.76f};
        Speed=(Weight switch {0=>3.76f,1=>3.25f,2=>2.56f,_=>3.44f})*(1+.024f*(Map-1));
        if(Id==13)Speed*=.67f;
        if(Campaign)sentry.moveSpeed=Speed;else walker.moveSpeed=Speed;
        motor=new FoeMotor(this);
        previous=transform.position;
        rig=gameObject.AddComponent<FoeRig>();
        rig.Build(Id,size,Campaign && bridge && (previous-Target.position).sqrMagnitude>35*35,Map);
        if(TryGetComponent(out MeshRenderer original))original.enabled=false;
        if(TryGetComponent(out CapsuleCollider body))
        {
            float top=rig.Top;
            // Keep low crawlers hittable by both the fixed and shoulder-height emitters.
            body.radius=Radius;
            body.height=Max(1.58f,2*Radius,top);
            body.center=Vector3.up*(body.height*.5f-1);
        }
        sound=gameObject.AddComponent<FoeSound>();
        sound.Build(Id,Weight,Campaign);
        readyAt=Time.time+.7f;
        walls=LayerMask.GetMask("ArenaObstacle");
    }
    void Protection(float hp,float plating)
    {
        MaxArmor=Armor=plating;
        if(Campaign)guard.ConfigureLife(hp);else unit.ConfigureLife(hp);
    }

    // Hydraulic press guarding the fifth sector of Nereida.
    public void Promote()
    {
        int multiplier=FoeCatalog.DefenseScale(Rank);
        Protection(FoeCatalog.RankHealth(1450,Rank),580*multiplier);
        kit=FoeCatalog.Press;
        gameObject.name="Prasa";
    }
    public void Refill()
    {
        if(Dead)return;
        Protection(Capacity,MaxArmor);
        if(Boss)
        {
            CancelAttack();
            phase=0;
            kit=FoeCatalog.Techniques(Id,Map);
        }
        readyAt=Time.time+.83f;
        cursor=0;
    }
    public void Disengage()
    {
        if(Campaign && sentry && sentry.enabled)sentry.SetAlert(false);
    }
    public void OnDodge()=>sound.Dodge();

    internal float Absorb(float damage)
    {
        flash=1;
        float remaining=Armor;
        float loss=DamageAfterArmor(damage,ref remaining);
        Armor=remaining;
        return loss;
    }

    // The practice target must apply exactly the same spill-through as a live foe.
    internal static float DamageAfterArmor(float damage,ref float armor)
    {
        float taken=Min(damage,armor);
        armor-=taken;
        return damage-taken;
    }
    internal void Killed()
    {
        if(Dead)return;
        Dead=true;
        CancelAttack();
        fallStart=Time.time;
        sound.Fall();
    }
    void Suicide()
    {
        float lethal=Capacity+MaxArmor+1;
        if(Campaign)guard.TakeDamage(lethal);else unit.TakeDamage(lethal);
    }
    void Hurt(float damage, Vector3 sourcePoint)
    {
        if(!TargetAlive || Dead || Returning)return;
        if(Campaign)scout.TakeDamageFrom(damage,sourcePoint);else pilot.TakeDamage(damage);
    }
    internal float Ground(Vector3 p)=>!bridge?0:Campaign?C.CommandBridge.Surface(p):CommandBridge.Surface(p);
    void Update()
    {
        if(Dead || !Target || Time.deltaTime<=0 || (Campaign && C.ShuttleFlight.Active))return;
        if(motor.Ready())Fight();
        if(!Dead && volleyCount!=0)AdvanceShots();
    }

    #if UNITY_EDITOR
    internal bool BoundForPlay => motor!=null && rig && sound && Target && kit is {Length:>0};
    internal string BindingState => $"motor {motor!=null} / skin {rig!=null} / sound {sound!=null} / target {Target!=null} / kit {kit?.Length}";
    #endif

    float checkAt,lastPose;
    void LateUpdate()
    {
        // Restoring a paused scene between Update and LateUpdate leaves the
        // previous non-zero deltaTime valid until the end of the frame.
        if(settled || Time.timeScale<=0 || Time.deltaTime<=0 || !rig)return;
        float now=Time.time;
        bool rest=!Active && !Dead && !Returning && flash<=0 && Target;
        if(rest && now<checkAt)return;
        if(rest)
        {
            float d=(transform.position-Target.position).sqrMagnitude;
            if(d>35*35)
            {
                checkAt=now+.16f+(Id%7)*.009f;
                return;
            }
            // Stagger idle breathing. Attacks, hits, active AI and falls skip this throttle.
            checkAt=d>14*14 ? now+.075f : now;
        }
        else checkAt=0;
        float elapsed=rest?Min(.12f,now-lastPose):Time.deltaTime;
        lastPose=now;
        float fall=Dead?Clamp01((Time.time-fallStart)/.72f):0;
        var delta=transform.position-previous;
        previous=transform.position;
        delta.y=0;
        float speed=Dead?0:Min(12,delta.magnitude/Time.deltaTime);
        if(!Dead)sound.Tick(speed);
        rig.Tick(speed,Dead?0:motor.DodgePose,Dead?0:Pose,fall,flash,elapsed);
        flash=Max(0,flash-Time.deltaTime*6);
        if(fall>=1)settled=true;
    }
    void OnDisable()
    {
        if(motor!=null)CancelAttack();
    }
}

