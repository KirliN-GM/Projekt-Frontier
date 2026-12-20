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
        int robots=0,creatures=0,bosses=0;
        var places=new HashSet<Vector2>();
        var squads=new Dictionary<int,(int total,int leaders)>();
        foreach(var motor in EnemyMovement.Units)
        {
            if(!motor || motor.target!=pilot)continue;
            var a=motor.agent;
            Check(a && a.Campaign && a.Map==map && !a.Dead && a.Target==pilot && a.Life>0 && a.GetComponent<FoeRig>(),
                $"map {map} / invalid post {motor.name}");
            var p=a.transform.position;
            Check(places.Add(new Vector2(p.x,p.z)),$"map {map} / duplicate position {p}");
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
        string log=$"map {map} / {original} -> {robots+creatures} / robots {robots}, fauna {creatures}, bosses {bosses}";
        Check(bosses==1 && robots==original && creatures==(map==1?0:original),log);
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
        for(int i=0;i<24;i++)Check(Arena(1,i)>=19,"ship reserve");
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
