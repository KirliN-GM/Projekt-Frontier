namespace Frontier.Campaign
{
using UnityEngine;

// Locally authored PCM, with the filter sweeps, harmonics, spatial reflections
// and tails baked into the assets. The game only mixes short, preloaded clips.
[DefaultExecutionOrder(110)]
[DisallowMultipleComponent]
public sealed class HangarSignals : MonoBehaviour
{
    public enum Cue
    {
        Pulse, Hit, Cleared, Warning, Hurt, Wave, OrbCast, OrbBurst, Charged, Roll, Swipe, ClawHit,
        Uplink, Arrival, Liftoff, Gate, Footstep
    }

    // One slot per cue plus two other pulse articulations and a second roll.
    // 232 ms tails overlap at 10 pulses/s, so a new shot never cuts off the last.
    const int PulseB = (int)Cue.Footstep + 1, PulseC = PulseB + 1, RollB = PulseC + 1;
    const string Bank = "FrontierAudio/";
    static readonly int[] cycle = { (int)Cue.Pulse, PulseB, PulseC };
    static readonly float[] gain = {
        .218f, .103f, .157f, .133f, .183f, .364f, .298f, .468f, .083f, .132f,
        .235f, .337f, .132f, .445f, .464f, .311f, .143f, .212f, .215f, .121f
    };

    static HangarSignals active;
    readonly AudioSource[] voices = new AudioSource[gain.Length];
    readonly Vector3?[] origins = new Vector3?[gain.Length];
    readonly double[] busyUntil = new double[gain.Length];
    int pulse;
    int clawFrame = -1;
    double nextRoll, duckEnd, end;
    float headroom = 1, duck = 1;
    bool sounding, gameplayActive;
    GroundFootsteps.Boots boots;
    GroundFootsteps.Surface deck;

    static bool IsFlight(int i) => i >= (int)Cue.Uplink && i <= (int)Cue.Footstep;

    void Awake()
    {
        boots = new GroundFootsteps.Boots();
        for (int i=0; i<voices.Length; i++)
        {
            string key = i == PulseB ? "PulseB" : i == PulseC ? "PulseC" :
                i == RollB ? "Roll" : ((Cue)i).ToString();
            var clip = Resources.Load<AudioClip>(Bank + key);
            if (!clip)
            {
                Debug.LogError("Missing Frontier audio clip " + key, this);
                continue;
            }
            // These cues can be either local UI/ability feedback or world
            // events. Give each its own transform without adding a voice.
            bool positional = (Cue)i is Cue.Warning or Cue.Swipe or Cue.ClawHit or Cue.OrbCast or Cue.OrbBurst or Cue.Wave;
            var host = gameObject;
            if (positional)
            {
                host = new GameObject("Signal / " + key);
                host.transform.SetParent(transform,false);
            }
            var source = voices[i] = host.AddComponent<AudioSource>();
            source.playOnAwake = false;
            if (positional) FieldAudio.Configure(source,42);
            source.ignoreListenerPause = IsFlight(i);
            source.spatialBlend = 0;
            source.volume = gain[i];
            source.pitch = i == RollB ? 1.075f : 1;
            source.clip = clip;
        }
    }

    void OnEnable() => active = this;

    void OnDisable()
    {
        if (active == this) active = null;
        Silence();
    }

    void OnApplicationPause(bool paused)
    {
        if (paused) Silence();
    }

    void OnDestroy()
    {
        // Clips are shared Resources assets, not per-scene AudioClip instances.
        foreach (var voice in voices) if (voice)
        {
            if (voice.gameObject == gameObject) Destroy(voice);
            else Destroy(voice.gameObject);
        }
    }

    internal void StopFlight() => Silence();

    void Silence()
    {
        for (int i=0; i<voices.Length; i++)
        {
            if (voices[i]) voices[i].Stop();
            busyUntil[i] = 0;
        }
        nextRoll = end = duckEnd = 0;
        headroom = duck = 1;
        gameplayActive = sounding = false;
    }

    // The fly-in is animated on the unscaled clock. Silence the battle once
    // on entering the cutscene, leaving the dedicated flight voices alone.
    void StopGameplay()
    {
        if (!gameplayActive) return;
        for (int i=0; i<voices.Length; i++)
        {
            if (IsFlight(i)) continue;
            if (voices[i]) voices[i].Stop();
            busyUntil[i] = 0;
        }
        gameplayActive = false;
        nextRoll = duckEnd = 0;
        duck = 1;
    }

#if UNITY_EDITOR
    public static event System.Action<Cue> Observed;
#endif

    public static void Emit(Cue cue)
    {
        if (!active || Time.timeScale <= 0 || LocalGameSettings.EffectsMuted) return;
        active.Trigger(cue, AudioSettings.dspTime);
    }

    internal static void Emit(Cue cue, Vector3 origin)
    {
        if (!active || Time.timeScale <= 0 || LocalGameSettings.EffectsMuted) return;
        active.Trigger(cue, AudioSettings.dspTime,origin);
    }

    public static void FlightStep(Vector3 position, bool onRamp)
    {
        if (!active) return;
        active.deck = onRamp ? GroundFootsteps.Surface.Metal : GroundFootsteps.TerrainAt(position);
        Flight(Cue.Footstep);
    }

    public static void Flight(Cue cue)
    {
        if (!active || !IsFlight((int)cue) || LocalGameSettings.EffectsMuted) return;
        if (Time.timeScale <= 0) active.StopGameplay();
        active.Trigger(cue, AudioSettings.dspTime);
    }

    bool Busy(int i, double now) => busyUntil[i] > now || (voices[i] && voices[i].isPlaying);

    void Trigger(Cue cue, double now, Vector3? origin=null)
    {
        // The HUD also notices the health loss during LateUpdate. Use just
        // the claw's impact for this frame instead of doubling the thump.
        if (cue == Cue.Hurt && Time.frameCount == clawFrame) return;
#if UNITY_EDITOR
        Observed?.Invoke(cue);
#endif
        int i = (int)cue;
        if (cue == Cue.Pulse)
        {
            for (int k=0; k<cycle.Length; k++)
            {
                i = cycle[pulse];
                pulse = (pulse+1)%cycle.Length;
                if (!Busy(i,now)) break;
            }
        }
        else if (cue == Cue.Roll)
        {
            if (now < nextRoll) return;
            if (Busy(i,now)) i = RollB;
        }

        // A group of hits or several cooldowns ending together plays one cue.
        var voice = voices[i];
        if (!voice || (cue != Cue.Footstep && Busy(i,now))) return;
        if (voice.transform != transform)
        {
            // Keep a centre component in threat warnings even at the edge
            // of hearing range and for single-speaker phones.
            origins[i] = origin;
            voice.spatialBlend = origin.HasValue && FieldAudio.Place(voice,origin.Value)
                ? (cue == Cue.Warning ? .7f : 1f) : 0f;
        }
        if (cue == Cue.Footstep)
        {
            boots.Prepare(voice, deck, HeavyPilot.Selected);
            if (!voice.clip) return;
        }
        if (cue == Cue.Roll) nextRoll = now+.14;
        if (cue == Cue.ClawHit)
        {
            clawFrame = Time.frameCount;
            duck = Mathf.Min(duck,.64f);
            duckEnd = System.Math.Max(duckEnd,now+.115);
        }
        if (cue == Cue.Wave || cue == Cue.OrbCast || cue == Cue.OrbBurst)
        {
            duck = Mathf.Min(duck, cue == Cue.OrbBurst ? .34f : .52f);
            duckEnd = System.Math.Max(duckEnd, now + (cue == Cue.OrbBurst ? .44 : .22));
        }
        busyUntil[i] = now + voice.clip.length / voice.pitch;
        end = System.Math.Max(end,busyUntil[i]);
        sounding = true;
        if (!IsFlight(i)) gameplayActive = true;
        Mix(now, 0);
        voice.Play();
    }

    void LateUpdate()
    {
        if (!sounding) return;
        if (LocalGameSettings.EffectsMuted)
        {
            Silence();
            return;
        }
        if (Time.timeScale <= 0) StopGameplay();
        double now = AudioSettings.dspTime;
        if (now > end + .1) { gameplayActive = sounding = false; duck = headroom = 1; return; }
        for (int i=0; i<voices.Length; i++)
            if (origins[i].HasValue && voices[i] && voices[i].isPlaying)
                FieldAudio.Place(voices[i],origins[i].Value);
        if (duck < 1 || headroom < 1) Mix(now, Time.unscaledDeltaTime);
    }

    float Level(int i) => (i == (int)Cue.Pulse || i == PulseB || i == PulseC || i == (int)Cue.Hit)
        ? gain[i]*duck : gain[i];

    void Mix(double now, float dt)
    {
        // Reserve headroom before starting the next voice. Slow release and
        // selective ducking keep warnings audible over an energy detonation.
        if (now >= duckEnd) duck = Mathf.MoveTowards(duck,1,dt*2.35f);
        float sum = 0;
        for (int i=0; i<voices.Length; i++)
            if (Busy(i,now)) sum += Level(i);
        float safe = sum > .95f ? .95f/sum : 1;
        headroom = Mathf.Min(safe,headroom + dt*2.75f);
        for (int i=0; i<voices.Length; i++)
            if (voices[i] && Busy(i,now)) voices[i].volume = Level(i)*headroom;
    }
}
}
