namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// The ground route and the raised patrol share XZ coordinates. Never snap
// a unit below a bridge up to the top by testing only its horizontal position.
[DisallowMultipleComponent]
public sealed class GantryGuard : MonoBehaviour
{
    internal const float Rise=4.5f, Half=2.7f, Low=7, High=16;
    float origin;
    void Awake()
    {
        origin=DuneWorld.Origin+50*Floor((transform.position.z-DuneWorld.Origin)/50);
    }

    internal Vector3 Clamp(Vector3 p)=>new Vector3(Mathf.Clamp(p.x,-2.14f,2.14f),
        1+Rise,Mathf.Clamp(p.z,origin+High+1,origin+49-High));

    internal static float Surface(Vector3 p)
    {
        float z=p.z-DuneWorld.Origin;
        if(z<0 || z>=ColonyPath.Final || Abs(p.x)>Half || (z>=350 && z<400))return 0;
        float t=z%50;
        float y=Rise*InverseLerp(Low,High,Min(t,50-t));
        return p.y>=y+.36f ? y : 0;
    }
}
}