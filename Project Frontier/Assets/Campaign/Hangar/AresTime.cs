namespace Frontier.Campaign
{
using UnityEngine;

// A common time origin keeps the port operating across model and UI rebuilds,
// even with campaign time paused. Editor capture can sample specific frames.
internal static class AresTime
{
#if UNITY_EDITOR
    internal static float? FilmFrame;
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Clear()=>FilmFrame=null;
#endif
    internal static float Now
    {
        get
        {
#if UNITY_EDITOR
            if(FilmFrame.HasValue)return FilmFrame.Value;
#endif
            return Time.unscaledTime;
        }
    }
}
}
