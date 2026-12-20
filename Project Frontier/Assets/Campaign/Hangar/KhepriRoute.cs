namespace Frontier.Campaign
{
using UnityEngine;

// The two quarry shelves share an elevation profile across the entire width.
// All bends, terraces and run-outs are specified in local metres. Integer
// breakpoints coincide with sand rows, collider edges and the steel runners.
public static class KhepriRoute
{
    internal const int WestStart=63, WestEnd=81, EastStart=184, EastEnd=202;
    internal const float WestX=5.1f, EastX=0f;
    internal const float WestHalf=3.15f, EastHalf=3.85f;

    public static float Height(Vector3 worldPoint) => Floor(worldPoint.z-DuneWorld.Origin);

    public static bool Slide(Vector3 worldPoint)
    {
        float z=worldPoint.z-DuneWorld.Origin;
        return InChute(worldPoint.x,z);
    }

    internal static bool InChute(float x,float z,float padding=0)
    {
        return z>=WestStart-padding && z<WestEnd+padding && Mathf.Abs(x-WestX)<=WestHalf+padding ||
               z>=EastStart-padding && z<EastEnd+padding && Mathf.Abs(x-EastX)<=EastHalf+padding;
    }

    internal static float Floor(float z)
    {
        if(z<=17 || z>=EastEnd) return 0;
        if(z<22) return (z-17)*.32f;
        if(z<30) return 1.6f;
        if(z<34) return 1.6f+(z-30)*.325f;
        if(z<39) return 2.9f;
        if(z<45) return 2.9f+(z-39)*.375f;
        if(z<=WestStart) return 5.15f;
        if(z<WestEnd) return Descent(z-WestStart,5.15f);
        if(z<=116) return 0;
        if(z<121) return (z-116)*.46f;
        if(z<135) return 2.3f;
        if(z<142) return 2.3f+(z-135)*(3f/7f);
        if(z<153) return 5.3f;
        if(z<159) return 5.3f+(z-153)*(1.9f/6f);
        if(z<=EastStart) return 7.2f;
        return Descent(z-EastStart,7.2f);
    }

    static float Descent(float distance,float height)
    {
        // A two-metre easing lip at each end of the eighteen-metre run.
        float t=distance<2 ? distance*.5f : distance<16 ? distance-1 : 16-(18-distance)*.5f;
        return height*(1-t/16f);
    }

    // Distance along the pass, including the lateral and vertical changes.
    static readonly float[] remaining=Distances();
    static float[] Distances()
    {
        var path=new float[208];
        for(int i=206;i>=0;i--)
        {
            float dx=DuneWorld.Center(i+1)-DuneWorld.Center(i);
            float dy=Floor(i+1)-Floor(i);
            path[i]=path[i+1]+Mathf.Sqrt(dx*dx+dy*dy+1);
        }
        return path;
    }
    internal static int ToArena(float z)
    {
        if(z>=207) return 0;
        if(z<=0) return Mathf.CeilToInt(remaining[0]-z);
        int i=Mathf.FloorToInt(z);
        return Mathf.CeilToInt(Mathf.Lerp(remaining[i],remaining[i+1],z-i));
    }
}
}
