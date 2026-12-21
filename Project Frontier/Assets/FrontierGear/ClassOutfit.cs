using UnityEngine;
using System;
using System.Collections.Generic;

[Serializable]
public sealed class ArmorCopy
{
    public int type,grade,stars,roles;
    public bool favorite;
    public ArmorWeight weight;
    public ArmoryWork work;
    public ArmorCopy(int type,int grade,ArmorWeight weight=ArmorWeight.Medium)
    {
        this.type=type;this.weight=weight;this.grade=grade;stars=grade>=3?1:0;
    }
    public int RequiredLevel=>LootRules.MinimumLevel((Grade)grade);
    public string Name=>LootRules.ArmorPiece(type,grade,weight);
    float WeightModifier=>weight==ArmorWeight.Light?-1:weight==ArmorWeight.Heavy?1:0;
    public float ReloadPercent=>WeightModifier+work.Interval;
    public float Defense=>1+.5f*WeightModifier+.5f*grade+.5f*Math.Max(0,stars-1)+work.Defense;
}

public sealed partial class GearBag
{
    [NonSerialized] public BaseStock stock;
    [NonSerialized] internal int outfitRevision;
    // Persisted bit numbers match FrontierRole. Bit 4 now belongs to Heavy.
    int Bit => 1<<(int)role;
    public bool CanWield(GearCopy gun) => gun!=null && GearLibrary.CanWield(role,library.Find(gun.id)?.category);
    public bool CanWear(ArmorCopy part) => part!=null && part.weight==GearLibrary.ArmorClass(role);
    public GearCopy Side=>items.Find(x=>(x.sideMask&Bit)!=0 && CanWield(x));

    // Remove incompatible assignments from active and parked kits without
    // deleting the underlying copies, mods, workshop work or spare armor.
    static int KitMask(FrontierRole pilot)
    {
        int mask=1<<(int)pilot;
        for(int i=1;i<=PresetCount;i++)mask|=1<<(i*PilotCount+(int)pilot);
        return mask;
    }
    void RepairLoadouts()
    {
        foreach(var g in items)
        {
            if((g.mainMask|g.sideMask)==0)continue;
            var kind=library.Find(g.id)?.category;
            int allowed=0;
            for(int i=0;i<PilotCount;i++)
                if(GearLibrary.CanWield((FrontierRole)i,kind))allowed|=KitMask((FrontierRole)i);
            g.mainMask&=allowed;
            g.sideMask&=allowed&~g.mainMask;
        }
        foreach(var part in Armor)
        {
            if(part.roles==0)continue;
            int allowed=0;
            for(int i=0;i<PilotCount;i++)
                if(GearLibrary.ArmorClass((FrontierRole)i)==part.weight)allowed|=KitMask((FrontierRole)i);
            part.roles&=allowed;
        }
    }
    public void Capture()
    {
        outfitRevision++;
        for(int i=0;i<items.Count;i++)
        {
            var g=items[i];
            g.mainMask=(g.mainMask&~Bit)|(i==active?Bit:0);
            g.moduleMask=(g.moduleMask&~Bit)|(g.mounted?Bit:0);
            if(i==active)g.sideMask&=~Bit;
        }
    }

    public int RequiredLevel(GearCopy item)
    {
        var def=item==null?null:library.Find(item.id);
        return def==null ? int.MaxValue : Math.Max(def.level,LootRules.MinimumLevel(item.grade));
    }

