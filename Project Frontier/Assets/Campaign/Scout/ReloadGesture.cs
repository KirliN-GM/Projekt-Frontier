namespace Frontier.Campaign
{
using UnityEngine;

// A visual cycle only. Shot timing and the sustained-fire bonuses remain in WeaponShooting.
internal struct ReloadGesture
{
    int capacity, spent;
    float seconds, last, start, progress;
    bool running;
    internal bool Laser { get; private set; }
    internal float Phase => running ? progress : -1f;

    internal void Configure(int rounds, float duration, bool laser)
    {
        Reset();
        capacity = Mathf.Max(1, rounds);
        seconds = Mathf.Clamp(duration, .85f, 4.5f);
        Laser = laser;
    }

    internal void Reset()
    {
        spent = 0;
        running = false;
    }

    internal void Fired(float now, int count)
    {
        running = false;
        last = now;
        spent = Mathf.Min(Mathf.Max(1,capacity), spent + Mathf.Max(1,count));
    }

    internal void Tick(float now, bool available, bool preview)
    {
        if (!available) { Reset(); return; }
        if (!running)
        {
            // After a single shot leave more time to re-acquire the target.
            float delay = Mathf.Lerp(1.25f, .65f, (float)spent / Mathf.Max(1,capacity));
            if (!preview && (spent == 0 || now - last < delay)) return;
            running = true;
            start = now;
            progress = 0;
        }
        else if (progress >= 1f) Reset();
        else progress = Mathf.Clamp01((now - start) / (seconds > 0 ? seconds : 1.8f));
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        var cycle = new ReloadGesture();
        cycle.Configure(6,2,true);
        void Check(float at, float phase, bool active = true, bool preview = false)
        {
            cycle.Tick(at, active, preview);
            if (!cycle.Laser || Mathf.Abs(cycle.Phase-phase) > .0001f)
                throw new System.InvalidOperationException("Reload at " + at + " s, phase " + cycle.Phase);
        }
        Check(0,-1);
        cycle.Fired(.1f, 6);
        Check(.3f,-1);
        Check(.9f,0);
        Check(1.9f,.5f);
        Check(1.9f,.5f);
        cycle.Fired(1.9f,1);
        Check(2,-1);
        Check(3,0);
        Check(5,1);
        Check(5.1f,-1);
        Check(9,-1);
        Check(10,0,true,true);
        Check(10.3f,-1,false);
        Check(15,-1);
        cycle.Configure(30, 2, false);
        if (cycle.Laser || cycle.Phase >= 0) throw new System.InvalidOperationException("Weapon change");
    }
#endif
}
}