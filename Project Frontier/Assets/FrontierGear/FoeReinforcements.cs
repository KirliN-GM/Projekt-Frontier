namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using static UnityEngine.Mathf;

internal static partial class FoeEncounters
{
    // Select an alternate species before applying the map quota. Use a separate squad
    // number, so both groups still have 3–5 members and exactly one leader.
    static readonly int[][] FaunaByRank = {
        new[]{1,3,5,8,9,12,13,15,18}, new[]{0,6,14,16}, new[]{4,7,17}
    };
    static readonly int[][] RobotsByRank = {new[]{23,25},new[]{21,24},new[]{19,22}};
    internal const int PressId=19;

    internal static (int id,int group) Partner(int map,int id,int group,int index)
    {
        int rank=FoeCatalog.Units[id].rank;
        // A single elite guards the approach to each boss instead of creating
        // a second copy of the objective or its mission completion callback.
        var pool=(id>=19?FaunaByRank:RobotsByRank)[rank==3?1:rank];
        return (pool[(map+index)%pool.Length],group==0 ? 0 : group+16);
    }

    // One instance per pass or colony sector. Start with the positions that
    // passed the original layout tests, then reserve space for each partner.
    internal sealed class ExtraPosts
    {
        readonly List<Vector3> reserved;
        readonly int obstacles=LayerMask.GetMask("ArenaObstacle");
        readonly bool canyon;
        readonly float lo,hi;

        internal ExtraPosts(int map,int sector,int count)
        {
            reserved=new List<Vector3>(count*2+1);
            canyon=map==2;
            lo=canyon?13f:sector==1?14f:(sector-1)*50+6f;
            hi=canyon?202f:sector*50-4f;
        }
        internal void Reserve(Vector3 p)=>reserved.Add(p);

        bool Free(Vector3 p,float spacing)
        {
            float depth=p.z-DuneWorld.Origin;
            if(depth<lo || depth>hi)return false;
            if(canyon)
            {
                if(Abs(p.x-DuneWorld.Center(depth))>DuneWorld.HalfWidth(depth)-1.4f ||
                   KhepriRoute.InChute(p.x,depth,.65f))return false;
            }
            else if(Abs(p.x-ColonyPath.Center(depth))>ColonyPath.Width(depth)-1.4f ||
                    ColonyTraversal.Slide(p))return false;
            foreach(var other in reserved)
            {
                var delta=p-other;
                delta.y=0;
                if(delta.sqrMagnitude<spacing*spacing)return false;
            }
            // Navigation works at y=1, while the actual collider follows the
            // terraces. Test both heights including the space between them.
            p.y=1;
            return !Physics.CheckCapsule(p,p+Vector3.up*CommandBridge.Surface(p),.87f,obstacles,QueryTriggerInteraction.Ignore);
        }

        internal Vector3 Find(Vector3 anchor,int seed)
        {
            // Search alternate shoulders first. Face the player from another
            // lane rather than stacking two colliders at the same post.
            for(int ring=0;ring<4;ring++)
            for(int i=0;i<16;i++)
            {
                float angle=(seed*7+i*5+ring)*PI/8;
                var p=anchor+new Vector3(Cos(angle),0,Sin(angle))*(3.75f+2.25f*ring);
                if(Free(p,3.2f))return Take(p);
            }
            // A blind elbow or solid installation can close all nearby lanes.
            // If that happens, use the closest free row of the same sector.
            float origin=Clamp(anchor.z-DuneWorld.Origin,lo,hi);
            for(int row=0;row<=(hi-lo)*2+2;row++)
            {
                float depth=origin+((row+1)/2)*(row%2==0?1:-1);
                if(depth<lo || depth>hi)continue;
                float mid=canyon?DuneWorld.Center(depth):ColonyPath.Center(depth);
                for(int col=0;col<=44;col++)
                {
                    var p=new Vector3(mid+((col+1)/2)*(col%2==0?1:-1),1,DuneWorld.Origin+depth);
                    if(Free(p,2.4f))return Take(p);
                }
            }
            throw new System.InvalidOperationException($"Frontier / Missing reinforcement pad {lo}–{hi} at {anchor}");
        }

        Vector3 Take(Vector3 p)
        {
            p.y=1+CommandBridge.Surface(p);
            reserved.Add(p);
            return p;
        }
    }
}
}
