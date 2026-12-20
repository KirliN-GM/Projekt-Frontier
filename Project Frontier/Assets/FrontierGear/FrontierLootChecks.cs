#if UNITY_EDITOR
using UnityEditor;
using UnityEngine;
using Campaign = Frontier.Campaign;

// Editor-only regression test. No session objects, PlayerPrefs or saves are modified.
internal static class FrontierLootChecks
{
    [MenuItem("Frontier/Test łupów")]
    static void Check()
    {
        static void Expect(bool ok,string detail)
        {
            if(!ok)throw new System.InvalidOperationException("Frontier / Test łupów / "+detail);
        }
        var state=Random.state;
        try
        {
            var lib=Resources.Load<GearLibrary>("GearLibrary");
            Expect(lib!=null && lib.entries!=null,"missing GearLibrary");
            var kinds=new System.Collections.Generic.HashSet<GearKind>();
            int weapons=0;
            foreach(var entry in lib.entries)
                if(entry.IsWeapon){weapons++;kinds.Add(entry.category);}
            Expect(kinds.Count==9,"weapon kinds");
            int tested=0;
            int[] firstMap={4,1,7,10,13,18}, firstLevel={1,1,7,15,25,35};
            foreach(int map in new[]{1,3,4,6,7,9,10,11,12,13,17,18,19})
            foreach(int level in new[]{1,5,7,10,14,15,24,25,34,35})
            foreach(int threat in new[]{0,1,3,8,10000})
            {
                int mask=0,expected=0;
                for(int tier=0;tier<6;tier++)
                    if(map>=firstMap[tier] && level>=firstLevel[tier])expected|=1<<tier;
                for(int roll=0;roll<10000;roll++)
                    mask|=1<<(int)LootRules.Tier(roll,map,level,threat);
                Expect(mask==expected,$"Map {map}, level {level}, threat {threat}");
                tested++;
            }
            Expect(EnemyHealth.Rate(100,35)==FoeDifficulty.Veteran,"Arena Weaver");
            Expect(Campaign.EnemyHealth.Rate(Campaign.EnemyRole.Warden,200)==FoeDifficulty.Elite,"Warden");
            Expect(Campaign.EnemyHealth.Rate(Campaign.EnemyRole.Titan,400)==FoeDifficulty.Boss,"Titan");
            var bag=new GearBag { library=lib, stock=new BaseStock(), role=FrontierRole.Technician };
            var starter=bag.Add("Atlas",Grade.Common);
            var epic=bag.Add("Hydra",Grade.Epic);
            var armor=new ArmorCopy(1,3,ArmorWeight.Heavy);
            bag.Armor.Add(armor);
            bag.Wear(armor,10);
            bag.Assign(epic,false,10);
            Expect(bag.Worn(1)==null && bag.Current==starter,"early equipment");
            bag.Wear(armor,15);
            bag.Assign(epic,false,15);
            Expect(bag.Worn(1)==armor && bag.Current==epic && bag.Bonuses().reload>1,"unlocked equipment");
            var copy=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(bag.stock));
            Expect(copy.outfits[0].weight==ArmorWeight.Heavy,"armor save");
            var legacy=JsonUtility.FromJson<ArmorCopy>("{\"type\":3,\"grade\":2}");
            Expect(legacy.weight==ArmorWeight.Medium && legacy.Defense==2,"legacy armor");
            Random.InitState(17122026);
            var weights=new System.Collections.Generic.HashSet<ArmorWeight>();
            for(int i=0;i<100;i++)
            {
                var chest=new RoundChest(bag,10,10,8);
                Expect(chest.grade<=Grade.Rare && chest.armorChance==46 && chest.weaponChance==36,"boss reward");
                if(chest.armorType<0)continue;
                bag.stock.Deposit(new int[6],chest);
                var part=bag.Armor[bag.Armor.Count-1];
                Expect(part.weight==chest.armorWeight && part.grade==(int)chest.grade && part.type==chest.armorType,"deposit");
                weights.Add(part.weight);
            }
            Expect(weights.Count==3,"armor weights");
            Debug.Log($"Frontier / Test łupów / OK / {tested} x 10000 / {weapons} broni / {kinds.Count} rodzajów / {weights.Count} klasy pancerza");
        }
        finally { Random.state=state; }
    }
}
#endif
