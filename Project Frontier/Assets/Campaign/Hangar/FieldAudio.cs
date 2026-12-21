namespace Frontier.Campaign
{
using UnityEngine;

// A diffuse room tone, a localised environmental detail and one channel
// per machine family. No per-machine AudioSources or per-frame raycasts.
[DefaultExecutionOrder(110)]
[DisallowMultipleComponent]
public sealed class FieldAudio : MonoBehaviour
{
    internal enum Noise { Press, Alarm, Conveyor, Furnace, Detail }
    static FieldAudio active;
    readonly AudioSource[] channels = new AudioSource[(int)Noise.Detail+1];
    readonly Vector3[] positions = new Vector3[(int)Noise.Detail+1];
    PlayerHealth pilot;
    Camera lens;
    AudioSource bed;
    System.Random dice;
    bool indoor, running;
    float nextDetail;
    int map;

    internal void Begin(PlayerHealth hero,int destination)
    {
        pilot=hero;
        map=destination;
        indoor=CampaignRules.Indoor(map);
        var rig=FindAnyObjectByType<HangarCamera>();
        lens=rig ? rig.GetComponent<Camera>() : Camera.main;
        dice=new System.Random(unchecked(System.Environment.TickCount*43+destination));
        bed=gameObject.AddComponent<AudioSource>();
        bed.playOnAwake=false;
        bed.loop=true;
        bed.spatialBlend=0;
        bed.volume=0;
        bed.priority=211;
        bed.clip=FieldTones.Room(map);
        for(int i=0;i<channels.Length;i++)
        {
            var cue=(Noise)i;
            if(!indoor && cue!=Noise.Detail)continue;
            var point=new GameObject("Environment / "+cue);
            point.transform.SetParent(transform,false);
            var voice=channels[i]=point.AddComponent<AudioSource>();
            voice.playOnAwake=false;
            Configure(voice,cue==Noise.Alarm?39:28);
            voice.priority=cue==Noise.Alarm?155:cue==Noise.Detail?219:198;
            voice.clip=FieldTones.Signal(map,cue);
        }
        nextDetail=Time.time+3;
    }

    internal static void Configure(AudioSource voice,float reach)
    {
        voice.spatialBlend=1;
        voice.rolloffMode=AudioRolloffMode.Linear;
        voice.minDistance=3;
        voice.maxDistance=reach;
        voice.spread=28;
        voice.dopplerLevel=0;
        voice.bypassReverbZones=true;
    }

    // The listener rides the camera. Translate world origins by the same
    // offset, preserving direction and pilot distance across TOP / TPP / FPS.
    internal static bool Place(AudioSource voice,Vector3 position)
    {
        if(!active || !active.pilot || !active.lens)return false;
        voice.transform.position=active.lens.transform.position+(position-active.pilot.transform.position);
        return true;
    }

    bool Audible => Time.timeScale>0 && !ShuttleFlight.Active && !MissionTravel.Busy &&
        pilot && !pilot.IsDead && pilot.gameObject.activeInHierarchy &&
        lens && lens.isActiveAndEnabled && !LocalGameSettings.EffectsMuted;

    internal static void Machine(Vector3 position,Noise cue)
    {
        if(active && active.indoor && active.Audible)active.Play(position,cue);
    }

    // The two elevated lines share one moving detail voice. Trigger as
    // the nearest carriage approaches instead of playing from a random point.
    Transform passing;
    internal static void Tram(Transform car)
    {
        var mix=active;
        if(!mix || mix.map!=14 || !mix.Audible || Time.time<mix.nextDetail)return;
        var jobs=FieldJobs.For(mix.pilot);
        if(jobs && jobs.Talking)return;
        var delta=car.position-mix.pilot.transform.position;
        if(Mathf.Abs(delta.z)>12 || delta.sqrMagnitude>26*26)return;
        mix.passing=car;
        mix.Play(car.position,Noise.Detail);
        mix.nextDetail=Time.time+3;
    }

    void Play(Vector3 position,Noise cue)
    {
        int i=(int)cue;
        var source=channels[i];
        if(!source || source.isPlaying ||
           (position-pilot.transform.position).sqrMagnitude>=source.maxDistance*source.maxDistance)return;
        positions[i]=position;
        if(!Place(source,position))return;
        float gain=cue switch {
            Noise.Press=>.225f, Noise.Alarm=>.135f, Noise.Conveyor=>.132f,
            Noise.Furnace=>.163f, _=>.108f
        };
        // One occlusion query at the onset. Do not mask combat telegraphs.
        if(ArenaObstacleMotion.BlocksSight(pilot.transform.position,position))gain*=.54f;
        source.volume=gain;
        source.pitch=cue==Noise.Alarm?1:cue==Noise.Detail?Range(.82f,1.18f):Range(.945f,1.055f);
        source.Play();
    }

    float Range(float low,float high)=>Mathf.Lerp(low,high,(float)dice.NextDouble());

    void LateUpdate()
    {
        if(!Audible){if(running)Silence();return;}
        running=true;
        var jobs=FieldJobs.For(pilot);
        bool talking=jobs && jobs.Talking;
        float voltage=indoor?1-.78f*IndustrialPower.Outage:1;
        float target=(talking?.037f:.095f)*voltage;
        bed.volume=Mathf.MoveTowards(bed.volume,target,.14f*Time.deltaTime);
        if(!bed.isPlaying)bed.Play();
        if(map!=14 && Time.time>=nextDetail && !talking && voltage>.5f)
        {
            nextDetail=Time.time+Range(5.4f,12.6f);
            Vector3 offset=Quaternion.Euler(0,Range(0,360),0)*Vector3.forward*Range(6,16);
            Play(pilot.transform.position+offset+Vector3.up*Range(-.35f,3.8f),Noise.Detail);
        }
        if(passing)positions[(int)Noise.Detail]=passing.position;
        for(int i=0;i<channels.Length;i++)
            if(channels[i] && channels[i].isPlaying)Place(channels[i],positions[i]);
    }

    void Silence()
    {
        running=false;
        if(bed){bed.Stop();bed.volume=0;}
        foreach(var source in channels)if(source)source.Stop();
    }

    void OnApplicationPause(bool paused){if(paused)Silence();}
    void OnEnable()=>active=this;
    void OnDisable()
    {
        if(active==this)active=null;
        Silence();
    }

    void OnDestroy()
    {
        if(bed){Destroy(bed.clip);Destroy(bed);}
        foreach(var source in channels)if(source)
        {
            Destroy(source.clip);
            Destroy(source.gameObject);
        }
    }

#if UNITY_EDITOR
    internal void VerifyLive(int expected)
    {
        if(active!=this || map!=expected || !lens || !lens.GetComponent<AudioListener>() ||
           !bed || !bed.loop || !bed.clip || bed.clip.length<3 || bed.spatialBlend!=0)
            throw new System.InvalidOperationException("Frontier / audio listener or bed / "+expected);
        var testOffset=new Vector3(-3.2f,4.5f,7.1f);
        int count=0;
        for(int i=0;i<channels.Length;i++)
        {
            var s=channels[i];
            if(!s && !indoor && i!=(int)Noise.Detail)continue;
            if(!s || !s.clip || s.clip.channels!=1 || s.spatialBlend!=1 ||
                s.rolloffMode!=AudioRolloffMode.Linear || s.dopplerLevel!=0 ||
                !Place(s,pilot.transform.position+testOffset) ||
                (s.transform.position-lens.transform.position-testOffset).sqrMagnitude>.00001f)
                throw new System.InvalidOperationException("Frontier / spatial channel "+i+" / "+expected);
            count++;
        }
        if(Time.timeScale<=0 && Audible)
            throw new System.InvalidOperationException("Frontier / audible during pause");
        Debug.Log($"Frontier / Spatial / OK / map {map} / {count} directional voices and ambience");
    }
#endif
}
}
