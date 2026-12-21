// The numeric values of ArmorWeight are persisted. Missing fields in v1 saves become Medium.
public enum ArmorWeight { Medium=0, Light=1, Heavy=2 }
public enum FoeDifficulty { Standard, Veteran, Elite, Boss, Epic }

public static class LootRules
{
    // One draw per completed campaign map, before rolling its contents.
    // The odds below for individual items are conditional on this roll.
    public const int VictoryChestPercent = 80;
    public static bool WinsChest(int roll) => (uint)roll < VictoryChestPercent;

    // One-based destination and character level. Common is intentionally absent from maps 1–3.
    static readonly int[] FirstMap = {4,1,7,10,13,18};
    static readonly int[] FirstLevel = {1,1,7,15,25,35};
    public static int MinimumLevel(Grade grade) => (uint)grade<FirstLevel.Length ? FirstLevel[(int)grade] : int.MaxValue;
    public static bool Allowed(Grade grade,int map,int level) =>
        (uint)grade<FirstMap.Length && map>=FirstMap[(int)grade] && level>=MinimumLevel(grade);

    public static Grade MaxGrade(int map,int level)
    {
        for(int i=FirstMap.Length-1;i>1;i--)
            if(Allowed((Grade)i,map,level)) return (Grade)i;
        return Grade.Uncommon;
    }

    public static int Points(FoeDifficulty difficulty) => difficulty switch {
        FoeDifficulty.Veteran=>1, FoeDifficulty.Elite=>3, FoeDifficulty.Epic=>5, FoeDifficulty.Boss=>8, _=>0
    };

    // Diminishing returns. At 12 points, half of each maximum bonus is available.
    static int Bonus(int threat,int maximum) => threat<=0 ? 0 : (int)((maximum*(long)threat+(12L+threat)/2)/(12L+threat));
    public static int GearBonus(int threat) => Bonus(threat,15);

    // Per 10,000 chests. Only unlocked tiers receive a slice of the roll.
    // Unused weight goes to Uncommon. Quality can never overflow either gate.
    public static Grade Tier(int roll,int map,int level,int threat)
    {
        if(map<4)return Grade.Uncommon;
        if(roll<2500-Bonus(threat,1500))return Grade.Common;
        int fromTop=9999-roll;
        if(Allowed(Grade.Mythic,map,level) && (fromTop-=30+Bonus(threat,90))<0)return Grade.Mythic;
        if(Allowed(Grade.Legendary,map,level) && (fromTop-=170+Bonus(threat,330))<0)return Grade.Legendary;
        if(Allowed(Grade.Epic,map,level) && (fromTop-=500+Bonus(threat,700))<0)return Grade.Epic;
        if(Allowed(Grade.Rare,map,level) && (fromTop-=1300+Bonus(threat,1000))<0)return Grade.Rare;
        return Grade.Uncommon;
    }

    static readonly string[] WeaponPL = {
        "Pistolety maszynowe","Karabiny","Karabiny snajperskie","Strzelby","Pistolety",
        "Broń ciężka","Wyrzutnie","Ciężkie lasery","Broń plazmowa","Moduły","Wyposażenie"
    };
    static readonly string[] WeaponEN = {
        "SMGs","Rifles","Sniper rifles","Shotguns","Pistols","Heavy weapons","Launchers",
        "Heavy lasers","Plasma weapons","Modules","Utilities"
    };
    public static string WeaponLabel(string id) => id=="Cyclone"?LocalGameSettings.Text("CKM Cyclone","Cyclone HMG"):id;
    public static string WeaponName(GearKind category) => LocalGameSettings.Text(WeaponPL[(int)category],WeaponEN[(int)category]);
    public static string ArmorName(ArmorWeight weight) => weight switch {
        ArmorWeight.Light=>LocalGameSettings.Text("Lekki","Light"),
        ArmorWeight.Heavy=>LocalGameSettings.Text("Ciężki","Heavy"),
        _=>LocalGameSettings.Text("Średni","Medium")
    };
    public static string ArmorPiece(int slot,int grade,ArmorWeight weight) =>
        PilotArt.Piece(slot,grade)+" · "+ArmorName(weight);
}
