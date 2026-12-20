using UnityEngine;
using Campaign = Frontier.Campaign;

// A foe only tracks its gait and its timbre. The scene shares the instruments
// and voices, including during waves and during the ten-second corpse lifetime.
[DisallowMultipleComponent]
public sealed class FoeSound : MonoBehaviour
{
    static FoeSoundPool pool;
    FoeSoundPool mix;
    int id, weight;
    bool campaign, dead, nextFoot;
    float pitch, travelled, stepLength, nextStep;
    uint seed;
    FoeCue foot;
    bool Metal => id>=19;
    bool Wing => id==1 || id==9;

    public void Build(int id,int weight,bool campaign)
    {
        this.id=id;
        this.weight=weight;
        this.campaign=campaign;
        dead=false;
        seed=unchecked((uint)GetInstanceID()*1597334677u+5353u);
        foot=id switch {
            1 or 9=>FoeCue.Wings,
            7 or 12 or 13 or 18=>FoeCue.Slither,
            8 or 10 or 11 or 15 or 16 or 17=>FoeCue.Paw,
            19 or 20 or 22=>FoeCue.Piston,
            21 or 23 or 24 or 25=>FoeCue.Servo,
            _=>FoeCue.Chitin
        };
        pitch=(1.15f-.12f*weight)*(.916f+(id*37%17)*.0105f);
        stepLength=(.66f+.29f*weight)*(foot==FoeCue.Chitin ? .8f : 1f);
        travelled=stepLength*(.25f+Jitter()*.25f);
        nextStep=Time.time;
        if(!Application.isPlaying)return;
        if(!pool || pool.gameObject.scene!=gameObject.scene)
        {
            var obj=new GameObject("Frontier / hostile sound field");
            if(obj.scene!=gameObject.scene)
                UnityEngine.SceneManagement.SceneManager.MoveGameObjectToScene(obj,gameObject.scene);
            pool=obj.AddComponent<FoeSoundPool>();
        }
        mix=pool;
    }

    // Local audio random stream never touches combat, loot or deployment RNG.
    float Jitter()
    {
        seed=unchecked(1664525u*seed+1013904223u);
        return (seed>>16)/32768f-1f;
    }

    public void Tick(float speed)
    {
        if(dead || !mix || speed<.09f || Time.deltaTime<=0)return;
        travelled+=Time.deltaTime*(Wing ? 3.75f : Mathf.Min(12,speed));
        if(travelled<stepLength || Time.time<nextStep)return;
        travelled=0;
        nextStep=Time.time+.135f+.022f*weight;
        nextFoot=!nextFoot;
        if(!mix.InRange(transform.position,weight==3?22f:15f))return;
        float gain=(.115f+.027f*weight)*Mathf.Lerp(.66f,1f,speed*.3f);
        float rate=nextFoot ? .972f : 1.028f;
        if(campaign && !Wing)
        {
            var ground=GroundFootsteps.TerrainAt(transform.position);
            if(ground==GroundFootsteps.Surface.Sand || ground==GroundFootsteps.Surface.Soil)
            {
                gain*=.78f;
                rate*=.93f;
            }
        }
        Emit(foot,0,gain,rate);
    }

    public void Dodge()
    {
        if(dead)return;
        nextStep=Time.time+.24f;
        travelled=0;
        Emit(Metal ? FoeCue.Thruster : FoeCue.Dodge,1,.195f);
    }

    public void Strike(int kind,int index)
    {
        if(dead)return;
        FoeCue sound=kind switch
        {
            0=>Metal ? FoeCue.Shear : FoeCue.Bite,
            1=>Metal ? FoeCue.Crush : FoeCue.Quake,
            2=>Metal || id==16 ? FoeCue.Burst : FoeCue.Spit,
            3=>Metal ? FoeCue.Mortar : FoeCue.Acid,
            4=>Metal ? FoeCue.Rush : FoeCue.Bellow,
            _=>Metal ? FoeCue.Overload : FoeCue.Rupture
        };
        if(id==25 && kind==2)sound=FoeCue.Precision;
        if(id==22 && kind==2)sound=FoeCue.Rail;
        if(id==4 && kind==2)sound=FoeCue.Beam;
        if(id==7 && (kind==2 || kind==3))sound=FoeCue.Sonar;
        if(id==17 && index==1)sound=FoeCue.Howl;
        if(id==20 && index==0)sound=FoeCue.Drill;
        Emit(sound,kind==5 || weight==3 ? 4 : 3,.32f+.034f*weight,1f+.055f*index);
    }

