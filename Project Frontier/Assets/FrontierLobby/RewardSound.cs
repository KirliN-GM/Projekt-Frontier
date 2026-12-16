using UnityEngine;

public static class RewardSound
{
    static AudioClip clip;
    // A spring latch, pneumatic lift and a pair of resonant metal chimes.
    public static void Play(GameObject owner)
    {
        if(LocalGameSettings.EffectsMuted) return;
        if(!clip)
        {
            const int rate=44100;
            var samples=new float[rate*3/2];
            var rng=new System.Random(271);
            float filtered=0;
            for(int i=0;i<samples.Length;i++)
            {
                float t=i/(float)rate;
                float noise=(float)rng.NextDouble()*2-1;
                filtered+=.19f*(noise-filtered);
                float tone(float start,float hz,float decay)
                {
                    float d=t-start;
                    return d<0?0:Mathf.Sin(6.283185f*hz*d)*Mathf.Exp(-d*decay)*Mathf.Min(d*400,1);
                }
                float click(float start)=>t<start?0:Mathf.Exp(-55*(t-start));
                float hiss=Mathf.Clamp01((t-.21f)*18)*Mathf.Clamp01((.69f-t)*4);
                samples[i]=.38f*noise*(click(.035f)+click(.13f)+click(.67f))
                    +.32f*tone(.04f,173,29)+.23f*tone(.13f,382,32)+.44f*filtered*hiss
                    +.35f*tone(.67f,87,15)+.15f*tone(.69f,784,6)+.11f*tone(.79f,1174,8)
                    +.047f*tone(.8f,2352,11);
            }
            clip=AudioClip.Create("Frontier latch",samples.Length,1,rate,false);
            clip.SetData(samples,0);
        }
        var audio=owner.AddComponent<AudioSource>();
        audio.playOnAwake=false;
        audio.spatialBlend=0;
        audio.clip=clip;
        audio.Play();
    }
}