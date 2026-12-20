namespace Frontier.Campaign
{
using UnityEngine;

// The ship branch heads east. Its reactor gallery rises between the two
// banks of work consoles, leaving the gate and respawn thresholds level.
public static class EarlyRoute
{
    internal const float Rise=1.8f;
    public static float Height(Vector3 p)
    {
        if(p.z>500)return MissionTravel.Map==2?KhepriRoute.Height(p):0f;
        return Rise*Mathf.Clamp01((11-Mathf.Abs(p.x-140))/5);
    }
    public static bool Slide(Vector3 p)=>KhepriRoute.Slide(p);

    internal static void Fit(Transform hall,int room)
    {
        void Island(int kind,float depth,float across,float span)
        {
            float y=Height(hall.TransformPoint(new Vector3(across,0,depth)));
            var block=new GameObject("Service island"){layer=LayerMask.NameToLayer("ArenaObstacle")};
            block.transform.SetParent(hall,false);
            var col=block.AddComponent<BoxCollider>();
            col.center=new Vector3(across,(3+y)*.5f,depth);
            col.size=new Vector3(12*span,3+y,3);
            ColonyMachinery.Build(hall,1,kind,new Vector3(across,y,depth),0,span);
        }
        switch(room){
            case 2:
                Island(2,-4.65f,1.98f,.79f);
                Island(1,7.36f,-2.62f,.72f);
                break;
            case 3:
                Island(3,-6.45f,-2.12f,.9f);
                Island(4,6.65f,2.1f,.88f);
                break;
            case 4:
                Island(1,0,0,.91f);
                var deck=new GameObject("Reactor gallery"){layer=LayerMask.NameToLayer("Ground")};
                deck.transform.SetParent(hall,false);
                var top=deck.AddComponent<BoxCollider>();
                top.size=new Vector3(28,.14f,12);top.center=new Vector3(0,Rise-.07f,0);
                for(int s=-1;s<=1;s+=2){
                    var slope=new GameObject("Reactor stair slope"){layer=deck.layer};
                    slope.transform.SetParent(hall,false);
                    slope.transform.localPosition=new Vector3(0,Rise*.5f-.07f,s*8.5f);
                    slope.transform.localRotation=Quaternion.Euler(s*Mathf.Atan2(Rise,5)*Mathf.Rad2Deg,0,0);
                    slope.AddComponent<BoxCollider>().size=new Vector3(28,.13f,Mathf.Sqrt(25+Rise*Rise));
                }
                break;
        }
    }
}
}