    public void Fall()
    {
        if(dead)return;
        dead=true;
        Emit(Metal ? FoeCue.Scrap : FoeCue.Collapse,2,.215f+.032f*weight);
    }

    void Emit(FoeCue cue,int priority,float gain,float rate=1)
    {
        if(!mix || !isActiveAndEnabled)return;
        mix.Play(cue,transform.position,priority,gain,pitch*rate*(1f+.034f*Jitter()));
    }
}

internal enum FoeCue
{
    Chitin, Paw, Slither, Wings, Piston, Servo, Dodge, Thruster, Bite, Shear,
    Quake, Crush, Spit, Burst, Acid, Mortar, Bellow, Rush, Rupture, Overload,
    Collapse, Scrap, Precision, Rail, Beam, Sonar, Howl, Drill, Count
}

// Short sounds play at the world position of the event. Project their
// player-relative offset onto the listener so switching to the overhead
// camera doesn't push all close sounds fourteen metres below the listener.
[DefaultExecutionOrder(110)]
internal sealed class FoeSoundPool : MonoBehaviour
{
    const int Voices=8;
    readonly AudioClip[] clips=new AudioClip[(int)FoeCue.Count];
    readonly AudioSource[] channels=new AudioSource[Voices];
    readonly int[] ranks=new int[Voices];
    readonly Vector3[] points=new Vector3[Voices];
    readonly float[] gains=new float[Voices];
    Transform player, listener;
    int warm;
    float duck=1;
    bool sounding;

    void Awake()
    {
        for(int i=0;i<Voices;i++)
        {
            var t=new GameObject("Foe voice "+i).transform;
            t.SetParent(transform,false);
            var voice=channels[i]=t.gameObject.AddComponent<AudioSource>();
            voice.playOnAwake=false;
            voice.spatialBlend=1;
            voice.dopplerLevel=0;
            voice.spread=32;
            voice.rolloffMode=AudioRolloffMode.Linear;
            voice.minDistance=2;
            voice.maxDistance=28;
            voice.bypassReverbZones=true;
        }
    }

    bool Ready()
    {
        if(!player)
        {
            var hero=GameObject.FindGameObjectWithTag("Player");
            if(!hero)return false;
            player=hero.transform;
        }
        if(!listener)
        {
            var cam=Camera.main;
            if(!cam)return false;
            listener=cam.transform;
        }
        return player.gameObject.activeInHierarchy;
    }

    static bool Quiet => Time.timeScale<=0 || LocalGameSettings.EffectsMuted || Campaign.ShuttleFlight.Active;

    internal bool InRange(Vector3 point,float radius) =>
        Ready() && (point-player.position).sqrMagnitude<radius*radius;

    internal void Play(FoeCue cue,Vector3 point,int rank,float gain,float pitch)
    {
        if(!isActiveAndEnabled || Quiet || !InRange(point,27f))return;
        int n=-1,lowest=rank;
        float sum=gain;
        for(int i=0;i<Voices;i++)
        {
            if(!channels[i].isPlaying) { n=i; lowest=-1; continue; }
            sum+=gains[i];
            if(ranks[i]>=lowest)continue;
            lowest=ranks[i];
            n=i;
        }
        if(n<0)return; // A footstep cannot interrupt a danger cue.
        var voice=channels[n];
        if(voice.isPlaying){sum-=gains[n];voice.Stop();}
        int k=(int)cue;
        if(!clips[k])clips[k]=FoeInstrument.Bake(cue);
        voice.clip=clips[k];
        ranks[n]=rank;
        gains[n]=gain;
        points[n]=point;
        duck=Mathf.Min(duck,1f/Mathf.Max(1f,sum));
        voice.priority=184-rank*25;
        voice.pitch=pitch;
        voice.volume=gain*duck;
        voice.transform.position=listener.position+(point-player.position);
        voice.Play();
        sounding=true;
    }

