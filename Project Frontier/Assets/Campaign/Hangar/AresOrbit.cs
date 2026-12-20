namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// All panning and scaling take place on the local horizontal apron. Rays from
// the two fingers are projected before and after each gesture so a stop, a
// building or any arbitrary spot remains directly beneath the pinch centre.
internal sealed class AresOrbit
{
    internal const float MinSize=2.8f,MaxSize=43f;
    internal static readonly Vector2 Middle=new(.5f,.5f);
    internal float Size=24.6f,Heading=45,Elevation=39;
    internal Vector3 Centre=Vector3.zero;
    internal bool Rotate;

    internal void Reset()
    {
        Size=24.6f;Heading=45;Elevation=39;
        Centre=Vector3.zero;Rotate=false;
    }

    Vector3 Offset(Vector2 uv,float aspect)
    {
        Vector3 flat=new((2*uv.x-1)*Size*aspect,0,(2*uv.y-1)*Size/Sin(Elevation*Deg2Rad));
        return Quaternion.Euler(0,Heading,0)*flat;
    }
    internal Vector3 Ground(Vector2 uv,float aspect)=>Centre+Offset(uv,aspect);
    internal void Motion(Vector2 before,Vector2 after,float ratio,float aspect)
    {
        if(!(ratio>0) || !float.IsFinite(ratio))return;
        Vector3 location=Ground(before,aspect);
        Size=Clamp(Size*ratio,MinSize,MaxSize);
        Centre=Vector3.ClampMagnitude(location-Offset(after,aspect),42);
    }

    internal void Aim(Vector2 change)
    {
        Heading=Repeat(Heading-change.x*210,360);
        Elevation=Clamp(Elevation-change.y*62,32,70);
    }
    internal void Place(Vector3 point,float size,float yaw,float tilt)
    {
        point.y=0;
        Centre=Vector3.ClampMagnitude(point,42);
        Size=Clamp(size,MinSize,MaxSize);
        Heading=yaw;
        Elevation=Clamp(tilt,32,70);
    }
    internal void Focus(Facility f)
    {
        // A little space on the upper side of the plot accommodates its roof.
        float distance=f==Facility.Command?2.45f:1.55f;
        Place(ColonyModel.Plot(f)+ColonyMesh.Arc(Heading,distance),Min(9,Size),Heading,Elevation);
    }

#if UNITY_EDITOR
    internal static void Verify()
    {
        var o=new AresOrbit();
        static void Check(bool success)
        {
            if(!success)throw new System.InvalidOperationException("Frontier / Camera / anchor drift or boundary");
        }
        foreach(float yaw in new[]{0f,45,177,315})
        foreach(float elevation in new[]{32f,39,70})
        foreach(float aspect in new[]{1.6f,2.0f,2.08f})
        {
            o.Place(Vector3.zero,22,yaw,elevation);
            Vector2 a=new(.27f,.67f),b=new(.34f,.78f);
            var position=o.Ground(a,aspect);
            o.Motion(a,a,.63f,aspect);
            Check(Vector3.Distance(position,o.Ground(a,aspect))<.001f);
            o.Motion(a,b,.47f,aspect);
            Check(Vector3.Distance(position,o.Ground(b,aspect))<.001f);
            o.Motion(b,a,1f/(.63f*.47f),aspect);
            Check(o.Centre.magnitude<.001f && Abs(o.Size-22)<.001f);
            o.Motion(a,a,100,aspect);
            Check(o.Size==MaxSize && o.Centre.magnitude<42.01f);
            o.Motion(b,a,.001f,aspect);
            Check(o.Size==MinSize && o.Centre.magnitude<42.01f);
        }
        Debug.Log("Frontier / Camera / OK / 36 views, wheel, pinch, pan and limits");
    }
#endif
}
}
