#if UNITY_EDITOR
namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

internal static partial class FoeEncounters
{
    internal static int LastCheckedMap {get; private set;}
    static void Check(bool test,string label)
    {
        if(!test)throw new System.InvalidOperationException("Frontier / Population / "+label);
    }

    // Count the actual occupied posts, including sentries with disabled motors.
    // Called after deployment, before a death or a patrol can change the count.
    internal static void CheckDeployment(Transform pilot,int map,int original)
    {
        int robots=0,creatures=0,bosses=0,upper=0;
        var bridges=new Dictionary<int,int>();
        var places=new HashSet<Vector3>();
        var squads=new Dictionary<int,(int total,int leaders)>();
        foreach(var motor in EnemyMovement.Units)
        {
            if(!motor || motor.target!=pilot)continue;
            var a=motor.agent;
            Check(a && a.Campaign && a.Map==map && !a.Dead && a.Target==pilot && a.Life>0 && a.GetComponent<FoeRig>(),
                $"map {map} / invalid post {motor.name}");
            var p=a.transform.position;
            Check(places.Add(p),$"map {map} / duplicate position {p}");
            if(a.TryGetComponent<GantryGuard>(out _))
            {
                upper++;
                int sector=1+Mathf.FloorToInt((p.z-DuneWorld.Origin)/50);
                Check(GantryGuard.HasBridge(map,sector),$"map {map} / invalid gantry in sector {sector}");
                bridges.TryGetValue(sector,out int guards);
                bridges[sector]=guards+1;
                Check(p.y>4 && System.Array.Exists(FoeCatalog.Units[a.Id].kit,
                    m=>m.kind==FoeCatalog.Style.Shot || m.kind==FoeCatalog.Style.Blast),"upper sentry without ranged attack");
            }
            if(a.Id>=19)robots++;else creatures++;
            if(a.Boss)
            {
                bosses++;
                Check(a.Id==Boss(map) && a.MaxArmor>0,$"map {map} / wrong boss");
            }
            if(a.Group==0)continue;
            squads.TryGetValue(a.Group,out var squad);
            squads[a.Group]=(squad.total+1,squad.leaders+(a.Rank==1?1:0));
        }
        foreach(var row in squads)
            Check(row.Value.total>=3 && row.Value.total<=5 && row.Value.leaders==1,
                $"map {map} / squad {row.Key} = {row.Value}");
        int total=map==1?original:original*2;
        int target=(total*(CampaignRules.Indoor(map)?80:30)+50)/100;
        string log=$"map {map} / {original} -> {robots+creatures} / robots {robots}, fauna {creatures}, bosses {bosses}, upper {upper}";
        Check(bosses==1 && robots==target && creatures==total-target,log);
        if(map==12)Check(upper==20,log);
        if(map==14)Check(upper==10 && !CampaignRules.Indoor(map),log);
        if(map==15)Check(upper==8 && !CampaignRules.Indoor(map),log);
        if(map==16)Check(upper==10 && CampaignRules.Indoor(map),log);
        if(map==13)Check(upper==6 && CampaignRules.Indoor(map),log);
        if(GantryGuard.HasDecks(map))
            for(int sector=1;sector<ColonyPath.SectorCount(map);sector++)
                if(GantryGuard.HasBridge(map,sector))
                    Check(bridges.TryGetValue(sector,out int count) && count==2,log+" / sector "+sector);
        MissionBalance.CheckDeployment(map,pilot);
        LastCheckedMap=map;
        Debug.Log("Frontier / Population / OK / "+log);
    }