    void LateUpdate()
    {
        // Warm one short clip per frame. A first attack can also request its
        // own clip directly without waiting for the rest of the bank.
        if(warm<clips.Length)
        {
            if(!clips[warm])clips[warm]=FoeInstrument.Bake((FoeCue)warm);
            warm++;
        }
        if(!sounding)return;
        if(Quiet || !Ready()){Silence();return;}
        float sum=0;
        for(int i=0;i<Voices;i++)if(channels[i].isPlaying)sum+=gains[i];
        if(sum<=0){sounding=false;duck=1;return;}
        duck=Mathf.MoveTowards(duck,1f/Mathf.Max(1,sum),Time.deltaTime*2.7f);
        var origin=listener.position-player.position;
        for(int i=0;i<Voices;i++)
        {
            var voice=channels[i];
            if(!voice.isPlaying)continue;
            voice.transform.position=origin+points[i];
            voice.volume=gains[i]*duck;
        }
    }

    void Silence()
    {
        if(!sounding)return;
        foreach(var voice in channels)if(voice)voice.Stop();
        duck=1;
        sounding=false;
    }

    void OnApplicationPause(bool paused){if(paused)Silence();}
    void OnDisable()=>Silence();
    void OnDestroy()
    {
        foreach(var clip in clips)if(clip)Destroy(clip);
    }
}

