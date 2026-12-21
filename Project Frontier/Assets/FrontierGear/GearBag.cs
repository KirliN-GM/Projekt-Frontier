using System;
using System.Collections.Generic;
using UnityEngine;

[Serializable]
public class GearCopy
{
    public string id;
    public Grade grade;
    public int stars;
    public bool mounted, favorite;
    public int mainMask, sideMask, moduleMask;
    public ArmoryWork work;
}

[Serializable]
public sealed partial class GearBag
{
    internal const string Key = "Frontier_gear_v1";
    public List<GearCopy> items = new();
    public int active;
    public FrontierRole role;
    [NonSerialized] public GearLibrary library;
    public GearCopy Current => items[active];
    public GearDefinition Definition => library.Find(Current.id);

    public static GearBag Load(GearLibrary library) =>
        Read(library,PlayerPrefs.GetString(Key,""));

    internal static GearBag Read(GearLibrary library,string json)
    {
        var bag=string.IsNullOrEmpty(json)?new GearBag():JsonUtility.FromJson<GearBag>(json);
        bag.library=library;
        bag.items??=new List<GearCopy>();
        if(!Enum.IsDefined(typeof(FrontierRole),bag.role))bag.role=FrontierRole.Scout;
        if(bag.items.Count==0)bag.Add(GearLibrary.Starter(bag.role),Grade.Common);
        // Very old saves used the active index and mounted flags before masks.
        if(bag.active>=0 && bag.active<bag.items.Count && !bag.items.Exists(g=>(g.mainMask&bag.Bit)!=0))
            bag.Capture();
        return bag;
    }

    // Before the merge, all campaign pilots used bit 4. A returning Scout
    // inherits that kit; keep their former primary as a spare if possible.
    internal void MergeLoadouts(bool heavy,bool hadCampaign,string[] former)
    {
        if(former!=null)
        {
            for(int i=0;i<4;i++)
            {
                int bit=1<<i;
                if(string.IsNullOrEmpty(former[i]) || items.Exists(g=>(g.mainMask&bit)!=0))continue;
                var old=JsonUtility.FromJson<GearCopy>(former[i]);
                if(old==null)continue;
                var match=items.Find(g=>g.id==old.id && g.grade==old.grade && g.stars==old.stars);
                if(match!=null)match.mainMask|=bit;
            }
        }
        const int scout=1<<(int)FrontierRole.Scout, legacy=1<<(int)FrontierRole.Heavy;
        var main=items.Find(g=>(g.mainMask&legacy)!=0);
        if(heavy){role=FrontierRole.Heavy;return;}
        if(!hadCampaign && main==null && !Armor.Exists(p=>(p.roles&legacy)!=0))return;
        role=FrontierRole.Scout;
        var previous=items.Find(g=>(g.mainMask&scout)!=0);
        if(main!=null)
        {
            foreach(var g in items)g.mainMask&=~scout;
            main.mainMask|=scout;
            main.sideMask&=~scout;
            var secondary=items.Find(g=>g!=main && (g.sideMask&legacy)!=0);
            if(secondary!=null)
            {
                foreach(var g in items)g.sideMask&=~scout;
                secondary.sideMask|=scout;
            }
            else if(previous!=null && previous!=main && Side==null)previous.sideMask|=scout;
        }
        foreach(var part in Armor)
        {
            if((part.roles&legacy)==0)continue;
            var old=Worn(part.type);
            if(old!=null)old.roles&=~scout;
            part.roles|=scout;
        }
        foreach(var g in items)
        {
            if((g.moduleMask&legacy)==0 || library.Find(g.id)==null)continue;
            var slot=library.Find(g.id).slot;
            foreach(var old in items)
                if((old.moduleMask&scout)!=0 && library.Find(old.id)?.slot==slot)old.moduleMask&=~scout;
            g.moduleMask|=scout;
        }
    }

    public void Save()
    {
        Capture();
        PlayerPrefs.SetString(Key,JsonUtility.ToJson(this));
        PlayerPrefs.Save();
    }

    public GearCopy Add(string id,Grade grade)
    {
        if(library.Find(id)==null || !Enum.IsDefined(typeof(Grade),grade)) return null;
        var item=new GearCopy{id=id,grade=grade,stars=grade>=Grade.Epic ? 1 : 0};
        items.Add(item);
        return item;
    }

    public void Select(GearCopy item,int level)
    {
        if(!items.Contains(item))return;
        var def=library.Find(item.id);
        if(RequiredLevel(item)>level)return;
        if(def.IsWeapon) Assign(item,false,level);
        else if(def.category==GearKind.Module)
        {
            bool attach=!item.mounted;
            foreach(var other in items)
                if(other.mounted && library.Find(other.id).slot==def.slot) other.mounted=false;
            item.mounted=attach;
            Capture();
        }
    }

    public GearCopy Duplicate(GearCopy item)
    {
        if(!items.Contains(item) || item.grade<Grade.Epic ||
            item.stars<1 || item.stars>=5)return null;
        return items.Find(b=>b!=item && !b.favorite && !b.work.Modified && b.mainMask==0 && b.sideMask==0 && b.moduleMask==0 && b.id==item.id && b.grade==item.grade && b.stars==item.stars);
    }

    public bool Merge(GearCopy item)
    {
        var other=Duplicate(item);
        if(other==null)return false;
        var equipped=Current;
        items.Remove(other);
        item.stars++;
        active=items.IndexOf(equipped==other ? item : equipped);
        return true;
    }

    public GearStats Stats(GearCopy item)
    {
        var def=library.Find(item.id);
        var s=def.stats;
        s.rate*=GearLibrary.RateScale(def.category);
        s.damage*=1+.08f*(int)item.grade+.1f*Math.Max(0,item.stars-1);
        s.damage*=item.work.Power;
        s.rate*=item.work.Rate;
        foreach(var mod in items)
        {
            if(!mod.mounted)continue;
            float bonus=.05f+.01f*(int)mod.grade+.01f*Math.Max(0,mod.stars-1);
            switch(library.Find(mod.id).slot)
            {
                case GearSlot.Barrel: s.range*=1+bonus;break;
                case GearSlot.Magazine: s.capacity+=Mathf.CeilToInt(s.capacity*bonus*2);break;
                case GearSlot.Stock: case GearSlot.Grip: s.reload*=1-bonus;break;
                case GearSlot.Rail: s.rate*=1+bonus;break;
                case GearSlot.Silencer: case GearSlot.Light: s.damage*=1+bonus;break;
                default: s.accuracy+=(100-s.accuracy)*bonus*2; s.range*=1+bonus*.5f;break;
            }
        }
        var armor=Bonuses();
        s.damage*=armor.damage;
        s.reload*=armor.reload;
        return s;
    }

}