    // Validate only this outfit. The five roles share ownership of each copy.
    public void Restore(int level)
    {
        RepairLoadouts();
        bool Usable(GearCopy g) => RequiredLevel(g)<=level && CanWield(g);
        var main=items.Find(x=>(x.mainMask&Bit)!=0 && Usable(x));
        var starter=GearLibrary.Starter(role);
        main??=items.Find(g=>(g.sideMask&Bit)!=0 && Usable(g));
        // Legacy Heavy kits retain customized guns. Supply the new starter
        // once, replacing only the former default, never a modified preset.
        if(main==null || role==FrontierRole.Heavy)
        {
            var basic=items.Find(g=>g.id==starter && g.grade==Grade.Common);
            if(basic==null)
            {
                var pending=stock?.cargo?.items;
                basic=pending?.Find(g=>g.id==starter && g.grade==Grade.Common);
                if(basic!=null){pending.Remove(basic);items.Add(basic);}
                else basic=Add(starter,Grade.Common);
                if(main!=null && main.id=="Spectra" && main.grade==Grade.Common && main.stars==0 && !main.work.Modified && Side==null)
                {
                    main.sideMask|=Bit;
                    main=basic;
                }
            }
            main??=basic;
        }
        active=items.IndexOf(main);
        foreach(var g in items){
            if((g.sideMask&Bit)!=0 && !Usable(g))g.sideMask&=~Bit;
            g.mounted=(g.moduleMask&Bit)!=0 && RequiredLevel(g)<=level && library.Find(g.id).category==GearKind.Module;
        }
        foreach(var part in Armor)
            if((part.roles&Bit)!=0 && part.RequiredLevel>level)part.roles&=~Bit;
        Capture();
    }

    public void Assign(GearCopy g,bool secondary,int level)
    {
        if(g==null && secondary){var side=Side;if(side!=null){side.sideMask&=~Bit;Capture();}return;}
        if(!items.Contains(g) || RequiredLevel(g)>level || !CanWield(g))return;
        if(secondary){
            if(g==Current)return;
            if(Side!=null)Side.sideMask&=~Bit;
            g.sideMask|=Bit;
        }else{
            if(g==Side)Current.sideMask|=Bit;
            active=items.IndexOf(g);
        }
        Capture();
    }

    public List<ArmorCopy> Armor {
        get { stock??=new BaseStock();stock.PrepareArmor();return stock.outfits; }
    }
    public ArmorCopy Worn(int slot)=>Armor.Find(a=>a.type==slot && (a.roles&Bit)!=0 && CanWear(a));
    public void Wear(ArmorCopy part,int level)
    {
        if(!CanWear(part) || !Armor.Contains(part) || part.RequiredLevel>level)return;
        var old=Worn(part.type);
        if(old!=null)old.roles&=~Bit;
        if(old!=part)part.roles|=Bit;
        outfitRevision++;
    }
    public ArmorCopy Spare(ArmorCopy item)=>item!=null && Armor.Contains(item) && item.grade>=3 && item.stars>=1 && item.stars<5 ?
        Armor.Find(x=>x!=item && !x.favorite && !x.work.Modified && x.roles==0 && x.type==item.type && x.weight==item.weight && x.grade==item.grade && x.stars==item.stars):null;
    public bool Upgrade(ArmorCopy item)
    {
        var spare=Spare(item);
        if(spare==null)return false;
        Armor.Remove(spare);
        stock.armorPieces[item.type*6+item.grade]--;
        stock.armor[item.grade]--;
        item.stars++;
        return true;
    }
    public struct Effects
    {
        public float hp,incoming,damage,reload;
        public int pairs,fours,sixes;
        internal static Effects Neutral=>new Effects{hp=1,incoming=1,damage=1,reload=1};
        // Three bits per rarity are enough for the six slots. The advisor
        // and the live outfit must evaluate the very same set thresholds.
        internal static int GradeBit(int grade)=>1<<(3*grade);
        internal void Add(ArmorCopy item)
        {
            incoming-=item.Defense*.01f;
            hp+=item.work.Health;
            reload+=item.ReloadPercent*.01f;
        }
        internal Effects Complete(int tiers)
        {
            var result=this;
            for(int grade=0;grade<6;grade++)
            {
                int count=(tiers>>(3*grade))&7;
                if(count>=2){result.hp+=.05f;result.pairs++;}
                if(count>=4){result.incoming*=.95f;result.fours++;}
                if(count>=6){result.damage+=.10f;result.sixes++;}
            }
            return result;
        }
    }
    public Effects Bonuses(ArmorCopy preview=null)
    {
        var effect=Effects.Neutral;
        int tiers=0;
        for(int i=0;i<6;i++){
            var item=Worn(i);
            if(CanWear(preview) && preview.type==i)item=item==preview?null:preview;
            if(item==null)continue;
            effect.Add(item);
            tiers+=Effects.GradeBit(item.grade);
        }
        return effect.Complete(tiers);
    }
}
