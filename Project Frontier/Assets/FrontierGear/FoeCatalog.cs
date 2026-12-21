using UnityEngine;
using static UnityEngine.Mathf;

// Combat and field guide use the same localised names, telegraphs and collision parameters.
public static class FoeCatalog
{
    public enum Style { Cut, Nova, Shot, Blast, Dash, Bomb }
    public enum Pattern { Disc, Pool, Pair, Seam, Echo, Scatter, Wall, Triangle, Cross, Flower, Grid, Anvil, Lockdown, Pour, Chorus, Glacier, Battery }
    public class Move
    {
        public readonly Style kind;
        public readonly string pl,en;
        public readonly float reach,width,speed,delay,power,interval;
        public readonly int count;
        public readonly Pattern pattern;
        public string Name => LocalGameSettings.Text(pl,en);
        public Move(Style kind,string pl,string en,float reach,float width,int count,float delay,float power,
                    float speed=0,float interval=0,Pattern pattern=Pattern.Disc)
        {
            this.kind=kind;this.pl=pl;this.en=en;this.reach=reach;this.width=width;
            this.count=count;this.delay=delay;this.power=power;this.speed=speed;
            this.interval=interval;this.pattern=pattern;
        }
    }
    static Move Cut(string pl,string en,float reach,float arc,int count,float delay,float power) =>
        new(Style.Cut,pl,en,reach,arc,count,delay,power,0,.235f);
    static Move Nova(string pl,string en,float reach,float safe,int count,float delay,float power) =>
        new(Style.Nova,pl,en,reach,safe,count,delay,power,0,.42f);
    static Move Shot(string pl,string en,float reach,float speed,int count,float delay,float power,float angle,float interval) =>
        new(Style.Shot,pl,en,reach,angle,count,delay,power,speed,interval);
    static Move Blast(string pl,string en,float reach,float size,Pattern pattern,float delay,float power) =>
        new(Style.Blast,pl,en,reach,size,pattern==Pattern.Pool?3:pattern==Pattern.Echo?2:1,delay,power,0,.51f,pattern);
    static Move Dash(string pl,string en,float reach,float width,float duration,float delay,float power) =>
        new(Style.Dash,pl,en,reach,width,1,delay,power,reach/duration);
    static Move Bomb(string pl,string en,float reach,float delay,float power) =>
        new(Style.Bomb,pl,en,reach,0,1,delay,power);

