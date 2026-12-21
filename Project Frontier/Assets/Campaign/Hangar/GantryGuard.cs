namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// The ground route and the raised patrol share XZ coordinates. Never snap
// a unit below a bridge up to the top by testing only its horizontal position.
[DisallowMultipleComponent]
public sealed class GantryGuard : MonoBehaviour
{
    internal const float GalleryDepth=2.2f, GalleryEnd=11f;
    internal const float Rise=4.5f, Half=2.7f, Low=7, High=16;
    internal static bool HasDecks(int map) => map is 12 or 13 or 14 or 15 or 16;
    internal static bool HasBridge(int map,int sector) => map switch
    {
        12 => sector is >=1 and <=11 and not 8,
        13 => sector is 3 or 6 or 9,
        16 => sector is 2 or 4 or 6 or 9 or 11,
        15 => sector is 2 or 5 or 7 or 10,
        14 => sector is 2 or 4 or 7 or 9 or 11,
        _ => false
    };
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
        if(z<0 || z>=ColonyPath.Final || !HasBridge(MissionTravel.Map,1+FloorToInt(z/50)))return 0;
        float t=z%50;
        if(Abs(p.x)>Half)
            return MissionTravel.Map==16 && Abs(t-25)<=GalleryDepth && Abs(p.x)<=GalleryEnd && p.y>=Rise+.36f ? Rise : 0;
        float y=Rise*InverseLerp(Low,High,Min(t,50-t));
        return p.y>=y+.36f ? y : 0;
    }
}
}