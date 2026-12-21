namespace Frontier.Campaign
{
using UnityEngine;

// Terrain contact stays entirely on the visible skeleton. The controller and
// camera retain the centre sample from FrontierMotion, including on Helios.
public sealed partial class ScoutMotion
{
    const float ProbeAbove=.39f, StepLimit=.34f;
    const float Heel=-.084f, Toe=.20f;
    readonly Vector3[] anchor=new Vector3[2];
    readonly Vector3[] normalAtFoot=new Vector3[2];
    readonly float[] floorAtFoot=new float[2];
    int footingMask;
    float loadShift;

    void ResetFooting()
    {
        loadShift=0;
        for(int i=0;i<2;i++)
        {
            planted[i]=false;
            floorAtFoot[i]=0;
            normalAtFoot[i]=Vector3.up;
        }
    }

    readonly struct Contact
    {
        public readonly Vector3 normal;
        public readonly float rise;
        public bool Valid=>normal.y>=.76f && Mathf.Abs(rise)<=StepLimit;
        public Contact(Vector3 normal,float height) { this.normal=normal; rise=height; }
    }

    static Contact Probe(Vector3 sole,int mask)
    {
        // Vertical window follows the current deck. A high bridge cannot
        // attract feet underneath it, and an overhanging toe cannot reach down.
        if(Physics.Raycast(sole+Vector3.up*ProbeAbove,Vector3.down,out var hit,
            ProbeAbove+StepLimit,mask,QueryTriggerInteraction.Ignore))
            return new Contact(hit.normal,hit.point.y-sole.y);
        return default;
    }

    static float Gradient(Vector3 n,Vector3 direction)=>-Vector3.Dot(n,direction)/n.y;

    static Contact PlaneAtAnkle(Contact heel,Contact toe,Vector3 heading)
    {
        if(!heel.Valid && !toe.Valid)return new Contact(Vector3.up,0);
        float back=heel.Valid ? heel.rise-Heel*Gradient(heel.normal,heading) : 0;
        float front=toe.Valid ? toe.rise-Toe*Gradient(toe.normal,heading) : 0;
        if(!toe.Valid)return new Contact(heel.normal,back);
        if(!heel.Valid)return new Contact(toe.normal,front);
        // Do not turn a step or a crate edge into a steep imaginary slope.
        if(Mathf.Abs(front-back)>.095f)
            return front>back ? new Contact(toe.normal,front) : new Contact(heel.normal,back);
        Vector3 lateral=Vector3.Cross(Vector3.up,heading);
        float grad=(toe.rise-heel.rise)/(Toe-Heel);
        float bank=.5f*(Gradient(heel.normal,lateral)+Gradient(toe.normal,lateral));
        var n=(Vector3.up-grad*heading-bank*lateral).normalized;
        return new Contact(n, Mathf.Lerp(heel.rise,toe.rise,-Heel/(Toe-Heel)));
    }

    static Vector3 Hold(Vector3 target,Vector3 fixedPoint,float side,float amount)
    {
        Vector3 diff=fixedPoint-target;
        diff.y=0;
        var point=target+Vector3.ClampMagnitude(diff,.13f)*amount;
        point.x=side*Mathf.Max(.093f,side*point.x);
        return point;
    }

    FootPose FitBoot(int i,Vector3 ankle,float pitch,float yaw,float lift,
        float t,float contact,float walk,bool onFoot,float dt)
    {
        Quaternion heading=Quaternion.Euler(0,yaw,0);
        Vector3 along=heading*Vector3.forward;
        bool hold=onFoot && walk>.02f && t<contact && lift<.045f;
        if(hold)
        {
            // The heel-to-toe rocker moves the ankle over a fixed sole, even
            // while strafing or rotating. Release progressively before takeoff.
            Vector3 offset=along*Rock(pitch);
            if(!planted[i])anchor[i]=transform.TransformPoint(ankle-offset);
            else
            {
                float release=Mathf.SmoothStep(0,1,Mathf.InverseLerp(contact-.07f,contact,t));
                ankle=Hold(ankle,transform.InverseTransformPoint(anchor[i])+offset,
                    i==0?-1:1,walk*(1-release));
            }
        }
        planted[i]=hold;

        Vector3 slope=Vector3.up;
        float rise=0;
        if(onFoot)
        {
            if(footingMask==0)footingMask=LayerMask.GetMask("Ground","ArenaObstacle");
            Vector3 world=transform.TransformPoint(ankle)-Vector3.up*movement.groundHeight;
            Vector3 direction=transform.TransformDirection(along);
            var contactPlane=PlaneAtAnkle(Probe(world+direction*Heel,footingMask),
                Probe(world+direction*Toe,footingMask),direction);
            if(contactPlane.Valid)
            {
                rise=contactPlane.rise;
                slope=contactPlane.normal;
            }
            // Lift immediately at a crest. Ease the descent on triangle seams.
            rise=Mathf.Max(rise,floorAtFoot[i]-dt*4.5f);
            if(normalAtFoot[i].y>.5f)
                slope=Vector3.Lerp(normalAtFoot[i],slope,1-Mathf.Exp(-35f*dt)).normalized;
        }
        normalAtFoot[i]=slope;
        floorAtFoot[i]=rise;
        float fit=1-Mathf.SmoothStep(0,1,Mathf.InverseLerp(.025f,.17f,lift));
        Vector3 up=Vector3.Lerp(Vector3.up,transform.InverseTransformDirection(slope),fit).normalized;
        float sole=ScoutStride.Sole(pitch);
        if(heavySelected)
        {
            // The Titan has a wider, flat rubber sole than the scout.
            float rad=pitch*Mathf.Deg2Rad;
            sole=Mathf.Max(sole,.161f*Mathf.Cos(rad)+(pitch>0?.2455f:-.1175f)*Mathf.Sin(rad));
        }
        ankle.y=rise+Mathf.Max(.161f+lift,sole/up.y)-movement.groundHeight;
        return new FootPose {point=ankle,rotation=Quaternion.FromToRotation(Vector3.up,up)*
            heading*Quaternion.AngleAxis(pitch,Vector3.right)};
    }

#if UNITY_EDITOR
    internal static void VerifyFooting()
    {
        static void Check(bool value,string name)
        {
            if(!value)throw new System.InvalidOperationException("Frontier / Foot IK / "+name);
        }
        var normal=new Vector3(-.2f,1,-.5f).normalized;
        for(int step=0;step<8;step++)
        {
            var f=Quaternion.Euler(0,step*45,0)*Vector3.forward;
            var incl=Gradient(normal,f);
            var a=PlaneAtAnkle(new Contact(normal,.04f+Heel*incl),
                new Contact(normal,.04f+Toe*incl),f);
            Check((a.normal-normal).sqrMagnitude<.00001f && Mathf.Abs(a.rise-.04f)<.0001f,"slope");
        }
        var edge=PlaneAtAnkle(new Contact(Vector3.up,.025f),new Contact(Vector3.up,-4.5f),Vector3.forward);
        Check(edge.rise==.025f && edge.normal==Vector3.up,"bridge edge");
        var under=PlaneAtAnkle(new Contact(Vector3.up,4.5f),default,Vector3.forward);
        Check(under.rise==0 && under.normal==Vector3.up,"lower deck");
        var stepUp=PlaneAtAnkle(new Contact(Vector3.up,0),new Contact(Vector3.up,.16f),Vector3.forward);
        Check(stepUp.rise==.16f && stepUp.normal==Vector3.up,"step");
        Vector3 target=new Vector3(.16f,0,.03f),fixedPoint=new Vector3(.12f,0,-.04f);
        Check((Hold(target,fixedPoint,1,1)-fixedPoint).sqrMagnitude<.00001f,"stance");
        Check(Hold(target,-target,1,1).x>=.093f && Hold(target,fixedPoint,1,0)==target,"release");
        Debug.Log("Frontier / Foot IK / OK / 8 slope directions, edge, underpass, step, lock and release");
    }
#endif
}
}
