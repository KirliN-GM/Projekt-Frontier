namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;

// Detached views share only references to equipped copies. Sorting hundreds
// of spares should not scan all the other spares for each weapon's profile.
internal static class GearListing
{
    internal enum Sort { Recent, Power, Level, Rarity, Hit }
    internal struct Options
    {
        internal Sort order;
        internal bool usable, favorites;
        internal bool Active=>order!=Sort.Recent || usable || favorites;
        internal bool Accept(GearBag bag,BenchItem item,int level)
        {
            if(favorites && !item.Favorite)return false;
            if(!usable)return true;
            if(item.IsArmor)return bag.CanWear(item.part) && item.part.RequiredLevel<=level;
            return bag.RequiredLevel(item.gun)<=level &&
                (bag.CanWield(item.gun) || bag.library.Find(item.gun.id)?.category==GearKind.Module);
        }
    }

    internal static GearBag Equipped(GearBag source)
    {
        var fit=new GearBag{role=source.role,library=source.library,
            stock=new BaseStock{outfits=new List<ArmorCopy>(6),armorPieces=new int[36]}};
        fit.items.Add(source.Current);
        foreach(var g in source.items)if(g.mounted)fit.items.Add(g);
        for(int i=0;i<6;i++)if(source.Worn(i) is ArmorCopy part)fit.Armor.Add(part);
        return fit;
    }

    internal static float Dps(GearBag equipped,GearCopy gun)
    {
        // BaseFire multiplies both factors by constants for a given class.
        var stats=WeaponShooting.Profile(equipped,gun);
        return stats.power*stats.cadence;
    }

    internal static void Order(List<BenchItem> items,GearBag bag,Sort sort)
    {
        if(sort==Sort.Recent || items.Count<2)return;
        var fit=sort is Sort.Power or Sort.Hit?Equipped(bag):null;
        float Output(GearBag loadout,GearCopy gun)=>sort==Sort.Hit?
            WeaponShooting.Profile(loadout,gun).power:Dps(loadout,gun);
        float Value(BenchItem item)
        {
            if(sort==Sort.Rarity)return (int)item.Grade;
            if(sort==Sort.Level)return item.IsArmor?item.part.RequiredLevel:bag.RequiredLevel(item.gun);
            if(item.IsArmor)return item.part.Defense;
            var def=bag.library.Find(item.gun.id);
            if(def.IsWeapon)return Output(fit,item.gun);
            if(def.category!=GearKind.Module)return 0;
            // Keep a currently mounted attachment mounted for this ranking.
            var target=item.gun.mounted?fit:SoloMenu.WithAttachment(fit,item.gun);
            return Output(target,target.Current);
        }
        var keys=new (float value,int index)[items.Count];
        for(int i=0;i<items.Count;i++)keys[i]=(Value(items[i]),i);
        System.Array.Sort(keys,(a,b)=>a.value==b.value?a.index.CompareTo(b.index):b.value.CompareTo(a.value));
        var original=items.ToArray();
        for(int i=0;i<items.Count;i++)items[i]=original[keys[i].index];
    }
}

// Candidate chosen on demand, never during Update. Objective: sustained pilot
// output times effective HP. Damage and cadence bonuses multiply every gun by
// the same factor, so the primary and armor can be optimized independently.
internal sealed class GearAdvice
{
    internal readonly GearCopy primary;
    internal readonly ArmorCopy[] armor=new ArmorCopy[6];
    internal readonly GearBag.Effects before,after;
    internal readonly float dpsRatio, healthRatio;
    internal readonly int changes;
    readonly GearBag owner;
    readonly FrontierRole role;
    readonly int level,revision;
    readonly GearCopy replaceGun;
    readonly ArmorCopy[] replaceArmor=new ArmorCopy[6];

