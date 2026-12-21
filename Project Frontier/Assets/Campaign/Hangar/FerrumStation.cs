namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// Ferrum: west intake loop, diagonal transfer tracks, eastern freight line
// and north loading apron. Distances are local to the same 50 m grid as Nexus.
public sealed partial class ColonyWorks
{
    static readonly Color32
        MillBlack=new(29,34,37,255), MillFrame=new(70,78,79,255),
        MillRim=new(139,145,138,255), MillYellow=new(224,154,32,255),
        MillLamp=new(242,146,52,36), MillWhite=new(157,201,187,36);

    // Low to high z, west then east. -1 leaves a full freight bay open.
    static readonly int[,] Lineup={
        { 0,-1, 2, 7}, { 3, 5,-1, 1}, { 2, 4, 2,-1}, { 7, 3,-1, 3},
        { 4, 1, 4, 5}, { 0,-1, 3, 0}, { 3, 7, 1, 7}, {-1,-1,-1,-1},
        { 6, 4, 6, 0}, { 2,-1, 4, 2}, { 1, 7, 5, 1}
    };

    // Vertex alpha 180..206 selects the rolled-steel finish in HeliosAlloy.
    void FerrumFloor(int sector,float from,float to)
    {
        float z=(sector-1)*50;
        Quad(P(0,0,(from+to)*.5f),P(0,0,(to-from)*.5f),P(26,0,0),new Color32(78,88,91,180));
        var yellow=new Color32(230,157,24,186);
        var ash=new Color32(94,103,103,186);
        void Lane(float x,float a,float endX,float b,float w,bool paint=true)
        {
            Vector3 start=P(x,.013f,z+a),end=P(endX,.013f,z+b);
            Vector3 track=end-start,dir=track.normalized,across=Vector3.Cross(Vector3.up,dir);
            Vector3 mid=(start+end)*.5f;
            // Keep overlapping stretches of paint depth-separated.
            mid.y+=Abs(dir.x)*.006f;
            Quad(mid,track*.5f,across*(w*.5f),paint?yellow:ash);
            for(int sign=-1;sign<=1;sign+=2)
            {
                var rail=mid+across*(sign*(w*.5f-.13f))+Vector3.up*.016f;
                Quad(rail,track*.499f,across*.113f,MillBlack);
                Quad(rail+Vector3.up*.005f,track*.497f,across*.038f,MillRim);
                for(float t=2.15f;t<track.magnitude-1;t+=5.5f)
                {
                    var tab=rail+dir*(t-.5f*track.magnitude)-across*(sign*.22f);
                    Quad(tab,dir*.41f,across*.11f,MillFrame);
                    Quad(tab+Vector3.up*.005f,dir*.26f,across*.043f,sign<0?MillWhite:MillLamp);
                }
            }
        }
        void Stripe(float x,float at,int count)
        {
            Quad(P(x,.039f,z+at),P(0,0,.37f),P(count*.32f+.12f,0,0),MillBlack);
            for(int k=0;k<count;k++)
                Quad(P(x+(k-(count-1)*.5f)*.64f,.045f,z+at),P(.18f,0,.31f),P(.15f,0,0),MillYellow);
        }

        if(sector==1)
        {
            Lane(-4,-18,-4,50,5.4f);
            Lane(-15.9f,7,-15.9f,26,4.7f);
            Lane(-18,6,-1.3f,6,5.1f);
            Lane(-18,25,-1.3f,25,6);
            Stripe(-4,1,7);
            Lane(8,3,8,47,3.8f,false);
        }
        else if(sector==12)
        {
            Lane(10,0,10,60,6.8f);
            Lane(-19,58,13.4f,58,7.6f);
            Stripe(10,7,9);Stripe(-14,58,11);
        }
        else if(sector==8)
        {
            Lane(-10,6,10,6,3.5f,false);
            Lane(-10,44,10,44,3.5f,false);
            Stripe(0,21,15);Stripe(0,29,15);
        }
        else
        {
            int side=sector<5?-1:1;
            if(sector is 4 or 5 or 7)
            {
                float a=sector==5?-9:9;
                Lane(a,0,a,19,4.3f,false);
                Lane(-a,31,-a,50,4.3f,false);
                Lane(a,18,-a,32,4.7f);
                Stripe(0,25,5);
            }
            else
            {
                Lane(side*(sector>9?10:4.7f),0,side*(sector>9?10:4.7f),50,4.8f);
                Lane(-18.5f,25,18.5f,25,4.2f,sector is 2 or 10);
                Stripe(side*4.7f,4,6);
            }
            if(GantryGuard.HasBridge(13,sector)){Stripe(0,6.5f,8);Stripe(0,43.5f,8);}
        }
    }

    // A single transparent batch per span, with no realtime lights on mobile.
    Material millGlow;
    readonly System.Collections.Generic.List<(Vector3 center,Vector3 radii,Color32 tint)> millPools=new(96);
    readonly System.Collections.Generic.List<Vector2> millUV=new(384);

    void FerrumPool(Vector3 center,Vector3 radii,Color32 tint)
        =>millPools.Add((P(center.x,.109f,center.z),radii,tint));

