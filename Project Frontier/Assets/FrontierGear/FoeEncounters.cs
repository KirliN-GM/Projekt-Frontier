namespace Frontier.Campaign
{
using UnityEngine;

// A patrol is an encounter, not another rarity. Zero means an independent
// sentry. Positive squad numbers are unique within each loaded mission.
internal static partial class FoeEncounters
{
    // Match the exact order of the pre-validated pads in AmbushLayout.
    // Keep the first deck as a gentle introduction to individual guards.
    internal static readonly (int id,int group)[][] Decks = {
        null,
        new (int,int)[]{(25,0),(23,0),(25,0)},
        new (int,int)[]{(23,1),(24,1),(25,1),(25,0),(23,0)},
        new (int,int)[]{(25,2),(23,2),(21,2),(25,2),(23,0),(25,0),(19,0)},
        new (int,int)[]{(23,3),(25,3),(21,3),(23,3),(25,3),(25,4),(24,4),(23,4),(22,0)},
        new (int,int)[]{(Boss(1),0)}
    };
    internal static readonly (int id,int group)[] Canyon = {
        (3,0),(5,1),(6,1),(18,1),
        (9,0),(7,0),(3,2),(0,2),(8,2),
        (4,0),(13,4),(1,3),(14,4),(6,3),(9,4),(5,3),(18,4),(15,3),(17,0),
        (3,5),(5,6),(0,5),(15,6),(18,5),(6,6),(12,5),(8,6),(1,5)
    };

    // Four ordinary types, two alternative leaders and two lone epics.
    // Each map's unique boss and techniques come from the same catalog.
    static readonly int[][] Planets = {
        new[]{ 3, 5,18, 1, 6, 0, 7, 4}, // Nereida
        new[]{25, 1,23, 9,24,21,22,19}, // Stratos
        new[]{ 9,15,12, 8,16, 0,17, 7}, // Eden
        new[]{15,18, 5, 3, 6,16, 4,17}, // Borealis
        new[]{13,12, 3,23,14,21,19,17}, // Vulcan
        new[]{25,23, 1, 8,21,24,22,19}, // Helix
        new[]{ 9,12,13,18,14, 6, 7, 4}, // Lumen
        new[]{ 8,15,25, 1, 0,24,22,17}, // Nexus
        new[]{25,12,23,13,21,14,19, 4}, // Rusthaven
        new[]{25,23,18, 3,21,24,22,19}, // Quarantine complex
        new[]{23,25, 5,13,24,14,19,22}, // Ferrum Foundry
        new[]{18, 9,23, 3, 6,24,17,22}, // Night Arcade
        new[]{ 9, 8,25,18,16,21,17,22}, // Polar Station
        new[]{23,25, 3, 1,24,21,19,22}  // Red Arsenal
    };

    internal static int Boss(int map) => FoeCatalog.Bosses[map-1].id;

    // Assign ranks only after collision tests. A rejected pad cannot turn
    // an encounter into a pair, a leaderless patrol or a double elite.
    internal static (int id,int group) Planet(int map,int sector,int index,int count)
    {
        var mix=Planets[map-3];
        int size=count<3?0:Mathf.Min(3+(map+sector)%3,count);
        bool epic=sector>1 && sector%2==0 && count>=4;
        if(epic)size=Mathf.Min(count-1,size);
        if(index<size)
        {
            int variant=index==size/2 ? 4+sector%2 : (sector+index)%4;
            return (mix[variant],sector);
        }
        if(epic && index==count-1)return (mix[6+sector/2%2],0);
        return (mix[(index+sector)%4],0);
    }

    static readonly int[] Machines = {25,23,25,24,23,21,25,19,23,24,25,22};
    static readonly int[] Wildlife = { 5, 3, 8, 0,15, 6,18, 4,12,14, 9,17};
    // Round only the running total. This keeps both small groups and the
    // complete level balanced even when geometry rejects some spawn points.
    internal static int RobotCount(int map,int count)=>
        (count*(CampaignRules.Indoor(map)?8:3)+5)/10;

    internal sealed class Population
    {
        readonly int map;
        int occupied,robots;
        // Upper posts have a ranged opening and never carry a suicide charge.
        static readonly int[][] Shooters = {new[]{18,3,9,1},new[]{6,14,16},new[]{4,17}};
        static readonly int[][] Sentries = {new[]{25},new[]{21,24},new[]{19,22}};
        public Population(int map)
        {
            this.map=map;
            // Unique objectives are reserved before populating ordinary pads.
            occupied=1;
            robots=Boss(map)>=19?1:0;
            if(map==3){occupied++;robots++;} // Nereida hydraulic press
        }

        // The convoy script needs a specific creature and a specific robot.
        public void ReserveAmbush() { occupied+=2; robots++; }

        public int Post(int preferred,bool upper=false)
        {
            int rank=FoeCatalog.Units[preferred].rank;
            bool machine=RobotCount(map,++occupied)>robots;
            if(machine)robots++;
            if(!upper && machine==(preferred>=19))return preferred;
            int[] pool=(upper ? machine?Sentries:Shooters : machine?RobotsByRank:FaunaByRank)[rank];
            // Independent sequences avoid repeatedly drawing the same species
            // when a ratio coincides with the size of one of the pools.
            int serial=machine?robots:occupied-robots;
            return pool[(serial+map+preferred)%pool.Length];
        }
    }

    internal static int Arena(int map,int index)
    {
        int prior=RobotCount(map,index);
        bool machine=RobotCount(map,index+1)>prior;
        var roster=machine?Machines:Wildlife;
        return roster[(machine?prior:index-prior)%roster.Length];
    }

    // Ordinary sentries retain the mission's original simultaneous attack
    // limit. A single squad may answer the same alarm together (up to five).
    // New members join when in earshot. Ignore other scenes and returning AI.
    internal static bool Alert(EnemyMovement next,EnemyMovement squad,int awake,int limit)
    {
        if(squad && awake<5 && Rally(squad,5-awake))return true;
        if(!next || awake>=limit || next.agent.Returning)return false;
        next.SetAlert(true);
        if(next.agent.Group>0)Rally(next,4-awake);
        return true;
    }

    static bool Rally(EnemyMovement lead,int budget)
    {
        int group=lead.agent.Group;
        if(group<=0 || budget<=0 || !lead.target)return false;
        bool answered=false;
        var units=EnemyMovement.Units;
        for(int i=0;i<units.Count;i++)
        {
            var ally=units[i];
            if(!ally || ally.enabled || ally.target!=lead.target || !ally.agent ||
                ally.agent.Group!=group || ally.agent.Returning || ally.agent.Dead)continue;
            if((ally.transform.position-lead.target.position).sqrMagnitude>24*24)continue;
            ally.SetAlert(true);
            answered=true;
            if(--budget<=0)break;
        }
        return answered;
    }
}
}

