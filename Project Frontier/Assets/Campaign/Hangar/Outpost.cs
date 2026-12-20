namespace Frontier.Campaign
{
using System;
using UnityEngine;

// The base is part of the shared stock snapshot, alongside all five careers.
// Facility ordering is serialized and also defines the construction sequence.
public enum Facility { Command, Warehouse, Armory, Radar, Technology, Walls }

[Serializable]
public sealed class Outpost
{
    public const int Limit=20;
    public int[] levels={1,0,0,0,0,0};
    public int[] research=new int[5];
    public int raidWins;
    static readonly int[] capacities={0,30,42,58,72,92,110,134,155,183,208,240,267,303,336,376,413,459,502,553,600};
    static readonly int[] startingCosts={12,10,16,20,24,28};
    internal static string Name(Facility site) => site switch
    {
        Facility.Warehouse=>LocalGameSettings.Text("Magazyn","Warehouse"),
        Facility.Armory=>LocalGameSettings.Text("Zbrojownia","Armory"),
        Facility.Radar=>LocalGameSettings.Text("Radar gildii","Guild radar"),
        Facility.Technology=>LocalGameSettings.Text("Technologia","Technology"),
        Facility.Walls=>LocalGameSettings.Text("Fortyfikacje","Fortifications"),
        _=>LocalGameSettings.Text("Centrala","Command")
    };

    internal static Outpost Ensure(BaseStock stock)
    {
        var data=stock.settlement ??= new Outpost();
        if(data.levels?.Length!=6)Array.Resize(ref data.levels,6);
        if(data.research?.Length!=5)Array.Resize(ref data.research,5);
        var a=data.levels;
        a[0]=Mathf.Clamp(a[0],1,Limit);
        for(int i=1;i<a.Length;i++)a[i]=Mathf.Clamp(a[i],0,a[0]);
        return data;
    }
    public static int Level(BaseStock stock,Facility site)
    {
        var a=stock?.settlement?.levels;
        return a!=null && (uint)site<a.Length ? Mathf.Clamp(a[(int)site],site==Facility.Command?1:0,Limit) :
            (site==Facility.Command?1:0);
    }
    public static int Slots(int level)=>capacities[Mathf.Clamp(level,0,Limit)];
    public static bool Spend(BaseStock stock,int amount) =>
        stock!=null && amount>0 && stock.TotalMaterials>=amount && Storage.Spend(stock,amount);

    internal static int Price(Facility site,int next)
    {
        if(next<1 || next>Limit || (uint)site>=6)return 0;
        int n=next-1;
        return startingCosts[(int)site]+4*n+(site==Facility.Command ? n*n : (n*n+1)/2);
    }

    // Each row adds a grade to the bill. Totals keep the old material
    // curve. Any of the 47 variants can pay its own grade, never a weapon,
    // a piece of armor or premium currency. Material rolls are independent
    // of equipment/map gates (BaseStock.Drop).
    internal readonly struct Bill
    {
        internal readonly int Total,Credits;
        internal readonly int[] Materials;
        internal Bill(Facility site,int next)
        {
            Total=Price(site,next);
            Materials=new int[6];
            Credits=0;
            if(Total==0)return;
            int n=next-1;
            Credits=8*startingCosts[(int)site]+n*(50+9*n);
            if(next>=4)Materials[1]=Total*24/100;
            if(next>=7)Materials[2]=Total*9/100;
            if(next>=11)Materials[3]=Total*35/1000;
            if(next>=15)Materials[4]=Math.Max(1,Total*8/1000);
            if(next>=18)Materials[5]=1;
            Materials[0]=Total;
            for(int i=1;i<Materials.Length;i++)Materials[0]-=Materials[i];
        }
        internal bool CanPay(BaseStock stock)
        {
            if(Total<=0 || stock?.materials?.Length!=6 || stock.credits<Credits)return false;
            for(int i=0;i<Materials.Length;i++)
                if(stock.materials[i]<Materials[i])return false;
            return true;
        }
    }

    // Building the first site at each milestone precedes the next HQ upgrade.
    // Once built, each site's own upgrades can catch up independently.
    internal static Facility? Requires(BaseStock stock,Facility site,out int minimum)
    {
        int hq=Level(stock,Facility.Command);
        int lv=Level(stock,site);
        minimum=1;
        if(lv>=Limit)return null;
        if(site==Facility.Command)
        {
            for(int i=1;i<=Math.Min(5,hq);i++)
                if(Level(stock,(Facility)i)==0)return (Facility)i;
            return null;
        }
        for(int i=1;i<(int)site;i++)
            if(Level(stock,(Facility)i)==0)return (Facility)i;
        minimum=Math.Max((int)site,lv+1);
        return hq<minimum?Facility.Command:null;
    }

    internal static bool Upgrade(BaseStock stock,Facility site,int expected)
    {
        if(stock==null || (uint)site>=6 || expected<0 || expected>=Limit ||
           expected!=Level(stock,site) || Requires(stock,site,out _).HasValue)return false;
        var data=Ensure(stock);
        // No buttons or test fixtures can spend twice for the same quote.
        var bill=new Bill(site,expected+1);
        if(!bill.CanPay(stock) || !Storage.SpendGrades(stock,bill.Materials))return false;
        stock.credits-=bill.Credits;
        data.levels[(int)site]=expected+1;
        return true;
    }
}

internal readonly struct FortStats
{
    internal readonly int Health,Armor,Defense,Attack,Guns;
    internal FortStats(int command,int walls)
    {
        command=Mathf.Clamp(command,1,20);
        walls=Mathf.Clamp(walls,0,command);
        Guns=BastionGuns.CountFor(walls);
        Health=walls==0?0:600+command*125+walls*160+walls*walls*9;
        Armor=walls==0?0:15+command*3+walls*5;
        Defense=walls==0?0:5+command+2*walls;
        Attack=walls==0?0:12+2*command+4*walls;
    }
    internal int Incoming(int strength) => Health==0?strength:
        Mathf.Max(1,Mathf.CeilToInt((strength-Armor)*(100-Defense)*.01f));
}
}
