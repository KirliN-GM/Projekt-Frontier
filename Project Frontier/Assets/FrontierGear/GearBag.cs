using System;
using System.Collections.Generic;
using UnityEngine;

[Serializable]
public class GearCopy
{
    public string id;
    public Grade grade;
    public int stars;
    public bool mounted;
}

[Serializable]
public sealed class GearBag
{
    const string Key = "Frontier_gear_v1";
    public List<GearCopy> items = new();
    public int active;
    public FrontierRole role;
    [NonSerialized] public GearLibrary library;
    public GearCopy Current => items[active];
    public GearDefinition Definition => library.Find(Current.id);

    public static GearBag Load(GearLibrary library)
    {
        string json=PlayerPrefs.GetString(Key,"");
        GearBag bag=string.IsNullOrEmpty(json)?new GearBag():JsonUtility.FromJson<GearBag>(json);
        bag.library=library;
        if(bag.items.Count==0) bag.Add(GearLibrary.Starter(bag.role),Grade.Common);
        return bag;
    }

    public void Save()
    {
        PlayerPrefs.SetString(Key,JsonUtility.ToJson(this));
        PlayerPrefs.Save();
    }

    public GearCopy Add(string id,Grade grade)
    {
        if(library.Find(id)==null || !Enum.IsDefined(typeof(Grade),grade)) return null;
        var item=new GearCopy{id=id,grade=grade,stars=grade>=Grade.Epic && library.Find(id).IsWeapon ? 1 : 0};
        items.Add(item);
        return item;
    }

    public void Select(GearCopy item,int level)
    {
        if(!items.Contains(item))return;
        var def=library.Find(item.id);
        if(def.level>level)return;
        if(def.IsWeapon) active=items.IndexOf(item);
        else if(def.category==GearKind.Module)
        {
            bool attach=!item.mounted;
            foreach(var other in items)
                if(other.mounted && library.Find(other.id).slot==def.slot) other.mounted=false;
            item.mounted=attach;
        }
    }

    public GearCopy Duplicate(GearCopy item)
    {
        if(!items.Contains(item) || !library.Find(item.id).IsWeapon || item.grade<Grade.Epic ||
            item.stars<1 || item.stars>=5)return null;
        return items.Find(b=>b!=item && b.id==item.id && b.grade==item.grade && b.stars==item.stars);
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
        var s=library.Find(item.id).stats;
        s.damage*=1+.08f*(int)item.grade+.1f*Math.Max(0,item.stars-1);
        foreach(var mod in items)
        {
            if(!mod.mounted)continue;
            float bonus=.05f+.01f*(int)mod.grade;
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
        return s;
    }

}
