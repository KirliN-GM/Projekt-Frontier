using UnityEngine;

[System.Serializable]
public sealed class BaseStock
{
    public Frontier.Campaign.Outpost settlement;
    public Frontier.Campaign.StorageQueue cargo;
    // Grade totals include incoming deliveries. Only quantities occupy shelves.
    public int[] materials = new int[6];
    public int[] armor = new int[6];
    public long credits, premium;
    // Fragments are shared by all classes. Whole units go through the regular
    // warehouse queue and therefore work with every existing construction bill.
    public const int FragmentsPerUnit=5;
    public int antimatterFragments;
    internal bool AddFragment()
    {
        antimatterFragments=Mathf.Clamp(antimatterFragments,0,FragmentsPerUnit-1)+1;
        if(antimatterFragments<FragmentsPerUnit)return false;
        antimatterFragments=0;
        return true;
    }
    public int[] armorPieces;
    public System.Collections.Generic.List<ArmorCopy> outfits;
    public void PrepareArmor()
    {
        // Some earlier saves contain the counts but no list of individual pieces.
        if (armorPieces?.Length!=36) armorPieces=new int[36];
        if (outfits!=null && (outfits.Count>0 || !System.Array.Exists(armorPieces,n=>n>0))) return;
        outfits=new();
        for(int i=0;i<36;i++)
            for(int j=0;j<Pieces(i/6,i%6);j++)outfits.Add(new ArmorCopy(i/6,i%6));
    }
    public int Pieces(int type,int grade)=>armorPieces?.Length==36?armorPieces[type*6+grade]:0;

    public int TotalMaterials
    {
        get { int total=0; foreach(int count in materials)total+=count; return total; }
    }

    public static string Name(int i) => LocalGameSettings.Text(Polish[i], English[i]);
    static readonly string[] Polish = {"Złom","Stopy","Obwody","Rdzenie","Kryształy","Antymateria"};
    static readonly string[] English = {"Scrap","Alloys","Circuits","Cores","Crystals","Antimatter"};
    public static readonly Color32[] Colors = {
        new(220,227,232,255),new(120,230,142,255),new(108,186,255,255),
        new(212,154,255,255),new(255,195,82,255),new(255,113,127,255)
    };
    public static Grade Drop(int roll) => roll<5400?Grade.Common:roll<7900?Grade.Uncommon:
        roll<8900?Grade.Rare:roll<9600?Grade.Epic:roll<9890?Grade.Legendary:Grade.Mythic;

    public int[] quantities;
    public void EnsureSlots()
    {
        if(quantities?.Length==47) return;
        quantities=new int[47];
        for(int i=0;i<6;i++) quantities[i*8]=materials[i];
    }

    public void Deposit(int[] drops, RoundChest chest, bool guaranteedAntimatter=false)
    {
        EnsureSlots();
        chest.delivered = new int[quantities.Length];
        // Keep Unity's game RNG and the existing grade totals independent of variants.
        var variants=new System.Random();
        for(int i=0;i<6;i++)
        {
            materials[i]+=drops[i];
            for(int j=0;j<drops[i];j++)
            {
                int slot=i*8+(guaranteedAntimatter && i==(int)Grade.Mythic && j==0?0:variants.Next(StockIcons.Count(i)));
                quantities[slot]++;
                chest.delivered[slot]++;
            }
        }
        credits+=chest.credits;
        premium+=chest.premium;
        if(chest.armorType<0) return;
        chest.piece=new ArmorCopy(chest.armorType,(int)chest.grade,chest.armorWeight);
        AddPiece(chest.piece);
    }

    internal void AddPiece(ArmorCopy part)
    {
        PrepareArmor();
        outfits.Add(part);
        armorPieces[part.type*6+part.grade]++;
        armor[part.grade]++;
    }
}

public sealed class RoundChest
{
    // This receipt also carries the material delivery on a chestless victory.
    // Never interpret grade or generate item cards when Awarded is false.
    public readonly bool Awarded;
    internal int[] delivered;
    internal ArmorCopy piece;
    public const int ArmorPercent=40, WeaponPercent=30, PremiumPercent=5, ModulePercent=8;
    public readonly Grade grade;
    public readonly int credits, premium, map, level, threat, armorChance, weaponChance, moduleChance;
    public readonly GearCopy weapon, module;
    public readonly GearKind weaponKind;
    public readonly int armorType;
    public readonly ArmorWeight armorWeight;
    public string ArmorName => armorType<0 ? string.Empty : LootRules.ArmorPiece(armorType,(int)grade,armorWeight);
    static readonly string[] Names = { "Zwykła", "Niepospolita", "Rzadka", "Epicka", "Legendarna", "Mityczna" };
    public static string GradeName(Grade value) => LocalGameSettings.Text(Names[(int)value],value.ToString());

    public static RoundChest ForVictory(GearBag bag,int map,int level,int threat,int roll)
        => new RoundChest(bag,map,level,threat,LootRules.WinsChest(roll));

    // A guaranteed chest is still useful for the isolated preview and item tests.
    public RoundChest(GearBag bag,int map,int level,int threat) : this(bag,map,level,threat,true) {}

    RoundChest(GearBag bag,int map,int level,int threat,bool awarded)
    {
        this.map=System.Math.Max(1,map);
        this.level=System.Math.Max(1,level);
        this.threat=System.Math.Max(0,threat);
        Awarded=awarded;
        if(!awarded)
        {
            armorType=-1;
            return;
        }
        int bonus=LootRules.GearBonus(this.threat);
        armorChance=ArmorPercent+bonus;
        weaponChance=WeaponPercent+bonus;
        grade=LootRules.Tier(Random.Range(0,10000),this.map,this.level,this.threat);
        credits=Random.Range(100,1001);
        premium=Random.Range(0,100)<PremiumPercent ? Random.Range(1,6) : 0;
        // Keep the existing armor and weapon rolls independent of the extra module.
        armorType=Random.Range(0,100)<armorChance ? Random.Range(0,6) : -1;
        if(armorType>=0)armorWeight=(ArmorWeight)Random.Range(0,3);
        var catalog=bag?.library?.entries;
        if(catalog==null)return;
        if(Random.Range(0,100)<weaponChance)
        {
            var weapons=System.Array.FindAll(catalog,item=>item!=null && item.IsWeapon && GearLibrary.Playable(item.category) && item.level<=this.level);
            if(weapons.Length>0)
            {
                var choice=weapons[Random.Range(0,weapons.Length)];
                weaponKind=choice.category;
                weapon=bag.Add(choice.id,grade);
            }
        }

        // From Khepri onward the module has a separate roll, using the chest's
        // map/level-gated grade. Rescale the existing 0..15 threat bonus to 0..7.
        if(this.map<2 || !LootRules.Allowed(grade,this.map,this.level))return;
        var modules=System.Array.FindAll(catalog,item=>item!=null && item.category==GearKind.Module && item.level<=this.level);
        if(modules.Length==0)return;
        moduleChance=ModulePercent+(bonus*7+7)/15;
        if(Random.Range(0,100)<moduleChance)
            module=bag.Add(modules[Random.Range(0,modules.Length)].id,grade);
    }
}
