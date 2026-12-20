namespace Frontier.Campaign
{
using UnityEngine;

[RequireComponent(typeof(AudioSource))]
public sealed class LocalAudioChannel : MonoBehaviour
{
    private enum Channel { Effects, Music }

    [SerializeField] private Channel channel;
    private AudioSource source;

    private void Awake()
    {
        source = GetComponent<AudioSource>();
    }

    private void OnEnable() => ApplyMute();

    private void Update() => ApplyMute();

    private void ApplyMute()
    {
        bool muted = channel == Channel.Music ? LocalGameSettings.MusicMuted : LocalGameSettings.EffectsMuted;
        if (source.mute != muted)
            source.mute = muted;
    }
}
}
