namespace Frontier.Campaign
{
using System;
using UnityEngine;

// A raid belongs to one real settlement, never to the read-only building model.
// A fixed 20 Hz clock keeps fire rate, shielding and rewards independent of FPS.
internal sealed class AresRaid
{
    internal const float Delta=.05f;
    internal const int Lanes=3, Waves=3;
    internal struct Raider
    {
        internal int Life, MaxLife, Power, Reload, Arrival;
        internal float Distance;
    }
    internal readonly Raider[] Front=new Raider[Lanes];
    internal readonly FortStats Fort;
    internal readonly int Number,Command,Walls,Credits,Scrap,Alloys,Circuits;
    internal int Health { get; private set; }
    internal int Wave { get; private set; }
    internal int Target { get; private set; }
    internal int Boost { get; private set; }
    internal int Shield { get; private set; }
    internal int Rest { get; private set; }
    internal int Destroyed { get; private set; }
    internal bool RepairUsed { get; private set; }
    internal bool Paid { get; private set; }
    internal bool Boosted=>Boost>140;
    internal bool Guarded=>Shield>150;
    internal bool Won=>Destroyed==Lanes*Waves && Health>0;
    internal bool Finished=>Won || Health<=0;
    internal bool Fighting=>!Finished && Rest==0;
    internal int Materials=>Scrap+Alloys+Circuits;
    readonly Outpost settlement;
    int age;
    float gunTimer;

    internal static AresRaid Begin(BaseStock stock)
    {
        int command=Outpost.Level(stock,Facility.Command);
        int walls=Outpost.Level(stock,Facility.Walls);
        if(command<5 || walls<1 || walls>command || stock.settlement.raidWins==int.MaxValue)return null;
        return new AresRaid(stock.settlement,command,walls);
    }

    AresRaid(Outpost post,int command,int walls)
    {
        settlement=post;
        Number=post.raidWins+1;
        Command=command;
        Walls=walls;
        Fort=new FortStats(command,walls);
        Health=Fort.Health;
        Credits=70+7*Command+5*Walls;
        Scrap=3+Walls/4;
        Alloys=1+Walls/6;
        Circuits=Walls>=10?1:0;
        Deploy();
    }

    void Deploy()
    {
        Wave++;
        age=0;
        gunTimer=0;
        Target=0;
        // The breach team at the gate fires slowly but hits hard. The scouts
        // on its right can hit the wall first. Veterans get stronger for five wins.
        int rank=Mathf.Clamp(Number-1,0,5);
        for(int i=0;i<Lanes;i++)
        {
            int armor=i==1?30:i==2?-15:0;
            int life=(130+16*Command+2*Command*Command)*(85+Wave*8+armor+rank*3)/100;
            int power=(45+9*Command+Command*Command)*(90+Wave*7+armor+rank*2)/100;
            int reach=i==1?84:i==2?48:60;
            Front[i]=new Raider{Life=life,MaxLife=life,Power=power,Reload=reach,Arrival=reach,Distance=12};
        }
    }

    internal static float Range(int lane)=>lane==1?2.8f:lane==2?6.6f:4f;

    internal bool Focus(int lane)
    {
        if(!Fighting || (uint)lane>=Lanes || Front[lane].Life==0)return false;
        Target=lane;
        return true;
    }

    internal bool Overdrive()
    {
        if(!Fighting || Boost>0)return false;
        Boost=220; // Four seconds of double fire. Reusable eleven seconds from activation.
        return true;
    }

    internal bool Protect()
    {
        if(!Fighting || Shield>0)return false;
        Shield=200; // 2.5 seconds of protection, ten seconds between activations.
        return true;
    }

    internal bool Repair()
    {
        if(Finished || RepairUsed || Health>=Fort.Health)return false;
        RepairUsed=true;
        Health=Mathf.Min(Fort.Health,Health+Fort.Health/4);
        return true;
    }

    // Only the two batteries flanking this gate have line of sight. Additional
    // emplacements increase salvo frequency through covering fire.
    internal void Step(Action<int> discharge=null,Action<int> respond=null)
    {
        if(Finished)return;
        if(Rest>0)
        {
            if(--Rest==0)Deploy();
        }
        else
        {
            age++;
            if((gunTimer-=Delta)<=0)
            {
                gunTimer+=(.42f-Fort.Guns*.012f)*(Boosted?.5f:1f);
                ref var target=ref Front[Target];
                target.Life=Math.Max(0,target.Life-Fort.Attack);
                discharge?.Invoke(Target);
                if(target.Life==0)
                {
                    Destroyed++;
                    Target=Array.FindIndex(Front,enemy=>enemy.Life>0);
                    if(Target<0 && !Won)Rest=40;
                }
            }
            for(int i=0;i<Lanes;i++)
            {
                ref var enemy=ref Front[i];
                if(enemy.Life==0)continue;
                enemy.Distance=Mathf.Lerp(12f,Range(i),age/(float)enemy.Arrival);
                if(--enemy.Reload>0)continue;
                enemy.Reload=i==1?32:i==2?26:28;
                if(!Guarded)Health=Math.Max(0,Health-Fort.Incoming(enemy.Power));
                respond?.Invoke(i);
                if(Health==0)break;
            }
        }
        if(Shield>0)Shield--;
        if(Boost>0)Boost--;
    }

    // Both the receipt and payment are written in one campaign stock snapshot.
    // Replayed callbacks, stale panels and parallel runs cannot pay the same raid.
    internal bool Settle(GearBag bag)
    {
        if(!Won || Paid || bag?.stock?.settlement!=settlement || settlement.raidWins!=Number-1 ||
            Command!=Outpost.Level(bag.stock,Facility.Command) || Walls!=Outpost.Level(bag.stock,Facility.Walls))return false;
        BaseStock stock=bag.stock;
        Storage.Release(bag);
        void Deposit(int grade,int count)
        {
            stock.materials[grade]+=count;
            stock.cargo.pending[grade*8]+=count;
        }
        Deposit(0,Scrap);
        Deposit(1,Alloys);
        Deposit(2,Circuits);
        stock.credits+=Credits;
        settlement.raidWins=Number;
        Paid=true;
        Storage.Release(bag);
        return true;
    }
}
}