    internal GearAdvice(GearBag bag,GearBag view,int rank)
    {
        owner=bag;role=view.role;level=rank;revision=owner.outfitRevision;
        var equipped=GearListing.Equipped(view);
        primary=view.Current;
        float baseDps=GearListing.Dps(equipped,primary), best=baseDps;
        for(int i=0;i<owner.items.Count;i++)
        {
            var gun=view.items[i];
            if(!view.CanWield(gun) || gun==primary || view.RequiredLevel(gun)>rank)continue;
            float dps=GearListing.Dps(equipped,gun);
            if(dps>best){best=dps;primary=gun;replaceGun=owner.items[i];}
        }
        if(replaceGun!=null)changes++;
        before=view.Bonuses();
        after=BestArmor(view,rank,armor);
        for(int slot=0;slot<6;slot++)
        {
            var piece=armor[slot];
            if(piece==null || piece==view.Worn(slot))continue;
            replaceArmor[slot]=owner.Armor[view.Armor.IndexOf(piece)];
            changes++;
        }
        dpsRatio=best/baseDps*(after.damage/before.damage)*(before.reload/after.reload);
        healthRatio=(after.hp/before.hp)*(before.incoming/after.incoming);
    }

    sealed class State
    {
        internal State parent;
        internal ArmorCopy part;
        internal int changes;
        internal GearBag.Effects stats;
    }

    static GearBag.Effects BestArmor(GearBag bag,int rank,ArmorCopy[] choice)
    {
        // For each rarity and fitting effect in a slot, only the strongest
        // defense is needed. Prefer the already worn copy on an exact tie.
        var pieces=new ArmorCopy[6,18];
        var worn=new ArmorCopy[6];
        for(int i=0;i<6;i++)worn[i]=bag.Worn(i);
        foreach(var a in bag.Armor)
        {
            if(!bag.CanWear(a) || a.RequiredLevel>rank || (uint)a.type>=6 || (uint)a.grade>=6)continue;
            int k=3*a.grade+(a.work.Health>0?1:a.work.Interval<0?2:0);
            var prior=pieces[a.type,k];
            if(prior==null || a.Defense>prior.Defense || (a.Defense==prior.Defense && a==worn[a.type]))
                pieces[a.type,k]=a;
        }
        var plans=new Dictionary<int,State>{{0,new State{stats=GearBag.Effects.Neutral}}};
        for(int slot=0;slot<6;slot++)
        {
            // State = six grade counts plus counts of liners and servos. A
            // weaker defense with these same totals can never catch up later.
            var next=new Dictionary<int,State>();
            for(int k=0;k<18;k++)
            {
                var a=pieces[slot,k];
                if(a==null)continue;
                int key=GearBag.Effects.GradeBit(a.grade)+(k%3==1?1<<18:k%3==2?1<<21:0);
                foreach(var pair in plans)
                {
                    int id=pair.Key+key;
                    var stats=pair.Value.stats;
                    stats.Add(a);
                    int changed=pair.Value.changes+(a==worn[slot]?0:1);
                    if(!next.TryGetValue(id,out var state))next.Add(id,state=new State());
                    else if(stats.incoming>state.stats.incoming ||
                        (stats.incoming==state.stats.incoming && changed>=state.changes))continue;
                    state.stats=stats;state.changes=changed;state.part=a;state.parent=pair.Value;
                }
            }
            if(next.Count>0)plans=next;
        }
        State result=null;
        float best=0;
        var effects=GearBag.Effects.Neutral;
        foreach(var pair in plans)
        {
            var test=pair.Value.stats.Complete(pair.Key);
            float score=test.hp*test.damage/(test.incoming*test.reload);
            if(result!=null && (Mathf.Approximately(score,best)?pair.Value.changes>=result.changes:score<best))continue;
            result=pair.Value;best=score;effects=test;
        }
        for(var step=result;step?.part!=null;step=step.parent)choice[step.part.type]=step.part;
        return effects;
    }

    internal bool Apply(GearBag bag,int rank)
    {
        // Revalidate the whole proposal before touching any assignment mask.
        if(bag!=owner || rank!=level || revision!=bag.outfitRevision || changes==0)return false;
        foreach(var part in replaceArmor)
            if(part!=null && (!bag.Armor.Contains(part) || part.RequiredLevel>rank ||
                part.weight!=GearLibrary.ArmorClass(role)))return false;
        if(replaceGun!=null && !bag.FitWeapon(role,replaceGun,false,rank))return false;
        foreach(var part in replaceArmor)if(part!=null)bag.FitArmor(role,part,rank);
        return true;
    }
}
}