    public sealed class Species
    {
        public readonly string name,weapon;
        public readonly int rank,weight;
        public readonly Move[] kit;
        public Species(string name,string weapon,int rank,int weight,params Move[] kit)
        {
            this.name=name;this.weapon=weapon;this.rank=rank;this.weight=weight;this.kit=kit;
        }
    }
    public sealed class Encounter
    {
        public readonly int id;
        public readonly string name;
        public readonly Move[] kit;
        public Encounter(int id,string name,params Move[] kit)
        {
            this.id=id;this.name=name;this.kit=kit;
        }
    }
    public static readonly Species[] Units={
        new("Kosiarz","Sierpy z chityny",1,1,
            Cut("Hak żniwiarza","Hook cleave",2.65f,42,1,0.48f,12),
            Nova("Skrzyżowanie kos","Scissor wheel",3.1f,0,2,0.87f,9)),
        new("Świetlik","Żądło fotonowe",0,0,
            Shot("Nić światła","Light thread",10,14,2,0.58f,6,0,0.22f),
            Dash("Lot koszący","Low pass",7.5f,0.91f,0.43f,0.68f,10)),
        new("Krab koronny","Kły, płyty i gruczoł żółciowy",3,3),
        new("Pustelnik","Język kwasowy i szczypce",0,1,
            Blast("Kałuża jadu","Venom pool",9,1.5f,Pattern.Pool,1.1f,7),
            Cut("Zacisk szczypiec","Vice grip",2.3f,29,1,0.39f,11)),
        new("Czarna wdowa","Szpony i potrójna soczewka",2,2,
            Cut("Potrójne szarpnięcie","Triple shred",3.5f,69,3,0.72f,8),
            Shot("Trójząb optyczny","Tri-optic lance",16,34,3,0.81f,13,7,0)),
        new("Iskrzak","Żuwaczki i worek wybuchowy",0,0,
            Cut("Ukłucie żuwaczek","Mandible prick",2.05f,38,1,0.32f,7),
            Bomb("Pęknięcie odwłoka","Abdomen burst",2.7f,1.06f,20)),
        new("Igłogon","Kolec ogonowy z zarodnikami",1,1,
            Blast("Deszcz pyłku","Pollen rain",12,1.48f,Pattern.Scatter,1.16f,12),
            Cut("Wbicie kolca","Tail skewer",3.25f,18,1,0.6f,16)),
        new("Gardziel","Macki i rezonator gardłowy",2,2,
            Nova("Wieniec macek","Tentacle wreath",4.7f,1.45f,2,0.97f,13),
            Shot("Grzmot gardzieli","Throat thunder",14,9,1,0.73f,18,0,0)),
        new("Skoczek","Szczęki i odnóża skoczne",0,0,
            Dash("Sus z zasadzki","Ambush leap",6,0.78f,0.33f,0.55f,9),
            Cut("Kłapnięcie w locie","Snap bite",2.25f,51,2,0.38f,5)),
        new("Płetwiak","Skrzydła rezonansowe i igły",0,0,
            Nova("Uderzenie błon","Fin slap",2.8f,0,1,0.64f,9),
            Shot("Grad z płetw","Fin needles",11,16,4,0.63f,5,12,0)),
        new("Rogogrzbiet","Róg taranowy i kolce grzbietu",3,3),
        new("Tyran","Ostrza przedramion i działo plazmowe",3,3),
        new("Drążel","Szczęki wiertnicze i pancerne segmenty",0,0,
            Cut("Przewiert","Boring bite",2.16f,23,3,0.47f,4),
            Dash("Ślizg tunelowy","Tunnel slide",5.5f,0.67f,0.57f,0.61f,10)),
        new("Pęcherz","Gruczoł ciśnieniowy i rdzeń lotny",0,0,
            Blast("Wyrzut cyst","Cyst drop",7,1.19f,Pattern.Pair,0.96f,9),
            Bomb("Rozerwanie cysty","Cyst implosion",3.65f,1.52f,27)),
        new("Żużlowiec","Chwytaki i dysze lawowe",1,2,
            Cut("Rozpalone kleszcze","Kiln pincers",2.9f,55,2,0.55f,8),
            Blast("Pęknięcie skorupy","Lava seam",11,1.32f,Pattern.Seam,1.35f,14)),
        new("Szponiak","Ostrza palców i kolczasty ogon",0,0,
            Cut("Rysa łowcy","Hunter rake",2.32f,64,1,0.36f,10),
            Nova("Wir ogona","Barbed whirl",3.28f,1.08f,1,0.63f,12)),
        new("Ogar szturmowy","Działko grzbietowe i taran",1,1,
            Shot("Seria znad grzbietu","Saddle burst",13,21,4,0.6f,5,4,0.098f),
            Dash("Taran naramienny","Shoulder ram",9.3f,1.06f,0.57f,0.78f,15)),
        new("Wyjec","Róg czołowy i tuby dźwiękowe",2,2,
            Dash("Klin rogowy","Horn wedge",12,1.44f,0.68f,0.84f,20),
            Blast("Echo kanionu","Canyon echo",16,2.0f,Pattern.Echo,1.45f,17)),
        new("Piaskopiór","Kwasowe kły i wyrzutnie kolców",0,0,
            Shot("Pióropusz igieł","Quill bloom",8,12,5,0.68f,5,16,0.07f),
            Cut("Kwasowe nacięcie","Acid nick",2.48f,32,2,0.51f,6)),
        new("Bastion","Podwójna armata i rakiety",2,2,
            Shot("Dwutakt armatni","Twin howitzer",19,18,2,0.93f,13,3,0.32f),
            Blast("Zapora rakietowa","Missile curtain",20,1.85f,Pattern.Wall,1.53f,19)),
        new("Kolos górniczy","Świder, siłowniki i chwytak",3,3),
        new("Wirnik","Podwójne miniguny i granatniki",1,1,
            Shot("Krzyżowy ostrzał","Crossfire",15,23,7,0.84f,4,5,0.084f),
            Blast("Granaty odłamkowe","Fragmentation salvo",13,1.72f,Pattern.Triangle,1.27f,12)),
        new("Pryzmat","Działo szynowe i bateria indukcyjna",2,2,
            Shot("Przebicie szynowe","Rail puncture",22,62,1,1.14f,22,0,0),
            Nova("Wyładowanie baterii","Battery discharge",5.1f,2.08f,3,1.21f,9)),
        new("Mina krocząca","Pistolet impulsowy i ładunki",0,0,
            Shot("Impuls zwiadowczy","Scout pulse",8.7f,18,3,0.44f,4,0,0.135f),
            Bomb("Detonacja magnesów","Magnetic overload",3.15f,0.92f,22)),
        new("Egzekutor","Karabin szturmowy i granatnik",1,1,
            Shot("Salwa kontrująca","Counter volley",15.8f,26,5,0.72f,5,2.5f,0.116f),
            Blast("Granat podlufowy","Underbarrel grenade",14,2.25f,Pattern.Disc,1.03f,15)),
        new("Wartownik","Karabinek z kolbą udarową",0,0,
            Shot("Krótka seria","Carbine burst",11.5f,22,3,0.56f,5,2,0.11f),
            Cut("Cios kolbą","Butt strike",2.13f,72,1,0.44f,9)),
    };
    public static readonly Encounter[] Bosses={
        new(20, "Regent",
            Cut("Świder regenta","Regent drill",4.7f,62,2,0.92f,11),
            Shot("Salwa nitów","Rivet barrage",26,13,5,0.84f,10,11,0),
            Blast("Ładunki magnetyczne","Magnetic charges",30,2.27f,Pattern.Pair,1.37f,18),
            Dash("Taran hydrauliczny","Hydraulic ram",13,1.87f,0.85f,1.1f,19)),
        new(2, "Królowa Szczeliny",
            Nova("Trzęsienie wydmy","Dune tremor",6.2f,0,1,1.11f,19),
            Shot("Wachlarz kolców","Spine curtain",25,15,7,0.94f,11,8,0),
            Blast("Rozlew żółci","Bile spill",32,2.31f,Pattern.Pool,1.42f,12),
            Dash("Pług szczękowy","Jaw plough",16,2.15f,0.95f,1.26f,22)),
        new(2, "Strażnik Głębin",
            Dash("Prąd wsteczny","Riptide",17,2.22f,0.85f,1.07f,21),
            Blast("Fala przelewowa","Spillway surge",31,2.1f,Pattern.Wall,1.34f,19),
            Nova("Pierścień głębin","Abyss ring",7.8f,2.57f,2,1.03f,12),
            Shot("Strugi ciśnienia","Pressure jets",28,19,3,0.79f,12,4,0.18f)),
        new(11, "Gromowładca",
            Shot("Widełki burzowe","Fork lightning",29,29,3,0.82f,13,14,0),
            Dash("Skok piorunowy","Thunder lunge",14,1.81f,0.52f,0.96f,22),
            Blast("Krzyż indukcyjny","Induction cross",30,1.91f,Pattern.Cross,1.23f,21),
            Cut("Nożyce gromu","Storm shears",5.52f,95,3,0.9f,9)),
        new(10, "Matka Korzeni",
            Dash("Naparcie pnia","Trunk rush",12.7f,2.4f,1.12f,1.15f,24),
            Blast("Rozrost korzeni","Root crawl",32,2.24f,Pattern.Seam,1.36f,19),
            Nova("Tętno gaju","Grove heartbeat",7.42f,0,2,1.32f,14),
            Shot("Siew cierni","Thorn seeds",27,11,9,1.02f,9,12,0.086f)),
        new(10, "Lewiatan",
            Dash("Łamanie kry","Icebreaker",20,2.27f,0.86f,1.22f,23),
            Shot("Odłamki lodowe","Ice shards",29,21,6,0.89f,11,7,0.093f),
            Blast("Lodowa szczelina","Glacial rift",33,2.18f,Pattern.Echo,1.31f,20),
            Cut("Róg polarny","Polar horn",5.73f,37,1,0.65f,25)),
        new(20, "Hefajstos",
            Dash("Wiertło pieca","Furnace bore",15,2.29f,1.05f,1.14f,24),
            Blast("Rozprysk surówki","Slag spray",32,2.21f,Pattern.Triangle,1.39f,19),
            Nova("Tłok kuźni","Forge piston",7.32f,2.47f,3,1.36f,10),
            Cut("Zgniot chwytaka","Loader crush",5.25f,78,1,0.79f,23)),
        new(20, "Złomiarz",
            Dash("Świder magnetyczny","Magnetic auger",17.2f,2.13f,0.82f,1.05f,21),
            Shot("Wyrzut złomu","Scrap cannon",29,17,8,0.84f,10,10,0),
            Blast("Deszcz wraków","Debris rain",30,1.92f,Pattern.Scatter,1.2f,18),
            Cut("Cięcie nożycowe","Scrap shears",5.61f,55,2,0.74f,14)),
        new(2, "Grzybnia",
            Nova("Pierścień zarodników","Spore circle",8.3f,3.1f,2,1.26f,14),
            Shot("Wyrzut grzybni","Mycelial jet",30,14,5,0.73f,9,5,0.16f),
            Blast("Kwitnienie pleśni","Mould bloom",32,2.05f,Pattern.Flower,1.41f,19),
            Dash("Pęd pasożyta","Parasite rush",15.5f,2.24f,0.77f,1.13f,22)),
        new(11, "Arbiter",
            Cut("Ostrze arbitra","Arbiter blade",6.2f,112,2,0.79f,14),
            Blast("Siatka egzekucji","Execution grid",33,1.77f,Pattern.Grid,1.39f,22),
            Shot("Kaskada plazmy","Plasma cascade",29,24,9,0.97f,10,6,0.076f),
            Dash("Ostateczny werdykt","Final verdict",19.3f,2.3f,0.76f,1.08f,25)),
        new(20, "Nadzorca",
            Dash("Przebicie świdrem","Auger breach",18.4f,2.15f,0.81f,1.18f,26),
            Nova("Impuls złomowiska","Scrapyard pulse",8.6f,3.35f,2,1.28f,15),
            Shot("Salwa kotew","Anchor volley",31,25,7,0.92f,11,4.5f,0.104f),
            Blast("Kowadło orbitalne","Orbital anvil",34,2.08f,Pattern.Anvil,1.43f,23)),
        new(20, "Kustosz",
            Shot("Skan wiązkowy","Sweep scan",32,47,5,1.03f,14,9.5f,.116f),
            Blast("Kordon kwarantanny","Quarantine cordon",35,1.87f,Pattern.Lockdown,1.49f,24),
            Nova("Cykl sterylizacji","Sterilization cycle",8.84f,2.91f,3,1.37f,12),
            Cut("Zatrzaśnięcie śluzy","Bulkhead crush",5.86f,83,2,.87f,16)),
        new(20, "Wytapiacz",
            Blast("Rozlew żeliwa","Iron pour",34,2.06f,Pattern.Pour,1.52f,25),
            Shot("Grad żużla","Slag barrage",31,20,7,.98f,11,7.5f,.088f),
            Nova("Upust ciśnienia","Pressure release",8.4f,3.15f,2,1.34f,17),
            Cut("Uderzenie kadzi","Ladle strike",6.12f,68,1,.95f,27)),
        new(20, "Syreniarz",
            Shot("Staccato syren","Siren staccato",34,29,8,1.08f,12,5.8f,.084f),
            Blast("Chór uliczny","Street chorus",36,1.74f,Pattern.Chorus,1.53f,24),
            Dash("Ostatni kurs","Last train",20.8f,1.88f,.84f,1.23f,28),
            Nova("Fala zwrotna","Feedback wave",9.15f,3.54f,3,1.45f,14)),
        new(20, "Strażnik Szronu",
            Shot("Igły szronu","Rime needles",35,28,7,1.16f,12,6.6f,.096f),
            Blast("Pęknięcie lodowca","Glacier split",36,1.96f,Pattern.Glacier,1.55f,24),
            Nova("Pierścień zamieci","Blizzard ring",9.3f,3.8f,2,1.45f,16),
            Cut("Ostrza lodu","Ice blades",6.32f,76,2,1.05f,15)),
        new(20, "Komendant",
            Shot("Ogień zaporowy","Suppressive fire",35,31,9,1.17f,10,5.1f,.075f),
            Blast("Salwa baterii","Battery salvo",36,1.81f,Pattern.Battery,1.54f,23),
            Dash("Wyłom","Breach charge",18.6f,1.95f,.89f,1.26f,26),
            Cut("Uderzenie tarczą","Shield bash",6.04f,72,1,.97f,25)),
    };

