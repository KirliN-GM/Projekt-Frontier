namespace Frontier.Campaign
{
using UnityEngine;

internal enum BenchAction { Improve, Fit, Paint }

internal readonly struct BenchItem
{
    internal readonly GearCopy gun;
    internal readonly ArmorCopy part;
    internal BenchItem(GearCopy gun) { this.gun=gun;part=null; }
    internal BenchItem(ArmorCopy part) { this.part=part;gun=null; }
    internal bool IsArmor => part!=null;
    internal bool Favorite => IsArmor?part.favorite:gun.favorite;
    internal ArmoryWork Work => IsArmor?part.work:gun.work;
    internal Grade Grade => IsArmor?(Grade)part.grade:gun.grade;
    internal string Name => IsArmor?part.Name:gun.id;
    internal int Stars => IsArmor?part.stars:gun.stars;
    internal bool Equipped(GearBag bag) => IsArmor?bag.Worn(part.type)==part:bag.Current==gun || bag.Side==gun;

    // Include the quoted previous value in the order. Replaying a button event
    // cannot buy another rank or replace a recently fitted accessory.
    internal bool Apply(GearBag bag,BenchAction action,int expected,int desired)
    {
        if(bag?.stock==null || (IsArmor ? !bag.Armor.Contains(part) :
            gun==null || !bag.items.Contains(gun) || bag.library.Find(gun.id)?.IsWeapon!=true))return false;
        int level=Outpost.Level(bag.stock,Facility.Armory);
        if(level<ArmoryBench.Required(action,desired))return false;
        var work=Work;
        if(expected==desired || expected!=ArmoryBench.Value(work,action))return false;
        switch(action)
        {
            case BenchAction.Improve:
                if(desired!=expected+1)return false;
                work.rank=desired;
                break;
            case BenchAction.Fit: work.fitting=desired; break;
            case BenchAction.Paint: work.livery=desired; break;
            default:return false;
        }
        int cost=ArmoryBench.Price(action,desired);
        if(cost>0 && !Outpost.Spend(bag.stock,cost))return false;
        if(IsArmor)part.work=work;
        else gun.work=work;
        return true;
    }
}

internal static class ArmoryBench
{
    internal static int Value(ArmoryWork work,BenchAction action) => action switch {
        BenchAction.Improve=>work.rank, BenchAction.Fit=>work.fitting, _=>work.livery
    };
    internal static int Required(BenchAction action,int desired) => action switch {
        BenchAction.Improve when desired>=1 && desired<=ArmoryWork.Limit => desired,
        BenchAction.Fit when (uint)desired<=3 => desired switch {2=>3,3=>6,_=>1},
        BenchAction.Paint when (uint)desired<=5 => Mathf.Max(1,(desired-1)*4),
        _=>int.MaxValue
    };
    internal static int Price(BenchAction action,int desired) => action switch {
        BenchAction.Improve=>1+desired*2, BenchAction.Fit when desired>0=>3+2*desired, _=>0
    };
    internal static Color32 Paint(int index) => index switch {
        1=>new Color32(42,199,210,255), 2=>new Color32(250,110,38,255),
        3=>new Color32(168,195,84,255), 4=>new Color32(161,110,224,255),
        5=>new Color32(238,207,110,255), _=>new Color32(174,184,199,255)
    };
}

#if UNITY_EDITOR
public sealed partial class SoloMenu
{
    internal static void VerifyArmory()
    {
        static void Check(bool success,string operation)
        {
            if(!success)throw new System.InvalidOperationException("Frontier / Armory / "+operation);
        }
        var library=Resources.Load<GearLibrary>("GearLibrary");
        var bag=GearBag.Read(library,"");
        var stock=bag.stock=new BaseStock();
        stock.settlement=new Outpost{levels=new[]{20,20,0,20,20,20}};
        stock.PrepareArmor();
        var helmet=new ArmorCopy(0,0,ArmorWeight.Light);
        stock.outfits.Add(helmet);
        stock.armorPieces[0]=stock.armor[0]=1;
        bag.Wear(helmet,1);
        var gun=new BenchItem(bag.Current);
        var armor=new BenchItem(helmet);
        var basis=bag.Stats(gun.gun);
        var original=bag.Bonuses();
        const BenchAction upgrade=BenchAction.Improve,fit=BenchAction.Fit,paint=BenchAction.Paint;
        Check(!gun.Apply(bag,paint,0,1),"building required for free colors");
        stock.settlement.levels[2]=1;
        Check(!armor.Apply(bag,upgrade,0,1) && !armor.Work.Modified,"insufficient materials");
        stock.EnsureSlots();
        stock.quantities[0]=stock.materials[0]=1000;
        Check(gun.Apply(bag,upgrade,0,1) && !gun.Apply(bag,upgrade,0,1) &&
            !gun.Apply(bag,upgrade,1,2) && !gun.Apply(bag,fit,0,2) &&
            !armor.Apply(bag,paint,0,2) && stock.TotalMaterials==997,"prices and level gates");
        stock.settlement.levels[2]=20;
        for(int i=1;i<=ArmoryWork.Limit;i++)
        {
            if(i>1)Check(gun.Apply(bag,upgrade,i-1,i),"weapon rank "+i);
            Check(armor.Apply(bag,upgrade,i-1,i),"armor rank "+i);
        }
        Check(!gun.Apply(bag,upgrade,20,21) && !armor.Apply(bag,upgrade,20,21) &&
            stock.TotalMaterials==120 && bag.Stats(gun.gun).damage>basis.damage &&
            bag.Bonuses().incoming<original.incoming,"limits and bonuses");
        Check(armor.Apply(bag,fit,0,2) && bag.Bonuses().hp>original.hp &&
            gun.Apply(bag,fit,0,2) && bag.Stats(gun.gun).rate>basis.rate,"accessories");
        Check(armor.Apply(bag,fit,2,3) && Mathf.Approximately(bag.Bonuses().hp,original.hp) &&
            bag.Bonuses().reload<original.reload && stock.TotalMaterials==97,"replacement");
        Check(gun.Apply(bag,paint,0,5) && armor.Apply(bag,paint,0,3) &&
            !gun.Apply(bag,paint,5,6) && stock.TotalMaterials==97,"finishes");
        var duplicate=bag.Add(gun.gun.id,gun.gun.grade);
        Check(!duplicate.work.Modified,"independent copies");
        bag.Capture();
        var restored=GearBag.Read(library,JsonUtility.ToJson(bag));
        restored.stock=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(stock));
        restored.Restore(1);
        Check(restored.Current.work.rank==20 && restored.Current.work.fitting==2 &&
            restored.Current.work.livery==5 && restored.Worn(0).work.livery==3 &&
            restored.Worn(0).work.rank==20 && restored.Worn(0).work.fitting==3,"save and restore");
        Debug.Log("Frontier / Armory / OK / 40 upgrades, gates, bonuses, accessories, finishes, copies, save");
    }
}
#endif
}
