namespace Frontier.Campaign
{
using UnityEngine;

// Two tiny seamless PCM loops. The changing rotor and vent tone crossfade
// without spawning a new audio voice for every pulse of the stream.
internal sealed class CycloneTone
{
    readonly AudioSource normal, boost;
    readonly AudioClip idleClip, burstClip;
    float volume, mix;

    internal CycloneTone(GameObject parent,bool kinetic)
    {
        AudioSource Mount(AudioClip clip)
        {
            var voice=parent.AddComponent<AudioSource>();
            voice.playOnAwake=false;
            voice.spatialBlend=0;
            voice.loop=true;
            voice.volume=0;
            voice.clip=clip;
            return voice;
        }
        idleClip=Synth(false,kinetic);
        burstClip=Synth(true,kinetic);
        normal=Mount(idleClip);
        boost=Mount(burstClip);
    }

    static AudioClip Synth(bool hot,bool kinetic)
    {
        const int hz=24000, samples=hz*2/5;
        float[] wave=new float[samples];
        float rate=hot?75:25;
        float drive=hot?135:97.5f;
        const float turn=2*Mathf.PI;
        uint seed=857;
        float previous=0;
        for(int i=0;i<samples;i++)
        {
            float t=i/(float)hz;
            float beat=Mathf.Repeat(t*rate,1);
            seed=unchecked(seed*1664525u+1013904223u);
            float grain=(int)(seed>>16)/32768f-1;
            if(kinetic)
            {
                // Short muzzle crack, low report and a mechanical rotor under the volleys.
                float tail=(1-Mathf.Exp(-120f*beat))*Mathf.Exp(-4*beat)*(1-beat);
                float bass=Mathf.Sin(turn*((hot?1.8f:4.7f)*beat+.47f*(1-Mathf.Exp(-12f*beat))));
                float rotor=Mathf.Sin(turn*drive*t)+.47f*Mathf.Sin(turn*2*drive*t);
                wave[i]=Mathf.Clamp(.1f*rotor+tail*(.63f*bass+.7f*grain+.14f*(grain-previous)),-.96f,.96f);
                previous=grain;
                continue;
            }
            // Shift the pitch downward very quickly, as an energy discharge.
            float swing=1-Mathf.Exp(-6*beat);
            float gate=(1-Mathf.Exp(-68*beat))*Mathf.Exp(-3.1f*beat)*(1-beat*beat);
            float phase=turn*((hot?6.6f:13)*beat+(hot?3.4f:7.7f)*swing);
            float body=Mathf.Sin(turn*drive*t)+.64f*Mathf.Sin(turn*drive*2*t+.67f*Mathf.Sin(turn*25*t));
            float overtone=.17f*Mathf.Sin(turn*drive*4.0f*t+.5f*Mathf.Sin(turn*7.5f*t));
            float edge=Mathf.Sin(phase)+.52f*Mathf.Sin(phase*1.52f)+.21f*(grain-previous);
            // Reserve headroom for coincident grain and oscillator peaks
            // before Unity converts the PCM samples into the native clip.
            wave[i]=.8f*(.21f*body+.39f*overtone+gate*(.51f*edge+.20f*body));
            previous=grain;
        }
        var result=AudioClip.Create(hot?"Cyklon | redline":"Cyklon | spin",samples,1,hz,false);
        result.SetData(wave,0);
        return result;
    }

    internal void Mix(bool active,bool hot)
    {
        if(!active && volume<=0) return;
        if(volume<=0)
        {
            mix=hot?1:0;
            normal.Play();
            boost.Play();
        }
        volume=Mathf.MoveTowards(volume,active?1:0,Time.deltaTime*(active?68:7));
        mix=Mathf.MoveTowards(mix,hot?1:0,Time.deltaTime*14);
        if(volume<=0) { Stop(); return; }
        normal.volume=volume*(1-mix)*.45f;
        boost.volume=volume*mix*.4875f;
        normal.pitch=boost.pitch=.78f+.22f*volume;
    }

    internal void Stop()
    {
        if(!normal || !boost || (volume==0 && !normal.isPlaying && !boost.isPlaying)) return;
        volume=normal.volume=boost.volume=0;
        normal.Stop();
        boost.Stop();
    }

    internal void Dispose()
    {
        if(normal) Object.Destroy(normal);
        if(boost) Object.Destroy(boost);
        if(idleClip) Object.Destroy(idleClip);
        if(burstClip) Object.Destroy(burstClip);
    }
}
}