    public static readonly Move[] Press={
        Blast("Prasa hydrauliczna","Hydraulic press",21,2.38f,Pattern.Cross,1.58f,18),
        Nova("Wstrząs tłoków","Piston shock",6.12f,0,3,1.14f,10)
    };

#if UNITY_EDITOR
    internal static void Verify()
    {
        var names=new System.Collections.Generic.HashSet<string>();
        var namesEn=new System.Collections.Generic.HashSet<string>();
        var moves=new System.Collections.Generic.HashSet<string>();
        void Test(Move[] kit,int length)
        {
            if(kit.Length!=length)throw new System.Exception("Technique count");
            var classes=new System.Collections.Generic.HashSet<Style>();
            foreach(var m in kit)
            {
                if(!names.Add(m.pl) || !namesEn.Add(m.en) || !classes.Add(m.kind) || m.power<=0 || m.reach<=0 || m.delay<=0 ||
                    !moves.Add($"{m.kind}/{m.reach}/{m.width}/{m.speed}/{m.pattern}/{m.count}/{m.interval}"))
                    throw new System.Exception("Invalid or duplicate technique "+m.pl);
            }
        }
        for(int i=0;i<Units.Length;i++)
        {
            if(Units[i].rank!=3)Test(Units[i].kit,2);
            float last=0;
            for(int map=1;map<=Bosses.Length;map++){
                var d=Durability(i,map);
                var b=BaseDefense(i,map);
                int factor=Units[i].rank switch { 1=>3, 2=>5, 3=>10, _=>1 };
                float hp=factor*b.hp;
                if(Units[i].rank is 1 or 2)hp=hp*4/5;
                else if(Units[i].rank==3)hp=hp*7/10;
                if(!Approximately(d.hp,hp) || d.plating!=factor*b.plating)throw new System.Exception("Rank multiplier "+i);
                if(d.hp<=last || (Units[i].rank>=2 && d.plating<=0))throw new System.Exception("Defense "+i);
                last=d.hp;
            }
        }
        var decks=Frontier.Campaign.FoeEncounters.Decks;
        for(int room=1;room<decks.Length;room++)
        {
            if(decks[room].Length!=Frontier.Campaign.AmbushLayout.Decks[room].Length)
                throw new System.Exception("Invalid deck population "+room);
            foreach(var post in decks[room])
                if(room==5 ? post.id!=Bosses[0].id : Units[post.id].rank==3)
                    throw new System.Exception("Invalid ship unit "+post.id);
        }
        if(Bosses.Length!=Frontier.Campaign.MissionTravel.MapCount)
            throw new System.Exception("Missing boss encounter");
        var commandant=Durability(Bosses[15].id,16);
        if(commandant.hp!=65800 || commandant.plating!=46060 || Bosses[15].kit[1].pattern!=Pattern.Battery)
            throw new System.Exception("Commandant stats");
        var frost=Durability(Bosses[14].id,15);
        if(frost.hp!=62440 || frost.plating!=42100 || Bosses[14].kit[1].pattern!=Pattern.Glacier)
            throw new System.Exception("Frost Warden stats");
        var siren=Durability(Bosses[13].id,14);
        if(siren.hp!=59080 || siren.plating!=38320 || Bosses[13].kit[1].pattern!=Pattern.Chorus)
            throw new System.Exception("Siren Keeper stats");
        var smelter=Durability(Bosses[12].id,13);
        if(smelter.hp!=55720 || smelter.plating!=34710 || Bosses[12].kit[0].pattern!=Pattern.Pour)
            throw new System.Exception("Smelter defense or pour");
        var curator=Durability(Bosses[11].id,12);
        if(curator.hp!=52360 || curator.plating!=31270)
            throw new System.Exception("Curator defense");
        var overseer=Durability(Bosses[10].id,11);
        if(overseer.hp!=49000 || overseer.plating!=28000)
            throw new System.Exception("Overseer defense");
        for(int m=1;m<=Bosses.Length;m++)
        {
            int id=Frontier.Campaign.FoeEncounters.Boss(m);
            if(id!=Bosses[m-1].id)throw new System.Exception("Boss/kit mismatch on map "+m);
            Test(Techniques(id,m),4);
        }
        Test(Press,2);
        BossPhases.Verify(names,namesEn);
        Debug.Log($"Frontier / Techniki / OK / {Units.Length} models / {Bosses.Length} bosses / {names.Count} distinct attacks");
    }
#endif
    public static Move[] Techniques(int id,int map)
    {
        if(Units[id].rank!=3)return Units[id].kit;
        if(map>=1 && map<=Bosses.Length && Bosses[map-1].id==id)return Bosses[map-1].kit;
        return System.Array.Find(Bosses,b=>b.id==id).kit;
    }
    internal static int DefenseScale(int rank)=>rank switch { 3=>10, 2=>5, 1=>3, _=>1 };

    // HP discounts apply after rank scaling. Plating keeps the full multiplier.
    internal static float RankHealth(float hp,int rank)=>hp*DefenseScale(rank)*(rank switch
    {
        3=>.7f,
        1 or 2=>.8f,
        _=>1f
    });

    public static (float hp,float plating) Durability(int id,int map)
    {
        var baseline=BaseDefense(id,map);
        int rank=Units[id].rank;
        return (RankHealth(baseline.hp,rank),baseline.plating*DefenseScale(rank));
    }
    static (float hp,float plating) BaseDefense(int id,int map)
    {
        var spec=Units[id];
        int step=Max(0,map-1);
        float hp;
        if(spec.rank==3)
        {
            hp=2200+480*step;
            return (hp,RoundToInt(hp*(.22f+.018f*step)));
        }
        hp=RoundToInt((spec.weight==0?64:spec.weight==1?92:145)
                    *(spec.rank==0?1:spec.rank==1?1.65f:2.45f)*(1+(spec.rank==0?.085f:spec.rank==1?.10f:.115f)*step));
        return (hp,RoundToInt(hp*(spec.rank==0?0:spec.rank==1?.16f:.4f)));
    }
}

