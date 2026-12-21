namespace Frontier.Campaign
{
using UnityEngine;

public sealed partial class ColonyAttack
{
    // Bend each local warning onto the same elevation profile as the player
    // while preserving spark height. Boss arenas are flat and need no warp.
    void ProjectMark(int first,Vector3 origin)
    {
        if(owner.ColonyBoss)return;
        float baseY=CommandBridge.Surface(origin);
        for(int i=first;i<cursor;i++)
            vertices[i].y+=CommandBridge.Surface(vertices[i])-baseY;
    }

    PlayerHealth exposedPlayer;
    float residueUntil, nextTick, tickPower;
    int remaining;
    // The existing marked discs remain hot after impact. A new pattern,
    // defeat or stagger immediately extinguishes both the cue and the hazard.
    // No overlapping status stacks or damage after leaving the painted area.
    float LeaveResidue(PlayerHealth player,float power)
    {
        exposedPlayer=player;
        bool spores=move==Move.Spores;
        remaining=spores?5:3;
        float initial=power*(spores?.28f:.61f);
        tickPower=(power-initial)/remaining;
        nextTick=Time.time+.46f;
        residueUntil=Time.time+.46f*remaining+.29f;
        return initial;
    }

    void ResidueTick()
    {
        if(remaining<=0 || Time.time<nextTick || !exposedPlayer)return;
        nextTick=Time.time+.46f;
        --remaining;
        var p=exposedPlayer.transform.position;
        if(exposedPlayer.IsDead || exposedPlayer.IsInvulnerable ||
            p.y-CommandBridge.Surface(p)>=1.68f || ArenaObstacleMotion.BlocksSight(source,p))return;
        for(int i=0;i<count;i++)
        {
            if(!zones[i].Contains(p)) continue;
            exposedPlayer.TakeDamageFrom(tickPower,zones[i].origin);
            return;
        }
    }
}
}
