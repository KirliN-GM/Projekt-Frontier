namespace Frontier.Campaign
{
using UnityEngine;

// One voice per gun. Bake the short mechanical sounds on gear change, never during a shot.
internal sealed class ReloadAudio
{
    enum Mechanism { Compact, Rifle, Bolt, Rotary, Belt, Cell }

    static Mechanism Select(GearKind category, FrontierRole role) => category switch {
        GearKind.SMG => Mechanism.Compact,
        GearKind.Sniper => Mechanism.Bolt,
        GearKind.Heavy when role == FrontierRole.Heavy => Mechanism.Belt,
        GearKind.Heavy => Mechanism.Rotary,
        GearKind.Laser => Mechanism.Cell,
        _ => Mechanism.Rifle
    };

    // Match ScoutGear.FeedContact: release, remove, seat and lock.
    static readonly float[] Contacts = { .20f, .45f, .68f, .82f };
    const int Rate = 24000;
    readonly AudioClip[] clips = new AudioClip[Contacts.Length];
    AudioSource voice;
    Mechanism mechanism;
    int next;

    internal void Equip(GameObject host, GearKind category, FrontierRole role)
    {
        Stop();
        var selected = Select(category, role);
        if (voice && mechanism == selected) return;
        if (!voice)
        {
            voice = host.AddComponent<AudioSource>();
            voice.playOnAwake = false;
            voice.spatialBlend = 0;
            voice.volume = .35f;
        }
        mechanism = selected;
        for (int i = 0; i < clips.Length; i++)
        {
            if (clips[i]) Object.Destroy(clips[i]);
            var wave = Render(mechanism, i);
            var clip = AudioClip.Create("Reload | " + mechanism + " " + i, wave.Length, 1, Rate, false);
            clip.SetData(wave, 0);
            clips[i] = clip;
        }
    }

    // Consume missed contacts silently after a frame hitch. Only the latest can sound.
    int Advance(float phase)
    {
        int cue = -1;
        while (next < Contacts.Length && phase >= Contacts[next]) cue = next++;
        return cue;
    }

    internal void Tick(float phase)
    {
        if (phase < 0 || !voice) { Stop(); return; }
        if (Time.timeScale <= 0)
        {
            if (voice.isPlaying) voice.Stop();
            return;
        }
        int cue = Advance(phase);
        if (LocalGameSettings.EffectsMuted)
        {
            if (voice.isPlaying) voice.Stop();
            return;
        }
        if (cue >= 0 && phase < 1f) voice.PlayOneShot(clips[cue]);
    }

    internal void Stop()
    {
        if (next > 0 && voice) voice.Stop();
        next = 0;
    }

    internal void Dispose()
    {
        Stop();
        if (voice) Object.Destroy(voice);
        foreach (var clip in clips) if (clip) Object.Destroy(clip);
    }

    static float[] Render(Mechanism kind, int cue)
    {
        // A damped steel impact, a short friction layer, then a smaller moving part.
        float pitch = kind switch {
            Mechanism.Compact => 1.52f, Mechanism.Bolt => .84f, Mechanism.Rotary => .69f,
            Mechanism.Belt => .56f, Mechanism.Cell => 1.18f, _ => 1f
        };
        bool heavy = kind == Mechanism.Rotary || kind == Mechanism.Belt;
        bool slide = cue == 1 || cue == 3;
        float hz = pitch * (cue switch { 0 => 640f, 1 => 375f, 2 => 265f, _ => 470f });
        float length = slide ? .15f : .115f;
        var wave = new float[Mathf.RoundToInt(length * Rate)];
        var grain = new System.Random(271 + (int)kind * 10 + cue);

        void Strike(float delay, float frequency, float gain)
        {
            int offset = Mathf.RoundToInt(delay * Rate);
            for (int i = offset; i < wave.Length; i++)
            {
                float t = (i - offset) / (float)Rate;
                float angle = t * (2 * Mathf.PI * frequency);
                float body = Mathf.Sin(angle) + .43f * Mathf.Sin(2.71f * angle);
                float edge = (float)grain.NextDouble() * 2 - 1;
                wave[i] += gain * (body * Mathf.Exp(-62 * t) + edge * Mathf.Exp(-219 * t));
            }
        }

        Strike(0, hz, cue == 2 ? .54f : .34f);
        Strike(slide ? .079f / Mathf.Sqrt(pitch) : .019f / pitch, hz * 1.46f, slide ? .45f : .23f);
        if (kind == Mechanism.Bolt && slide) Strike(.114f, hz * 3.2f, .18f);
        if (heavy)
        {
            // A belt rattles unevenly, the rotary feed has a regular ratchet.
            int teeth = kind == Mechanism.Belt ? 5 : 3;
            for (int n = 1; n <= teeth; n++)
                Strike(.016f * n + (teeth == 5 && n % 2 == 0 ? .006f : 0), hz * (2 + n * .31f), .19f);
        }
        float low = 0;
        for (int i = 0; i < wave.Length; i++)
        {
            float t = i / (float)Rate;
            float u = t / length;
            float noise = (float)grain.NextDouble() * 2 - 1;
            low += .24f * (noise - low);
            float envelope = Mathf.Sin(Mathf.PI * u);
            if (slide) wave[i] += envelope * (heavy ? .18f * low : .078f * (noise - low));
            if (kind == Mechanism.Cell)
            {
                // Power falls as the cell is removed, rises as the new cell seats.
                float start = cue < 2 ? 1100f : 460f;
                float sweep = cue < 2 ? -350f : 320f;
                wave[i] += .22f * envelope * Mathf.Sin(2 * Mathf.PI * t * (start + sweep * u));
            }
            float fade = Mathf.Clamp01((length - t) * 125f);
            wave[i] = fade * wave[i] / (1 + Mathf.Abs(wave[i]));
        }
        return wave;
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        var clock = new ReloadAudio();
        if (clock.Advance(.19f) != -1 || clock.Advance(.20f) != 0 || clock.Advance(.20f) != -1 ||
            clock.Advance(.67f) != 1 || clock.Advance(.9f) != 3 || clock.Advance(1) != -1)
            throw new System.InvalidOperationException("Reload contact timing");
        clock.Stop();
        if (clock.Advance(.2f) != 0) throw new System.InvalidOperationException("Reload interruption");

        var profiles = new System.Collections.Generic.HashSet<Mechanism>();
        foreach (FrontierRole role in System.Enum.GetValues(typeof(FrontierRole)))
            foreach (GearKind kind in System.Enum.GetValues(typeof(GearKind)))
                if (GearLibrary.CanWield(role, kind) && !profiles.Add(Select(kind, role)))
                    throw new System.InvalidOperationException("Duplicate reload sound: " + role + " " + kind);
        foreach (var profile in profiles)
            for (int i = 0; i < Contacts.Length; i++)
            {
                var wave = Render(profile, i);
                float energy = 0;
                foreach (float sample in wave)
                {
                    if (!(Mathf.Abs(sample) <= 1)) throw new System.InvalidOperationException("Invalid reload PCM");
                    energy += sample * sample;
                }
                if (energy < 1 || Mathf.Abs(wave[wave.Length - 1]) > .01f)
                    throw new System.InvalidOperationException("Reload envelope: " + profile + " " + i);
            }
    }
#endif
}
}
