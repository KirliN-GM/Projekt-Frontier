using System;
using UnityEngine;

public sealed partial class GearBag
{
    internal const int PresetCount=3;
    const int PilotCount=(int)FrontierRole.Heavy+1;
    // The original mask bits 0..4 always refer to the current loadout for each
    // role. Bits 5..19 park the inactive loadouts on the *same* owned copies.
    // The old save has no cursor and naturally opens as loadout A.
    [SerializeField] int[] activePresets;

    internal int ActivePreset
    {
        get
        {
            if(activePresets?.Length!=PilotCount)return 0;
            int index=activePresets[(int)role];
            return (uint)index<PresetCount ? index : 0;
        }
    }

    int ParkedBit(int index) => 1<<((index+1)*PilotCount+(int)role);

    internal struct PresetInfo
    {
        public GearCopy primary, secondary;
        public int armor, modules, required;
        public bool Empty=>primary==null && secondary==null && armor==0 && modules==0;
    }

    internal PresetInfo DescribePreset(int index)
    {
        if((uint)index>=PresetCount)throw new ArgumentOutOfRangeException(nameof(index));
        int mask=index==ActivePreset ? Bit : ParkedBit(index);
        var info=new PresetInfo();
        foreach(var g in items)
        {
            if(((g.mainMask|g.sideMask|g.moduleMask)&mask)==0)continue;
            if((g.mainMask&mask)!=0)info.primary=g;
            if((g.sideMask&mask)!=0)info.secondary=g;
            if((g.moduleMask&mask)!=0)info.modules++;
            info.required=Math.Max(info.required,RequiredLevel(g));
        }
        foreach(var part in Armor)
        {
            if((part.roles&mask)==0)continue;
            info.armor++;
            info.required=Math.Max(info.required,part.RequiredLevel);
        }
        return info;
    }

    // Before overwriting any mask, check that the entire requested loadout is
    // still allowed. Losing an uncommitted mission level must not bypass gates.
    internal bool SwitchPreset(int index,int level)
    {
        int current=ActivePreset;
        if((uint)index>=PresetCount || current==index || level<1)return false;
        var target=DescribePreset(index);
        bool seed=target.Empty;
        if((seed ? DescribePreset(current).required : target.required)>level)return false;

        Capture();
        int equipped=Bit, park=ParkedBit(current), recall=ParkedBit(index);
        int Rotate(int mask)
        {
            // An unused preset starts from the current kit. A configured one
            // restores its own copies, including intentionally empty slots.
            int updated=mask&~(equipped|park|recall);
            if((mask&equipped)!=0)updated|=park;
            if((mask&(seed?equipped:recall))!=0)updated|=equipped;
            return updated;
        }
        foreach(var g in items)
        {
            g.mainMask=Rotate(g.mainMask);
            g.sideMask=Rotate(g.sideMask);
            g.moduleMask=Rotate(g.moduleMask);
        }
        foreach(var part in Armor)part.roles=Rotate(part.roles);
        if(activePresets?.Length!=PilotCount)activePresets=new int[PilotCount];
        activePresets[(int)role]=index;
        Restore(level);
        return true;
    }
}
