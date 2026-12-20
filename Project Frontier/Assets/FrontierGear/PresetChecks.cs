#if UNITY_EDITOR
using System;
using UnityEngine;

public sealed partial class GearBag
{
    // Use only transient objects. The player's inventory and PlayerPrefs remain untouched.
    internal static void VerifyPresets()
    {
        static void Expect(bool ok,string part)
        {
            if(!ok)throw new InvalidOperationException("Frontier / Presets / "+part);
        }
        var lib=Resources.Load<GearLibrary>("GearLibrary");
        var mod=Array.Find(lib.entries,e=>e.category==GearKind.Module);
        var kinds=new[]{GearKind.Sniper,GearKind.Rifle,GearKind.SMG,GearKind.Heavy,GearKind.Heavy};
        var weights=new[]{ArmorWeight.Light,ArmorWeight.Medium,ArmorWeight.Light,ArmorWeight.Heavy,ArmorWeight.Heavy};
        for(int p=0;p<PilotCount;p++)
        {
            var pilot=(FrontierRole)p;
            var test=Read(lib,"");
            test.role=pilot;
            test.Restore(1);
            var first=test.Current;
            Expect(test.Definition.category==kinds[p] && test.RequiredLevel(first)==1 &&
                GearLibrary.Playable(kinds[p]),"legal starter "+p);
            foreach(var entry in lib.entries)
            {
                if(!entry.IsWeapon)continue;
                var copy=test.Add(entry.id,Grade.Common);
                var stats=test.Stats(copy);
                float rate=entry.category==GearKind.SMG?.75f:entry.category==GearKind.Rifle?.8f:1f;
                Expect(Mathf.Approximately(stats.rate,entry.stats.rate*rate),"rate "+entry.id);
                if(entry.category==kinds[p] || (pilot==FrontierRole.Heavy && entry.category==GearKind.Laser))
                {
                    test.Assign(copy,true,100);
                    Expect(test.Side==copy,"legal secondary "+p+"/"+entry.id);
                    test.Assign(copy,false,100);
                    Expect(test.Current==copy,"legal primary "+p+"/"+entry.id);
                    test.Assign(first,false,100);
                    test.Assign(null,true,100);
                    continue;
                }
                test.Assign(copy,true,100);
                test.Select(copy,100);
                Expect(test.Current==first && test.Side==null,"specialization "+p+"/"+entry.id);
            }
            foreach(ArmorWeight weight in Enum.GetValues(typeof(ArmorWeight)))
            {
                var part=new ArmorCopy(0,0,weight);
                test.Armor.Add(part);
                test.Wear(part,1);
                Expect((test.Worn(0)==part)==(weight==weights[p]),"armor "+p+"/"+weight);
            }
            // Incompatible parked weapons must not block recall of valid modules.
            int mask=test.ParkedBit(1);
            var wrong=test.Add("Aurora",Grade.Mythic);
            wrong.mainMask=mask;
            var valid=test.Add(mod.id,Grade.Common);
            valid.moduleMask=mask;
            test.Restore(100);
            Expect(test.SwitchPreset(1,100) && test.Current==first && test.Side==null &&
                valid.mounted && test.items.Contains(wrong) && wrong.mainMask==0,"legacy preset "+p);
        }
        var titan=Read(lib,"{\"role\":4,\"active\":0,\"items\":[{\"id\":\"Spectra\"}]}");
        titan.Restore(1);
        Expect(titan.Current.id=="Cyclone" && titan.Side?.id=="Spectra","Titan replaces old default");
        var previous=titan.Side;
        titan.Assign(previous,false,1);
        titan.Restore(1);
        Expect(titan.Current==previous && titan.Side?.id=="Cyclone" && titan.items.Count==2,"Titan retains custom selection");
        var stored=Read(lib,"{\"role\":4,\"active\":0,\"items\":[{\"id\":\"Spectra\",\"work\":{\"rank\":3}}]}");
        stored.Restore(1);
        Expect(stored.Current.id=="Spectra" && stored.Current.work.rank==3 && stored.items.Count==2,"preserve modified starter");
        Debug.Log("Frontier / Specialization / OK / 5 starters, weapon and armor gates, parked loadouts, SMG and rifle cadence");
        var legacy=Read(lib,"{\"role\":1,\"active\":1,\"items\":[{\"id\":\"Juno\"},{\"id\":\"Vektor\"}]}");
        legacy.Restore(100);
        legacy.Assign(legacy.items[0],true,100);
        var optic=legacy.Add(mod.id,Grade.Common);
        legacy.Select(optic,100);
        var hood=new ArmorCopy(0,0);
        legacy.Armor.Add(hood);
        legacy.Wear(hood,100);
        Expect(legacy.ActivePreset==0 && legacy.Current.id=="Vektor","existing kit opens as A");
        Expect(legacy.SwitchPreset(1,100) && legacy.Current.id=="Vektor" && legacy.Side.id=="Juno" &&
            legacy.Worn(0)==hood && optic.mounted && legacy.items.Count==3,"seed kit B");
        legacy.Select(optic,100);
        legacy.Assign(null,true,100);
        legacy.Wear(hood,100);
        Expect(legacy.SwitchPreset(0,100) && legacy.Worn(0)==hood && optic.mounted && legacy.Side.id=="Juno",
            "A independent of B");
        Expect(legacy.SwitchPreset(1,100) && legacy.Worn(0)==null && !optic.mounted && legacy.Side==null,
            "empty slots stay empty");

        // Deliberately use visually identical copies. Matching by definition,
        // grade or stars instead of preserving identity would fail this test.
        var bag=Read(lib,"");
        var primary=new int[PilotCount,PresetCount];
        var secondary=new int[PilotCount,PresetCount];
        var module=new int[PilotCount,PresetCount];
        var plate=new int[PilotCount,PresetCount];
        for(int p=0;p<PilotCount;p++)
        {
            bag.role=(FrontierRole)p;
            bag.Restore(100);
            for(int i=0;i<PresetCount;i++)
            {
                if(i!=0)Expect(bag.SwitchPreset(i,100),"create preset");
                var gun=bag.Add(GearLibrary.Starter(bag.role),Grade.Epic);
                var side=bag.Add(GearLibrary.Starter(bag.role),Grade.Epic);
                var accessory=bag.Add(mod.id,Grade.Epic);
                var armor=new ArmorCopy(1,3,GearLibrary.ArmorClass(bag.role));
                bag.Armor.Add(armor);
                bag.Assign(gun,false,100);
                bag.Assign(side,true,100);
                bag.Select(accessory,100);
                bag.Wear(armor,100);
                primary[p,i]=bag.items.IndexOf(gun);
                secondary[p,i]=bag.items.IndexOf(side);
                module[p,i]=bag.items.IndexOf(accessory);
                plate[p,i]=bag.Armor.IndexOf(armor);
            }
            if(p%PresetCount!=bag.ActivePreset)Expect(bag.SwitchPreset(p%PresetCount,100),"initial cursor");
        }
        int count=bag.items.Count;
        var saved=Read(lib,JsonUtility.ToJson(bag));
        saved.stock=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(bag.stock));
        for(int p=0;p<PilotCount;p++)
        {
            saved.role=(FrontierRole)p;
            saved.Restore(100);
            Expect(saved.ActivePreset==p%PresetCount,"class cursor");
            int next=(saved.ActivePreset+1)%PresetCount;
            Expect(!saved.SwitchPreset(next,1) && saved.ActivePreset==p%PresetCount,"level gate");
            for(int n=0;n<PresetCount;n++)
            {
                int i=(saved.ActivePreset+1)%PresetCount;
                Expect(saved.SwitchPreset(i,100),"recall");
                var kit=saved.DescribePreset(i);
                Expect(saved.Current==saved.items[primary[p,i]] && saved.Side==saved.items[secondary[p,i]] &&
                    saved.items[module[p,i]].mounted && saved.Worn(1)==saved.Armor[plate[p,i]] &&
                    kit.armor==1 && kit.modules==1 && saved.items.FindAll(g=>g.mounted).Count==1,
                    "identity "+p+"/"+i);
            }
        }
        Expect(saved.items.Count==count && saved.Armor.Count==PilotCount*PresetCount,"no duplicated copies");
        Expect(saved.Duplicate(saved.Current)==null && saved.Duplicate(saved.Side)==null &&
            saved.Duplicate(saved.items[module[0,0]])==null && saved.Spare(saved.Worn(1))==null,
            "inactive copies protected from fusion");
        var spare=saved.Add(saved.Current.id,Grade.Epic);
        Expect(saved.Duplicate(saved.Current)==spare && saved.Merge(saved.Current) && saved.items.Count==count,
            "only consume unassigned duplicate");
        var original=UnityEngine.Random.state;
        try
        {
            UnityEngine.Random.InitState(171226);
            bool solo=false, triple=false;
            void CheckDrops(int map,int level,int threat,int chance,int tries)
            {
                var rewards=Read(lib,"");
                int won=0;
                for(int test=0;test<tries;test++)
                {
                    int before=rewards.items.Count;
                    var chest=new RoundChest(rewards,map,level,threat);
                    Expect(chest.moduleChance==chance && chest.weaponChance==30+LootRules.GearBonus(threat) &&
                        chest.armorChance==40+LootRules.GearBonus(threat),"slot odds");
                    Expect(rewards.items.Count==before+(chest.weapon!=null?1:0)+(chest.module!=null?1:0),"single deposit");
                    if(chest.module==null)continue;
                    won++;
                    var copy=chest.module;
                    Expect(map>=2 && lib.Find(copy.id).category==GearKind.Module && rewards.RequiredLevel(copy)<=level &&
                        copy.grade==chest.grade && LootRules.Allowed(copy.grade,map,level) && !copy.mounted &&
                        rewards.items.Contains(copy),"eligible module");
                    solo|=chest.weapon==null && chest.armorType<0;
                    triple|=chest.weapon!=null && chest.armorType>=0;
                }
                Expect(chance==0?won==0:won>0 && won<tries,"module samples on "+map);
            }
            CheckDrops(1,100,10000,0,24);
            CheckDrops(2,1,0,8,192);
            CheckDrops(10,10,8,11,192);
            CheckDrops(18,35,10000,15,384);
            Expect(solo && triple,"independent module slot");
        }
        finally { UnityEngine.Random.state=original; }
        Debug.Log("Frontier / Presets / OK / 5 classes x 3 kits, old saves, identity, level gate, fusion, independent modules");
    }
}
#endif