    void FinishLight(int n)
    {
        if(millPools.Count==0)return;
        if(!millGlow)millGlow=new Material(Resources.Load<Shader>("FerrumSpill")){name="Mill | contact and light"};
        foreach(var pool in millPools)
        {
            Quad(pool.center,P(0,0,pool.radii.z),P(pool.radii.x,0,0),pool.tint);
            millUV.Add(new Vector2(-1,-1));millUV.Add(new Vector2(-1,1));
            millUV.Add(new Vector2(1,1));millUV.Add(new Vector2(1,-1));
        }
        var batch=Finish("Ferrum | floor lighting "+n,millUV);
        batch.sharedMaterial=millGlow;
        bridges.Add(batch);
        millUV.Clear();
        millPools.Clear();
    }

    void FerrumBlock(int n,float z)
    {
        if(ColonyTraversal.Switchback(n))
        {
            // Centre baffle for the (optional) destructible shortcut.
            Solid(P(0,1.56f,z+25),P(12,3.12f,3),"Ferrum | heat exchanger");
            Box(P(0,1.56f,z+25),12,3.12f,3,MillBlack);
            for(int j=-7;j<=7;j++)
            {
                float x=j*.78f;
                Box(P(x,1.6f,z+25),.57f,2.77f,3.07f,MillFrame);
                Box(P(x,2.51f,z+25),.46f,.13f,3.11f,MillLamp);
                Box(P(x,3.13f,z+25),.53f,.07f,2.72f,j%3==0?MillYellow:MillFrame);
            }
            Switchback(z,ColonyPath.Side(n));
        }
        else
        {
            for(int bay=0;bay<4;bay++)
            {
                int machine=Lineup[n-1,bay];
                if(machine<0)continue;
                int side=bay%2==0?-1:1;
                float depth=bay<2?14.1f:35.9f;
                // The four facing doors leave the central crossing and both
                // longitudinal routes unobstructed. Vary the workshop envelope.
                float half=machine is 4 or 0 or 6?5.15f:4.62f;
                float reach=machine is 1 or 5?4.6f:5.54f;
                var origin=P(side*(half+5.88f),0,z+depth);
                int seed=4*n+bay;
                FerrumBay(origin,half,reach,machine,seed);
                var room=FinishStation($"Ferrum | {n}.{bay} / {machine}");
                room.sharedMaterial=heliosMetal;
                wings.Add(room);
            }
            if(GantryGuard.HasBridge(13,n))Gantry(z);
            else
            {
                Conveyor(z+25);
            }
        }
        sectors.Add(FinishStation("Ferrum | transfer "+n));
        FinishLight(n);
    }
    void FerrumBay(Vector3 at,float half,float reach,int kind,int seed)
    {
        bool hot=kind==6;
        Color32 light=hot?MillLamp:MillWhite;
        var paint=kind is 0 or 4 or 6?MillYellow:MillRim;
        var floor=kind switch
        {
            5 or 1 => new Color32(132,142,137,202),
            4 or 6 => new Color32(112,98,80,202),
            _=>new Color32(77,88,92,202)
        };
        Quad(at+P(0,.067f,0),P(0,0,reach),P(half,0,0),floor);
        for(int edge=0;edge<4;edge++)
        {
            bool across=edge<2;
            int sign=(edge&1)==0?-1:1;
            var normal=across?Vector3.forward:Vector3.right;
            var u=across?Vector3.right:Vector3.forward;
            var o=at+normal*(sign*(across?reach:half));
            float length=across?half:reach;
            // Keep the doors wide enough for a player and a guard to pass.
            float door=kind is 4 or 6?2.16f:1.75f;
            float w=length-door;
            float h=kind is 5 or 2?1.54f:kind is 1 or 7?2.63f:3.11f;
            Vector3 Size(float x,float y,float z)=>across?P(x,y,z):P(z,y,x);
            void Panel(float x,float y,float width,float height,float depth,Color32 col)
            {
                var size=Size(width,height,depth);
                Box(o+u*x+Vector3.up*y,size.x,size.y,size.z,col);
            }
            FerrumPool(o,Size(door+.5f,0,1.88f),hot?new Color32(40,11,1,0):new Color32(5,16,19,0));
            Panel(0,.075f,door*2,.03f,.63f,MillBlack);
            Panel(0,.095f,door*1.72f,.016f,.085f,light);
            for(int s=-1;s<=1;s+=2)
            {
                float x=(length+door)*.5f*s;
                Solid(o+u*x+Vector3.up*(h*.5f),Size(w,h,.45f),"Ferrum | partition");
                var wall=o+u*x;
                FerrumPool(wall,Size(w*.63f,0,.84f),new Color32(0,0,0,156));
                FerrumPool(wall+P(.28f*h,0,-.17f*h),Size(w*.74f,0,1.13f),new Color32(0,0,0,118));
                Panel(x,.082f,w,.03f,.65f,MillBlack);
                Panel(x,h*.5f,w,h,.38f,MillBlack);
                Panel(x,h-.16f,w,.17f,.49f,paint);
                Panel(x,h+.014f,w-.06f,.061f,.44f,MillRim);
                Panel(x,.33f,w,.33f,.51f,MillFrame);
                for(int j=-1;j<=1;j++)
                {
                    float d=x+j*w/3f;
                    Panel(d,h*.5f+.09f,w/3f-.064f,h-.83f,.41f,MillFrame);
                    Panel(d,h-.42f,w/3f-.18f,.095f,.43f,hot?MillLamp:MillBlack);
                    Panel(d,h+.061f,.11f,.039f,.41f,MillBlack);
                }
                Panel(s*(door+.1f),h*.5f,.22f,h+.16f,.59f,MillBlack);
                Panel(s*(door+.1f),h*.58f,.108f,h*.43f,.615f,light);
                Panel(s*(length-.21f),h*.5f,.28f,h+.16f,.54f,MillFrame);
                if(((seed+edge)&1)==0)
                {
                    // Extruded service lines on the partitions. Both stay on the wall.
                    Panel(x,.63f,w-.21f,.14f,.54f,MillBlack);
                    Panel(x,.64f,w-.23f,.077f,.566f,kind==0?Icy:paint);
                    Panel(x,.88f,w-.21f,.066f,.535f,MillRim);
                    Panel(x+s*.43f,.74f,.143f,.47f,.59f,MillBlack);
                }
                if(s==1 && h>2)
                {
                    Panel(x,1.49f,.65f,.91f,.59f,MillBlack);
                    Panel(x,1.55f,.52f,.47f,.609f,MillFrame);
                    Panel(x,1.57f,.37f,.14f,.621f,light);
                    Panel(x-.12f,1.21f,.09f,.074f,.62f,Critical);
                }
            }
        }
        // Shadow bed, steel skid and a fitted single collision hull.
        float lift=.094f,height=FerrumHeight(kind);
        Quad(at+P(0,.077f,0),P(0,0,1.38f),P(2.07f,0,0),MillBlack);
        Quad(at+P(0,.086f,0),P(0,0,1.18f),P(1.81f,0,0),MillRim);
        FerrumPool(at+P(.32f*height,0,-.22f*height),P(2.61f,0,1.88f),new Color32(0,0,0,152));
        if(hot)FerrumPool(at,P(4.7f,0,4.82f),new Color32(94,16,1,0));
        else if(kind is 1 or 7)FerrumPool(at,P(3.43f,0,2.88f),new Color32(2,18,26,0));
        FerrumMachine(at+P(0,lift,0),kind,seed);
        var pole=at+P(-Sign(at.x)*half,(kind is 5 or 2?1.54f:kind is 1 or 7?2.63f:3.11f)+.08f,2.55f);
        PowerLamp(pole);
        Solid(at+P(0,(height+lift)*.5f,0),P(3.56f,height+lift,2.3f),"Ferrum | machine "+kind);
    }

#if UNITY_EDITOR
    void CheckFerrum()
    {
        int count=0;
        var blockers=LayerMask.GetMask("ArenaObstacle");
        for(int i=0;i<Lineup.GetLength(0);i++)
        {
            for(int j=0;j<4;j++) if(Lineup[i,j]>=0)count++;
            // Floor heights must not follow the Helios layout in flat sectors.
            var middle=ColonyPath.Point(i*50+25)+Vector3.up*GantryGuard.Rise;
            float expected=GantryGuard.HasBridge(13,i+1)?GantryGuard.Rise:0;
            if(Abs(GantryGuard.Surface(middle)-expected)>.01f)
                throw new System.InvalidOperationException("Ferrum / wrong deck "+(i+1));
        }
        if(wings.Count!=count || ColonyPath.Count!=ColonyPath.SectorCount(10) ||
           !CampaignRules.Indoor(13) || Physics.CheckSphere(ColonyPath.Point(6),.56f,blockers,QueryTriggerInteraction.Ignore))
            throw new System.InvalidOperationException("Ferrum / deployment, bays or campaign profile");
        foreach(var room in wings)
        {
            if(!room || !room.GetComponent<MeshFilter>().sharedMesh)
                throw new System.InvalidOperationException("Ferrum / empty bay");
        }
        int presses=0,turbines=0,belts=0,moving=0;
        foreach(var m in millSources)
        {
            if(m.kind==4)presses++;
            if(m.kind==3)turbines++;
            if(m.kind==8)belts++;
        }
        foreach(var m in wings)
            if(m.GetComponent<MeshFilter>().sharedMesh.HasVertexAttribute(UnityEngine.Rendering.VertexAttribute.TexCoord0))moving++;
        foreach(var m in sectors)
            if(m && m.GetComponent<MeshFilter>().sharedMesh.HasVertexAttribute(UnityEngine.Rendering.VertexAttribute.TexCoord0))moving++;
        if(presses!=5 || turbines!=5 || belts!=7 || moving!=presses+turbines+belts || powerLamps.Count<count)
            throw new System.InvalidOperationException("Ferrum / incomplete mechanical drive or missing beacon");
        Debug.Log($"Frontier / Ferrum drives / OK / {presses} presses, {turbines} turbine pairs, {belts} conveyors, {powerLamps.Count} beacons");
    }
#endif
}
}
