using System.Collections.Generic;

// A fitting room never calls SelectRole, so it cannot clear an active ability,
// grant starter copies, or change which class earns the current round's XP.
public sealed partial class GearBag
{
    internal GearBag FittingRoom(FrontierRole pilot,int level)
    {
        if(pilot==role)return this;
        var copy=new GearBag {
            role=pilot, library=library, items=new List<GearCopy>(items.Count+1),
            stock=new BaseStock { outfits=new List<ArmorCopy>(Armor.Count), armorPieces=new int[36] }
        };
        foreach(var g in items)
            copy.items.Add(new GearCopy { id=g.id,grade=g.grade,stars=g.stars,work=g.work,favorite=g.favorite,
                mainMask=g.mainMask,sideMask=g.sideMask,moduleMask=g.moduleMask });
        foreach(var piece in Armor)
            copy.stock.outfits.Add(new ArmorCopy(piece.type,piece.grade,piece.weight) {
                roles=piece.roles, work=piece.work, stars=piece.stars, favorite=piece.favorite
            });
        copy.Restore(level);
        return copy;
    }

    // Only alter the bit for this class. Parked presets, the running gun,
    // attached modules and the current player's health stay untouched.
    internal bool FitWeapon(FrontierRole pilot,GearCopy owned,bool secondary,int level)
    {
        int index=items.IndexOf(owned);
        if((uint)pilot>=PilotCount || index<0 || !GearLibrary.CanWield(pilot,library.Find(owned.id)?.category)
            || RequiredLevel(owned)>level)return false;
        var fit=FittingRoom(pilot,level);
        var item=fit.items[index];
        if(item==fit.Current || (secondary && fit.active>=items.Count))return false;
        bool clear=secondary && item==fit.Side;
        fit.Assign(clear?null:item,secondary,level);
        if(fit==this)return true;
        int bit=fit.Bit;
        for(int i=0;i<items.Count;i++)
        {
            var g=items[i];
            g.mainMask=(g.mainMask&~bit)|(fit.items[i].mainMask&bit);
            g.sideMask=(g.sideMask&~bit)|(fit.items[i].sideMask&bit);
        }
        outfitRevision++;
        return true;
    }

    internal bool FitArmor(FrontierRole pilot,ArmorCopy owned,int level)
    {
        if((uint)pilot>=PilotCount || owned==null || !Armor.Contains(owned) ||
            owned.weight!=GearLibrary.ArmorClass(pilot) || owned.RequiredLevel>level)return false;
        if(pilot==role){Wear(owned,level);return true;}
        int bit=1<<(int)pilot;
        bool remove=(owned.roles&bit)!=0;
        foreach(var other in Armor)if(other.type==owned.type)other.roles&=~bit;
        if(!remove)owned.roles|=bit;
        outfitRevision++;
        return true;
    }
}
