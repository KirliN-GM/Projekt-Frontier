namespace Frontier.Campaign
{
using UnityEngine;

// Share the mission's XP between the enemies actually placed, not a theoretical
// number of pads. Optional objectives are separate. No XP for skipped foes.
internal sealed class MissionBalance
{
    readonly int pool, boss, weight;
    int cleared, paid;
    static int Budget(int map)
    {
        int step=Mathf.Clamp(map,1,MissionTravel.MapCount)-1;
        return 300+100*step+10*step*step;
    }
    static int Weight(FoeDifficulty rank) => rank switch {
        FoeDifficulty.Boss=>0, FoeDifficulty.Epic=>17, FoeDifficulty.Elite=>9,
        FoeDifficulty.Veteran=>7, _=>5
    };
    public MissionBalance(int map, Transform target)
    {
        pool=Budget(map);
        boss=pool*15/100;
        foreach(var unit in EnemyMovement.Units)
            if(unit && unit.target==target && unit.agent && !unit.agent.Dead)
                weight+=Weight(unit.agent.Difficulty);
    }
    public int Award(FoeDifficulty rank,int fallback)
    {
        if(weight==0)return fallback;
        if(rank==FoeDifficulty.Boss)return boss;
        cleared+=Weight(rank);
        int next=((pool-boss)*cleared+weight/2)/weight;
        int reward=next-paid;
        paid=next;
        return reward;
    }

    // Only the material roll changes. All material that drops reaches storage
    // on victory. The chest roll is independent of these material drops.
    internal static int Chance(int map,FoeDifficulty difficulty) =>
        map<=1 ? 100 : difficulty switch {
            FoeDifficulty.Standard=>50,FoeDifficulty.Veteran=>65,FoeDifficulty.Elite=>75,_=>100
        };

#if UNITY_EDITOR
    internal static void Verify()
    {
        PlayerProgression.VerifyTasks();
        int total=0;
        for(int i=1;i<=MissionTravel.MapCount;i++)
        {
            if(Budget(i)<=0 || i>1 && Budget(i)<=Budget(i-1) ||
               Chance(i,FoeDifficulty.Standard)!=(i==1?100:50) || Chance(i,FoeDifficulty.Boss)!=100)
                throw new System.InvalidOperationException("Frontier / Mission rewards "+i);
            total+=Budget(i);
        }
        if(Budget(16)!=4050 || MissionContracts.XP(16,false)!=200 || MissionContracts.XP(16,true)!=105 ||
            MissionContracts.Credits(16,false)!=475 || MissionContracts.Credits(16,true)!=285)
            throw new System.InvalidOperationException("Frontier / Red Arsenal rewards");
        if(Budget(15)!=3660 || MissionContracts.XP(15,false)!=190 || MissionContracts.XP(15,true)!=100 ||
            MissionContracts.Credits(15,false)!=450 || MissionContracts.Credits(15,true)!=270)
            throw new System.InvalidOperationException("Frontier / Polar Station rewards");
        if(Budget(14)!=3290)throw new System.InvalidOperationException("Frontier / Night Arcade XP");
        if(Budget(13)!=2940)throw new System.InvalidOperationException("Frontier / Smelter XP");
        if(Budget(12)!=2610)throw new System.InvalidOperationException("Frontier / Curator XP");
        if(Budget(11)!=2300)throw new System.InvalidOperationException("Frontier / Rusthaven XP");
        Debug.Log("Frontier / Rewards / OK / "+MissionTravel.MapCount+" budgets, "+total+" XP for full clears before objectives");
    }
    internal static void CheckDeployment(int map,Transform player)
    {
        var test=new MissionBalance(map,player);
        int total=0;
        foreach(var unit in EnemyMovement.Units)
        {
            if(!unit || unit.target!=player || !unit.agent)continue;
            int amount=test.Award(unit.agent.Difficulty,0);
            if(amount<=0)throw new System.InvalidOperationException("Frontier / empty XP award");
            total+=amount;
        }
        if(total!=Budget(map))throw new System.InvalidOperationException("Frontier / XP sum "+total+" map "+map);
    }
#endif
}
}
