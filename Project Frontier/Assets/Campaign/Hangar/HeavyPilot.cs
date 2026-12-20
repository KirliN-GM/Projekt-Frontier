namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

// The chosen pilot persists across flights. All timed state belongs to this
// particular pilot in this scene: changing maps must never carry a dash over.
[DisallowMultipleComponent, DefaultExecutionOrder(10)]
public sealed class HeavyPilot : MonoBehaviour
{
    static readonly ClassPower.Profile HeavyStats=new(160,85,0,6,18,"Nocna zmiana","Night Shift");
    public const float Duration=6f, Distance=10f, Power=90f, WaveRange=5.25f;
    const float RushSeconds=.41f;
    static HeavyPilot current;
    public static FrontierRole Role { get; private set; }
    public static bool Selected => Role==FrontierRole.Heavy;
    public static ClassPower.Profile Spec(FrontierRole role) =>
        PilotTalents.Improve(role,role==FrontierRole.Heavy ? HeavyStats : ClassPower.Specs[(int)role]);
    public static float SpeedFactor => Spec(Role).speed*.01f*(Role==FrontierRole.Assault && PowerActive?1.35f:1f);
    public static bool Hidden => Role==FrontierRole.Scout && PowerActive;
    public static bool PowerActive => !Selected && current && current.skill!=null && current.skill.Active;
    public static float PowerRemaining => !Selected && current && current.skill!=null ? current.skill.Remaining : 0f;
    public static bool PowerReady => !Selected && current && current.skill!=null && current.skill.Ready;
    public static void ActivatePower() { if(PowerReady)current.skill.Activate(); }
    internal static float PowerDefense => !PowerActive ? 1f : Role switch
    {
        FrontierRole.Technician=>.5f, FrontierRole.Assault=>.75f, _=>1f
    };
    PilotSkill skill;
    public static bool Charging => Selected && current && current.running;
    public static bool Overdrive => Selected && current && Time.time<current.ventAt;
    public static Vector3 ChargeDirection => current ? current.direction : Vector3.forward;
    public static float BoostLeft => Overdrive ? current.ventAt-Time.time : 0f;
    readonly HashSet<EnemyHealth> struck=new();
    PlayerMovement motor;
    WeaponShooting gun;
    Vector3 direction;
    bool running;
    float elapsed,travelled,ventAt,shakeUntil;
    int mask;
    FrontierAbilityFX ribbon;
    AudioSource channel;
    bool soundPaused;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        current=null;
        Role=FrontierRole.Scout;
    }

    // PlayerProgression loads the authoritative class and its saved outfit
    // before health, motion, weapon and menu initialization.
    internal static void InitRole(FrontierRole role) => Role=role;

    internal static void Choose(FrontierRole value, PlayerHealth player)
    {
        if(value==Role || !player || player.IsDead || Charging || (uint)value>4 ||
            !player.TryGetComponent(out PlayerProgression progression) || progression.Gear==null) return;
        float oldMax=player.MaxHealth;
        if(current)current.Cancel();
        progression.SelectRole(value);
        InitRole(progression.Gear.role);
        player.RefreshArmor(oldMax);
        var visual=player.GetComponentInChildren<ScoutMotion>(true);
        if(visual)visual.ApplyPilot();
        var action=player.GetComponentInChildren<WeaponShooting>(true);
        if(action)action.ApplyGear();
    }
    internal void Bind(WeaponShooting source)
    {
        current=this;
        gun=source; motor=source.playerMovement;
        skill=new PilotSkill(gun,motor);
        mask=LayerMask.GetMask("ArenaObstacle");
    }
    internal bool BeginRush()
    {
        if(!Selected || running || !motor || motor.IsJumping || motor.IsDodging) return false;
        direction=motor.GetMovementDirection();
        if(direction.sqrMagnitude<.001f) direction=Vector3.ProjectOnPlane(motor.transform.forward,Vector3.up);
        direction.Normalize();
        elapsed=travelled=0;
        struck.Clear();
        running=true;
        ribbon=FrontierAbilityFX.Rush(motor.transform,direction);
        Sound("Surge",.41f);
        Shout("WalecVoice");
        return true;
    }
    internal void Boost()
    {
        ventAt=Time.time+Duration;
        Sound("SpinUp",.32f);
        Shout("NocnaVoice");
    }

    void Update()
    {
        if(current!=this)return;
        if(!Selected){skill?.Tick();return;}
        if(Time.timeScale<=0 && !MissionTravel.Busy)
        {
            if(!soundPaused)
            {
                if(channel)channel.Pause();
                if(speech)speech.Pause();
                soundPaused=true;
            }
            return;
        }
        if(soundPaused)
        {
            soundPaused=false;
            if(LocalGameSettings.EffectsMuted)
            {
                if(channel)channel.Stop();
                if(speech)speech.Stop();
            }
            else
            {
                if(channel)channel.UnPause();
                if(speech)speech.UnPause();
            }
        }
        if(!motor || !motor.isActiveAndEnabled || !gun || !gun.isActiveAndEnabled || MissionTravel.Busy)
        {
            if(running || ventAt>0)Cancel();
            return;
        }
        if(Time.timeScale<=0) return;
        if(ventAt>0 && Time.time>=ventAt)
        {
            ventAt=0;
            Sound("Vent",.32f);
        }
        if(running) Advance();
    }

    void Advance()
    {
        elapsed=Mathf.Min(RushSeconds,elapsed+Time.deltaTime);
        float progress=elapsed/RushSeconds;
        // Handle slopes and corners in short sweeps even on a missed frame.
        float remaining=Distance*(1.25f*progress-.25f*progress*progress)-travelled;
        var body=motor.transform;
        bool contact=false;
        while(remaining>.00001f && running)
        {
            float step=Mathf.Min(.4f,remaining);
            var from=body.position;
            var at=motor.ChargeStep(from,direction*step,step*RushSeconds/Distance);
            var horizontal=at-from;
            horizontal.y=0;
            float clear=horizontal.magnitude;
            contact|=(horizontal-direction*step).sqrMagnitude>.00001f;
            body.position=at;
            Hit(from,at,false);
            travelled+=clear;
            remaining-=step;
            if(contact)break;
        }
        if(!running || (!contact && elapsed<RushSeconds))return;
        running=false;
        if(ribbon)ribbon.StopRush();
        if(contact)
        {
            var point=body.position;
            Hit(point,point,true);
            FrontierAbilityFX.Crash(point-Vector3.up*(motor.groundHeight-.11f),WaveRange);
            shakeUntil=Time.time+.22f;
            HangarSignals.Emit(HangarSignals.Cue.OrbBurst);
        }
        struck.Clear();
    }

    void Hit(Vector3 from,Vector3 at,bool shock)
    {
        var units=EnemyMovement.Units;
        var tangent=Vector3.Cross(Vector3.up,direction);
        for(int i=units.Count-1;i>=0;i--)
        {
            var enemy=units[i];
            if(!enemy || enemy.target!=motor.transform)continue;
            Vector3 center=enemy.transform.position;
            Vector3 delta=center-at;
            if(delta.sqrMagnitude>(shock?48f:13f))continue;
            if(!enemy.TryGetComponent(out EnemyHealth hp) || !hp.Aimable || struck.Contains(hp))continue;
            float radius=enemy.TryGetComponent(out CapsuleCollider hull) ? hull.radius : .55f;
            var closest=shock ? at : from+direction*Mathf.Clamp(Vector3.Dot(center-from,direction),0,Vector3.Distance(at,from));
            Vector3 separation=center-closest;
            if(separation.magnitude>radius+(shock?WaveRange:.88f) ||
               Physics.Linecast(closest,center,mask,QueryTriggerInteraction.Ignore))continue;
            struck.Add(hp);
            hp.TakeDamage(Power*PilotTalents.Rush);
            if(!hp || hp.IsDead)continue;
            delta.y=0;
            float side=Vector3.Dot(tangent,delta);
            if(Mathf.Abs(side)<.05f)side=(struck.Count&1)==0?1:-1;
            var push=shock && delta.sqrMagnitude>.01f ? delta : tangent*Mathf.Sign(side)+direction*.36f;
            StartCoroutine(enemy.PushAway(hp,push,shock?9:7));
        }
    }
    internal static void CameraImpulse(Transform camera)
    {
        if(!current || Time.timeScale<=0 || !Selected)return;
        float amount=Mathf.Clamp01((current.shakeUntil-Time.time)/.22f);
        if(Charging)amount=.32f;
        if(amount<=0)return;
        camera.localRotation*=Quaternion.Euler(Mathf.Sin(Time.time*94)*amount*.65f,0,Mathf.Sin(Time.time*69)*amount*.48f);
    }
    AudioSource speech;
    void Shout(string key)
    {
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR
        if(LocalGameSettings.EffectsMuted || (speech && speech.isPlaying))return;
        if(!speech){speech=gameObject.AddComponent<AudioSource>();speech.playOnAwake=false;speech.spatialBlend=0;}
        var cue=Resources.Load<AudioClip>("FrontierAudio/"+key);
        if(cue)speech.PlayOneShot(cue,.46f);
#endif
    }
    void Sound(string key,float amount)
    {
        if(LocalGameSettings.EffectsMuted)return;
        if(!channel){channel=gameObject.AddComponent<AudioSource>();channel.playOnAwake=false;channel.spatialBlend=0;}
        var cue=Resources.Load<AudioClip>("FrontierAudio/"+key);
        if(cue)channel.PlayOneShot(cue,amount);
    }
    void Cancel()
    {
        skill?.Stop();
        soundPaused=false;
        running=false;
        ventAt=shakeUntil=0;
        if(channel)channel.Stop();
        if(speech)speech.Stop();
        if(ribbon)ribbon.StopRush();
        struck.Clear();
    }
    void OnDisable(){ Cancel(); if(current==this)current=null; }
    void OnEnable(){ if(gun)current=this; }
}
}