// Short mono effects. Layer a pitched transient, filtered air or grit and
// resonant tails. Render once on the main thread, never in the audio callback.
internal static class FoeInstrument
{
    const int Hz=22050;
    const float Turn=2*Mathf.PI;
    internal static AudioClip Bake(FoeCue cue)
    {
        float duration=cue<=FoeCue.Servo ? .23f :
            cue==FoeCue.Howl || cue==FoeCue.Overload || cue==FoeCue.Rupture || cue==FoeCue.Drill ? .67f : .45f;
        float[] wave=new float[(int)(Hz*duration)];
        uint state=unchecked((uint)cue*2654435761u+601u);

        // A squared release with a soft attack avoids discontinuities. The
        // glide is fastest near onset, where impact pitch changes abruptly.
        void Tone(float at,float len,float from,float to,float level,float rise=.002f,float rasp=0)
        {
            int start=(int)(Hz*at),end=Mathf.Min(wave.Length,start+(int)(Hz*len));
            float phase=0,inv=1f/(end-start),attack=1f/(rise*Hz);
            for(int i=start;i<end;i++)
            {
                float e=(end-i)*inv;
                float freq=to+(from-to)*e*e*e*e;
                phase+=freq*(Turn/Hz);
                float harmonic=rasp==0 ? 0 : rasp*(Mathf.Sin(phase*1.94f)+.52f*Mathf.Sin(phase*3.13f));
                wave[i]+=level*Mathf.Min(1,(i-start)*attack)*e*e*(Mathf.Sin(phase)+harmonic);
            }
        }

        // Two one-pole filters isolate the texture band. Keep the high and
        // low edges independent for a soft body or a short brittle crack.
        void Grain(float at,float len,float low,float high,float level,float rise=.002f)
        {
            int start=(int)(Hz*at),end=Mathf.Min(wave.Length,start+(int)(Hz*len));
            float a=1-Mathf.Exp(-Turn*high/Hz),b=1-Mathf.Exp(-Turn*low/Hz);
            float fast=0,slow=0,inv=1f/(end-start),attack=1f/(rise*Hz);
            for(int i=start;i<end;i++)
            {
                state=unchecked(state*1664525u+1013904223u);
                float noise=(state>>16)/32768f-1;
                fast+=a*(noise-fast);
                slow+=b*(fast-slow);
                float e=(end-i)*inv;
                wave[i]+=level*Mathf.Min(1,(i-start)*attack)*e*e*(fast-slow);
            }
        }
        void Clack(float at,float f,float amp)
        {
            Grain(at,.054f,960,7840,amp,.0008f);
            Tone(at,.102f,f,f*.94f,.31f*amp,.001f);
            Tone(at+.001f,.076f,f*2.675f,f*2.64f,.18f*amp,.001f);
        }
        void Impact(float at,float amp)
        {
            Tone(at,.202f,189,49,.55f*amp,.002f,.21f);
            Grain(at,.155f,64,920,1.9f*amp);
            Grain(at+.003f,.072f,760,5650,.69f*amp);
        }
        void Air(float at,float amp)
        {
            Grain(at,.267f,127,1620,1.5f*amp,.084f);
            Grain(at+.031f,.17f,1310,6800,.74f*amp,.055f);
        }
        void Blast(float at)
        {
            Impact(at,1f);
            Tone(at,.4f,118,47,.51f,.004f,.2f);
            Grain(at+.02f,.41f,60,480,3.8f,.014f);
            Grain(at+.082f,.27f,420,2450,1.3f,.024f);
        }
        switch(cue)
        {
            case FoeCue.Chitin:
                Clack(0,823,.57f); Clack(.034f,613,.44f); Clack(.084f,1260,.25f);
                Grain(.005f,.135f,127,1380,.87f);
                break;
            case FoeCue.Paw:
                Impact(0,.61f); Grain(.043f,.17f,440,3170,.68f,.021f);
                Clack(.071f,682,.17f);
                break;
            case FoeCue.Slither:
                Grain(0,.22f,78,890,1.8f,.058f);
                Grain(.034f,.19f,1210,6440,.52f,.046f);
                for(int i=0;i<5;i++)Tone(.013f+i*.022f,.041f,180+i*64,518+i*67,.13f,.006f);
                break;
            case FoeCue.Wings:
                Grain(0,.19f,94,1170,2.4f,.052f);
                Grain(.054f,.165f,570,3410,.69f,.041f);
                Tone(.017f,.16f,170,66,.23f,.025f,.18f);
                break;
            case FoeCue.Piston:
                Impact(0,.81f); Clack(.011f,414,.74f); Clack(.077f,841,.34f);
                Grain(.058f,.17f,2070,6870,.56f,.018f);
                break;
            case FoeCue.Servo:
                Clack(0,623,.62f); Clack(.062f,915,.37f);
                Tone(.004f,.177f,426,690,.11f,.034f,.38f);
                Grain(.036f,.139f,140,2250,.63f,.011f);
                break;
            case FoeCue.Dodge:
                Air(0,1f); Grain(.098f,.26f,138,635,.95f,.054f);
                Clack(.182f,848,.18f);
                break;
            case FoeCue.Thruster:
                Clack(0,735,.4f); Air(0,1.2f);
                Tone(.012f,.28f,196,510,.24f,.017f,.19f);
                Grain(.095f,.257f,60,500,1.31f);
                break;
            case FoeCue.Bite:
                Air(0,.89f); Impact(.084f,.65f);
                Clack(.076f,1063,.56f); Clack(.102f,560,.45f);
                Grain(.097f,.216f,410,2200,1.2f);
                break;
            case FoeCue.Shear:
                Tone(0,.14f,1170,340,.19f,.032f,.53f);
                Air(0,.96f); Clack(.079f,970,.86f); Impact(.088f,.58f);
                Tone(.085f,.31f,1282,1211,.28f);
                break;
            case FoeCue.Quake:
                Blast(.008f);
                for(int i=1;i<=5;i++)Clack(.051f*i,278+i*123,.45f/i);
                break;
            case FoeCue.Crush:
                Blast(0); Clack(.005f,395,1.1f); Clack(.067f,643,.5f);
                Tone(.011f,.408f,305,249,.42f,.003f,.51f);
                break;
            case FoeCue.Spit:
                Grain(0,.264f,240,4620,.74f,.015f);
                for(int i=0;i<6;i++)Tone(.011f*i,.126f,223+i*93,980-i*86,.217f,.006f,.21f);
                Impact(.03f,.42f);
                break;
            case FoeCue.Burst:
                for(int i=0;i<3;i++)
                {
                    float t=i*.072f;
                    Grain(t,.083f,730,7320,1.46f,.00065f);
                    Impact(t,.86f); Clack(t+.029f,1084-i*124,.37f);
                }
                break;
            case FoeCue.Acid:
                Impact(0,.76f); Grain(.008f,.34f,420,6380,.94f,.027f);
                for(int i=0;i<10;i++)Tone(.028f*i,.082f,330+i*23,625+i*70,.17f,.005f);
                break;
            case FoeCue.Mortar:
                Tone(0,.253f,316,61,.64f,.004f,.38f);
                Blast(.007f); Clack(.076f,735,.65f);
                break;
            case FoeCue.Bellow:
                Tone(0,.44f,72,131,.52f,.057f,.64f);
                Tone(0,.434f,73,125,.31f,.059f,.46f);
                Grain(.006f,.407f,216,1520,1.41f,.045f); Air(.066f,.85f);
                break;
            case FoeCue.Rush:
                Air(0,1f); Air(.089f,1f);
                Tone(.005f,.418f,105,467,.33f,.081f,.33f);
                Clack(.012f,825,.39f); Clack(.224f,494,.31f);
                break;
            case FoeCue.Rupture:
                Blast(0); Grain(.042f,.55f,420,6730,1.36f,.019f);
                for(int i=0;i<9;i++)Impact(.053f*i,.34f-.031f*i);
                break;
            case FoeCue.Overload:
                Blast(.015f); Grain(0,.13f,1220,7870,2.07f);
                Tone(.042f,.61f,1191,62,.32f,.011f,.48f);
                for(int i=0;i<6;i++)Clack(.073f*i,1440-i*181,.87f-.11f*i);
                break;
            case FoeCue.Collapse:
                Grain(0,.34f,110,925,1.53f,.065f);
                Tone(.008f,.26f,219,57,.182f,.021f,.43f);
                Impact(.165f,.78f); Grain(.183f,.248f,268,2920,.98f);
                break;
            case FoeCue.Scrap:
                Tone(0,.22f,680,119,.21f,.016f,.44f);
                Impact(.152f,.95f); Clack(.071f,1246,.62f);
                Clack(.161f,488,.87f); Clack(.237f,625,.52f); Clack(.305f,1425,.26f);
                break;
            case FoeCue.Precision:
                Grain(0,.09f,814,8700,1.85f,.0007f);
                Impact(.003f,.99f); Clack(.056f,676,.52f);
                Grain(.084f,.33f,126,1800,1.28f,.019f);
                break;
            case FoeCue.Rail:
                Grain(0,.09f,860,8300,1.93f,.0006f);
                Tone(.003f,.34f,2400,136,.46f,.001f,.24f);
                Blast(.007f); Clack(.093f,854,.61f);
                break;
            case FoeCue.Beam:
                for(int i=0;i<3;i++)Tone(.016f*i,.33f,980+i*53,196+i*12,.39f,.014f,.19f);
                Grain(.019f,.23f,610,4780,.91f,.018f);
                break;
            case FoeCue.Sonar:
                for(int i=0;i<3;i++)Tone(.081f*i,.26f,248,704,.41f-.1f*i,.014f,.38f);
                Air(0,.63f);
                break;
            case FoeCue.Howl:
                Tone(0,.61f,224,489,.44f,.083f,.49f);
                Tone(.063f,.59f,532,125,.24f,.072f,.56f);
                Grain(.004f,.54f,345,2340,1.32f,.072f);
                break;
            case FoeCue.Drill:
                Tone(0,.63f,153,305,.36f,.071f,.39f);
                Grain(.01f,.636f,740,4420,1.04f,.107f);
                for(int i=0;i<15;i++)Clack(.014f+.036f*i,620+i*34,.39f-.019f*i);
                break;
        }

        // Short early reflections give small speakers a trace of the impact
        // even at pitches below their useful bass range.
        int feedback=Hz*27/1000;
        float peak=.001f;
        for(int i=0;i<wave.Length;i++)
        {
            if(i>=feedback)wave[i]+=.146f*wave[i-feedback];
            if(i>=wave.Length-220)wave[i]*=(wave.Length-1-i)/220f;
            peak=Mathf.Max(peak,Mathf.Abs(wave[i]));
        }
        float scale=.82f/peak;
        for(int i=0;i<wave.Length;i++)wave[i]*=scale;
        var clip=AudioClip.Create("Frontier / "+cue,wave.Length,1,Hz,false);
        clip.SetData(wave,0);
        return clip;
    }
}
