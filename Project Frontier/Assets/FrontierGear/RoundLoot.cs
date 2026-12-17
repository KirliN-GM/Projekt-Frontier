using UnityEngine;

[System.Serializable]
public sealed class BaseStock
{
    public int[] materials = new int[6];
    public int[] armor = new int[6];
    public long credits, premium;
    public int[] armorPieces;
    public int Pieces(int type,int grade)=>armorPieces?.Length==36?armorPieces[type*6+grade]:0;

    public static string Name(int i) => LocalGameSettings.Text(Polish[i], English[i]);
    static readonly string[] Polish = {"Złom","Stopy","Obwody","Rdzenie","Kryształy","Antymateria"};
    static readonly string[] English = {"Scrap","Alloys","Circuits","Cores","Crystals","Antimatter"};
    public static readonly Color32[] Colors = {
        new(220,227,232,255),new(120,230,142,255),new(108,186,255,255),
        new(212,154,255,255),new(255,195,82,255),new(255,113,127,255)
    };
    public static Grade Drop(int roll) => roll<6000?Grade.Common:roll<8500?Grade.Uncommon:
        roll<9500?Grade.Rare:roll<9900?Grade.Epic:roll<9990?Grade.Legendary:Grade.Mythic;

    public int[] quantities;
    public void EnsureSlots()
    {
        if(quantities?.Length==47) return;
        quantities=new int[47];
        for(int i=0;i<6;i++) quantities[i*8]=materials[i];
    }

    public void Deposit(int[] drops, RoundChest chest)
    {
        EnsureSlots();
        // Keep Unity's game RNG and the existing grade totals independent of variants.
        var variants=new System.Random();
        for(int i=0;i<6;i++)
        {
            materials[i]+=drops[i];
            for(int j=0;j<drops[i];j++)
                quantities[i*8+variants.Next(StockIcons.Count(i))]++;
        }
        credits+=chest.credits;
        premium+=chest.premium;
        if(armorPieces?.Length!=36) armorPieces=new int[36];
        armorPieces[chest.armorType*6+(int)chest.grade]++;
        armor[(int)chest.grade]++;
    }
}

public sealed class RoundChest
{
    public readonly Grade grade;
    public readonly int credits, premium;
    public readonly GearCopy weapon, module;
    public readonly int armorType;
    public string ArmorName=>PilotArt.Piece(armorType,(int)grade);

    public static Grade Tier(int roll) => roll<5500?Grade.Common:roll<8000?Grade.Uncommon:
        roll<9300?Grade.Rare:roll<9800?Grade.Epic:roll<9970?Grade.Legendary:Grade.Mythic;

    public RoundChest(GearBag bag)
    {
        grade=Tier(Random.Range(0,10000));
        credits=Random.Range(100,1001);
        premium=Random.Range(0,100)<5 ? Random.Range(1,11) : 0;
        weapon=Pick(bag,true);
        module=Pick(bag,false);
        armorType=Random.Range(0,6);
    }

    GearCopy Pick(GearBag bag,bool isWeapon)
    {
        var pool=System.Array.FindAll(bag.library.entries,
            d=>isWeapon ? d.IsWeapon : d.category==GearKind.Module);
        return bag.Add(pool[Random.Range(0,pool.Length)].id,grade);
    }
}
