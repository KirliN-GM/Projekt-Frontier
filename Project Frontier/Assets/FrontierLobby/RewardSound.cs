using UnityEngine;

public static class RewardSound
{
    static AudioClip clip;

    public static float Play(GameObject owner)
    {
        if(!clip) clip=Resources.Load<AudioClip>("FrontierRewards/open_box");
        if(!clip)
        {
            Debug.LogWarning("Missing FrontierRewards/open_box audio clip.",owner);
            return 0f;
        }
        if(!LocalGameSettings.EffectsMuted)
        {
            var source=owner.AddComponent<AudioSource>();
            source.playOnAwake=false;
            source.spatialBlend=0f;
            source.ignoreListenerPause=true;
            source.clip=clip;
            source.Play();
        }
        return clip.length;
    }
}