    // Test every possible accepted sector size without loading a second world.
    // These are layout maxima. CheckDeployment verifies the count after the
    // scene's own solid/terrain pass, including any rejected primary posts.
    internal static void VerifyPopulation()
    {
        FoeCatalog.Verify();
        Check(Planets.Length==MissionTravel.MapCount-2,"colony roster count");
        foreach(var mix in Planets)
        {
            Check(mix.Length==8,"incomplete patrol roster");
            for(int i=0;i<mix.Length;i++)
                Check(FoeCatalog.Units[mix[i]].rank==(i<4?0:i<6?1:2),"patrol rank "+mix[i]);
        }
        int deckCount=0;
        for(int room=1;room<Decks.Length;room++)deckCount+=Decks[room].Length;
        Check(deckCount==25 && Canyon.Length==AmbushLayout.Canyon.Length,"ship/canyon pads");
        for(int map=1;map<=MissionTravel.MapCount;map++)
        {
            var population=new Population(map);
            int special=map==3?2:1,robots=(Boss(map)>=19?1:0)+(map==3?1:0),reserve=0;
            for(int i=0;i<160;i++)
            {
                int preferred=Machines[i%Machines.Length];
                int id=population.Post(preferred,GantryGuard.HasDecks(map) && i%5==1);
                Check(FoeCatalog.Units[id].rank==FoeCatalog.Units[preferred].rank,"changed squad rank");
                if(id>=19)robots++;
                if(Arena(map,i)>=19)reserve++;
                int total=i+special+1;
                if(total>=5)Check(robots==RobotCount(map,total),"population quota "+map+" / "+total);
                Check(reserve==RobotCount(map,i+1),"reserve quota "+map+" / "+i);
            }
        }
        if(MissionTravel.Map==1)
        {
            var owner=Object.FindAnyObjectByType<ShipMission>();
            Check(owner,"missing ship director");
            CheckDeployment(owner.GetComponent<EnemySpawner>().player.transform,1,deckCount);
        }
        var counts=new List<int>{deckCount};
        for(int map=2;map<=MissionTravel.MapCount;map++)
        {
            void Pair(int id,int group,int index)
            {
                var mate=Partner(map,id,group,index);
                Check((mate.id>=19)!=(id>=19) && FoeCatalog.Units[mate.id].rank==
                    (FoeCatalog.Units[id].rank==3?1:FoeCatalog.Units[id].rank) &&
                    (group==0?mate.group==0:mate.group>ColonyPath.SectorCount(map)),
                    $"map {map} / partner for {id}");
            }
            Pair(Boss(map),0,0);
            int original=1;
            if(map==2)
            {
                for(int i=0;i<Canyon.Length;i++)Pair(Canyon[i].id,Canyon[i].group,i);
                original+=Canyon.Length;
            }
            else for(int sector=1;sector<ColonyPath.SectorCount(map);sector++)
            {
                if(map==13)
                    Check(GantryGuard.HasBridge(map,sector)==(sector is 3 or 6 or 9),"Ferrum bridge "+sector);
                if(map==15)
                    Check(GantryGuard.HasBridge(map,sector)==(sector is 2 or 5 or 7 or 10),"Polar bridge "+sector);
                if(map==16)
                    Check(GantryGuard.HasBridge(map,sector)==(sector is 2 or 4 or 6 or 9 or 11),"Arsenal bridge "+sector);
                if(map==3 && sector==5){Pair(PressId,0,0);original++;continue;}
                int max=(sector==1?4:sector==2?5:6)+(ColonyPath.Fork(map,sector)?1:0);
                original+=max;
                for(int count=1;count<=max;count++)
                {
                    int size=0,leaders=0;
                    for(int i=0;i<count;i++)
                    {
                        var unit=Planet(map,sector,i,count);
                        Pair(unit.id,unit.group,sector*7+i);
                        if(unit.group==0)continue;
                        size++;
                        if(FoeCatalog.Units[unit.id].rank==1)leaders++;
                    }
                    Check(count<3?size==0:size>=3 && size<=5 && leaders==1,$"map {map} sector {sector}");
                }
            }
            counts.Add(original*2);
        }
        Debug.Log("Frontier / Population / layouts OK / "+string.Join(", ",counts));
    }
}
}
#endif
