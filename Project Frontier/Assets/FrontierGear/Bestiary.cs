namespace Frontier.Campaign
{
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UI;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;
using Kind=FoeCatalog.Style;
using Pattern=FoeCatalog.Pattern;

public sealed partial class SoloMenu
{
    const int GuideTab=10, GuidePageSize=6;
    int guideId=25, guideFilter, guideVariant;
    bool guidePhases;
    // The seven machine species introduced by the opening map, followed by
    // wildlife ordered by threat. Save keys use catalog IDs, never this order.
    static readonly int[] GuideOrder={
        25,23,24,21,19,22,20,3,5,8,1,9,12,13,15,18,0,6,14,16,4,7,17,2,11,10
    };
    static readonly string[] GuideNames={
        "Reaper","Firefly","Crown Crab","Hermit","Black Widow","Sparkbug",
        "Needletail","Maw","Leaper","Finwing","Hornback","Tyrant","Borer",
        "Blister","Cinderclaw","Talonstrike","Assault Hound","Howler","Sandquill",
        "Bastion","Mining Colossus","Rotor","Prism","Walking Mine","Enforcer","Sentry"
    };
    static readonly string[] GuideWeapons={
        "Chitin sickles","Photon stinger","Fangs, plates and bile gland","Acid tongue and pincers",
        "Claws and triple lens","Mandibles and explosive sac","Spore barb","Tentacles and resonator",
        "Jaws and spring legs","Resonant wings and needles","Ramming horn and dorsal spikes",
        "Arm blades and plasma cannon","Drill jaws and armored segments","Pressure gland and volatile core",
        "Clamps and lava jets","Talons and barbed tail","Back cannon and ram","Horn and sonic tubes",
        "Acid fangs and quills","Twin cannon and rockets","Drill, pistons and claw","Miniguns and launchers",
        "Railgun and induction cell","Pulse pistol and charges","Assault rifle and launcher","Impact carbine"
    };

    static string GuideName(int id)=>T(FoeCatalog.Units[id].name,GuideNames[id]);
    static string GuideRank(int rank)=>rank switch {
        0=>T("Zwykły","Standard"), 1=>T("Elita","Elite"), 2=>T("Epicki","Epic"), _=>"Boss"
    };
    static string GuideMass(int weight)=>weight switch {
        0=>T("Lekki","Light"), 1=>T("Średni","Medium"), 2=>T("Ciężki","Heavy"),
        _=>T("Superciężki","Super-heavy")
    };
    static Color32 GuideColor(int rank)=>rank switch {
        0=>Pale, 1=>Aqua, 2=>new Color32(209,161,255,255), _=>Gold
    };
    static string GuideStyle(Kind kind)=>kind switch {
        Kind.Cut=>T("Zwarcie","Melee"),
        Kind.Nova=>T("Obszar bliski","Close area"),
        Kind.Shot=>T("Ostrzał","Ranged"),
        Kind.Blast=>T("Ostrzał obszarowy","Area fire"),
        Kind.Dash=>T("Szarża","Charge"),
        _=>T("Samozniszczenie","Self-destruct")
    };

    // The counters follow the locked lanes, cover checks and safe inner rings
    // in FoeCombat. No unsupported elemental multipliers or weak hitboxes.
    static string GuideCounter(FoeCatalog.Move m)
    {
        if(m is BossMove special)return special.Counter;
        switch(m.kind)
        {
            case Kind.Cut:
                return m.count>1 ? T("Obejdź napastnika do końca serii.","Stay behind it until the combo ends.")
                    : m.width<=30 ? T("Zejdź w bok z wąskiego pola ciosu.","Sidestep the narrow strike.")
                    : T("Wejdź za plecy w chwili zamachu.","Circle behind it during the wind-up.");
            case Kind.Nova:
                if(m.width>0)return T("Środek pierścienia jest bezpieczny.","The center of the ring is safe.");
                return m.count>1 ? T("Zostań poza kołem do ostatniego impulsu.","Stay outside until the final pulse.")
                    : T("Wyskocz tuż przed uderzeniem.","Jump just before impact.");
            case Kind.Shot:
                if(m.speed>=40)return T("Schowaj się, zanim padnie strzał.","Reach cover before the shot.");
                if(m.count==1)return T("Pocisk nie skręca. Zejdź mu z drogi.","Step aside. The shot cannot turn.");
                if(m.width==0)return T("Cała seria leci po jednej linii.","The burst follows a single line.");
                return m.interval>0 ? T("Przeczekaj serię za osłoną.","Wait out the burst behind cover.")
                    : T("Z dystansu łatwiej ominiesz rozrzut.","At range, slip between the shots.");
            case Kind.Dash:
                return T("Po sygnale zejdź w bok z toru szarży.","Sidestep the lane after the warning.");
            case Kind.Bomb:
                return T("Wyjdź poza okrąg przed wybuchem.","Clear the ring before detonation.");
            default:
                return m.pattern switch {
                    Pattern.Pool=>T("Nie wracaj na pole przez trzy impulsy.","Avoid the pool for all three pulses."),
                    Pattern.Echo=>T("Druga fala ma większy promień.","Allow extra room for the second wave."),
                    Pattern.Seam=>T("Zejdź w bok z linii wybuchów.","Sidestep the line of blasts."),
                    Pattern.Wall=>T("Wycofaj się za linię ostrzału.","Back away from the barrage line."),
                    Pattern.Pair=>T("Wycofaj się poza oba pola rażenia.","Back away from both blast zones."),
                    Pattern.Cross=>T("Uciekaj po skosie między ramionami.","Move diagonally between the arms."),
                    Pattern.Anvil=>T("Cofnij się wprost od Nadzorcy.","Move straight away from the Overseer."),
                    Pattern.Lockdown=>T("Wyrwij się w stronę Kustosza.","Break out toward the Curator."),
                    Pattern.Pour=>T("Zejdź w bok z rozwidlenia strugi.","Step sideways out of the fork."),
                    Pattern.Chorus=>T("Zejdź w bok między łukami fali.","Sidestep between the two arcs."),
                    Pattern.Glacier=>T("Wyjdź w bok z pęknięcia lodu.","Sidestep out of the ice fracture."),
                    Pattern.Battery=>T("Zbliż się do Komendanta.","Move in toward the Commandant."),
                    Pattern.Grid=>T("Wyskocz tuż przed detonacją siatki.","Jump just before the grid detonates."),
                    _=>T("Opuść oznaczony teren przed trafieniem.","Leave the marked area before impact.")
                };
        }
    }

    // Zero denotes the regular kit. Bastion has a special press variant on
    // Nereida. Bosses share species IDs, but each map has its own kit.
    static List<int> GuideVersions(int id)
    {
        var maps=new List<int>(3);
        if(FoeCatalog.Units[id].rank!=3)
        {
            maps.Add(0);
            if(id==FoeEncounters.PressId)maps.Add(3);
        }
        else
            for(int i=0;i<FoeCatalog.Bosses.Length;i++)
                if(FoeCatalog.Bosses[i].id==id)maps.Add(i+1);
        return maps;
    }

    static FoeCatalog.Move[] GuideMoves(int id,int map)=>
        id==FoeEncounters.PressId && map==3 ? FoeCatalog.Press : FoeCatalog.Techniques(id,map);

    void SelectSpecimen(int id)
    {
        guideId=id;
        guidePhases=false;
        guideVariant=0;
        Draw(GuideTab);
    }

    void Bestiary()
    {
        var roster=new List<int>(GuideOrder.Length);
        int discovered=0;
        foreach(int id in GuideOrder)
        {
            bool known=BestiaryLog.Read(id)>0;
            if(known)discovered++;
            if(guideFilter==1 && !known || guideFilter==2 && FoeCatalog.Units[id].rank!=3)continue;
            roster.Add(id);
        }
        if(roster.Count==0)
        {
            guideFilter=0;
            roster.AddRange(GuideOrder);
        }
        if(!roster.Contains(guideId)){guideId=roster[0];guideVariant=0;}

        const float list=-657;
        Mark(S.Panel,list,0,520,598,Ink,Trim);
        Type(T("BESTIARIUSZ","BESTIARY"),-721,262,343,53,35,White,A.MidlineLeft,true,3);
        Type(discovered+" / "+GuideOrder.Length,-474,262,116,43,29,Aqua,A.MidlineRight);
        Bar(list,234,476,4,Trim);
        if(discovered>0)
        {
            float width=476f*discovered/GuideOrder.Length;
            Bar(-895+width*.5f,234,width,4,Aqua);
        }
        string[] groups={ T("Wszyscy","All"),T("Odkryte","Discovered"),T("Bossowie","Bosses") };
        for(int i=0;i<groups.Length;i++)
        {
            int filter=i;
            var button=Press("Guide.Filter."+i,groups[i],list+(i-1)*167,193,161,60,
                ()=>{guideFilter=filter;Draw(GuideTab);},guideFilter==i,false,25);
            if(i==1 && discovered==0)button.interactable=false;
        }

        int start=roster.IndexOf(guideId)/GuidePageSize*GuidePageSize;
        for(int i=start;i<Mathf.Min(roster.Count,start+GuidePageSize);i++)
        {
            int id=roster[i], saved=BestiaryLog.Read(id);
            float y=123-(i-start)*64;
            bool selected=id==guideId;
            Press("Guide.Unit."+id,"",list,y,493,59,()=>SelectSpecimen(id),selected);
            Bar(-891,y,5,34,GuideColor(FoeCatalog.Units[id].rank));
            Type(GuideName(id),-701,y,344,46,29,selected?Aqua:White);
            Type(saved>0?(saved-1).ToString():"–",-471,y,92,42,26,saved>0?Aqua:Pale,A.MidlineRight);
        }
        int pages=(roster.Count+GuidePageSize-1)/GuidePageSize;
        int now=start/GuidePageSize;
        if(pages>1)
        {
            Press("Guide.Prev","",-827,-263,150,59,
                ()=>SelectSpecimen(roster[((now+pages-1)%pages)*GuidePageSize]));
            Press("Guide.Next","",-487,-263,150,59,
                ()=>SelectSpecimen(roster[((now+1)%pages)*GuidePageSize]));
            Mark(S.Back,-827,-263,37,37,White);
            Mark(S.Forward,-487,-263,37,37,White);
            Type((now+1)+" / "+pages,list,-263,156,48,29,White,A.Center);
        }
        var versions=GuideVersions(guideId);
        guideVariant=Mathf.Clamp(guideVariant,0,versions.Count-1);
        int map=versions[guideVariant];
        GuideSpecimen(guideId,map);
        GuideAttacks(guideId,map,versions.Count);
    }

    void GuideSpecimen(int id,int map)
    {
        const float x=-74;
        var unit=FoeCatalog.Units[id];
        int saved=BestiaryLog.Read(id);
        Mark(S.Panel,x,0,610,598,Ink,Trim);
        Type(GuideName(id).ToUpperInvariant(),x,249,556,66,45,White,A.Center,true,2);
        string family=id>=19?T("Robot","Robot"):T("Stwór","Creature");
        string info=family+"    /    "+GuideRank(unit.rank)+"    /    "+GuideMass(unit.weight);
        Type(info,x,195,554,44,28,GuideColor(unit.rank),A.Center);
        var view=Node("Guide.Portrait",x,-2,560,336).gameObject;
        view.AddComponent<RawImage>();
        view.AddComponent<BestiaryPortrait>().Show(id,map);
        Type(T("Przeciągnij, aby obrócić model","Drag to rotate"),x,-192,548,38,23,Pale,A.Center,false);
        Bar(x,-215,546,2,Trim);
        if(saved==0)
            Type(T("Traf ten gatunek, by go odkryć.","Hit this species to log a discovery."),x,-254,543,48,28,Pale,A.Center);
        else
        {
            Type(T("ODKRYTO","DISCOVERED"),-230,-254,234,50,27,Aqua);
            Type(T("Pokonano","Defeated")+"   "+(saved-1),46,-254,303,50,29,White,A.MidlineRight);
        }
    }

    void GuideAttacks(int id,int map,int count)
    {
        const float x=581;
        var moves=GuideMoves(id,map);
        Mark(S.Panel,x,0,667,598,Ink,Trim);
        if(moves.Length==4)
        {
            Type(guidePhases?T("FAZY I UNIKI","PHASES AND DODGES"):T("ATAKI I UNIKI","ATTACKS AND DODGES"),
                x-103,256,399,55,28,White,A.Center,true,2);
            Press("Guide.Phases",guidePhases?T("Ataki","Attacks"):T("Fazy II i III","Phases II & III"),
                x+207,256,192,52,()=>{guidePhases=!guidePhases;Draw(GuideTab);});
            if(guidePhases)moves=BossPhases.For(id,map).specials;
        }
        else Type(T("ATAKI I SŁABE PUNKTY","ATTACKS AND COUNTERS"),x,256,604,55,33,White,A.Center,true,2);
        string subtitle=map==0?T(FoeCatalog.Units[id].weapon,GuideWeapons[id])
            : $"{map:00}   /   "+ColonyPath.BossName(map,id==FoeEncounters.PressId?5:0);
        if(count>1)
        {
            Press("Guide.Variant","",x,193,608,64,()=>{guideVariant=(guideVariant+1)%count;Draw(GuideTab);});
            Type(subtitle,x-52,193,451,51,28,Aqua);
            Type((guideVariant+1)+"/"+count,x+209,193,87,45,26,Pale,A.Center);
            Mark(S.Forward,x+272,193,31,31,Aqua);
        }
        else Type(subtitle,x,193,600,50,29,Aqua,A.Center);
        bool boss=moves.Length==4;
        float stride=boss?109:218;
        for(int i=0;i<moves.Length;i++)
        {
            var move=moves[i];
            float y=149-stride*(i+.5f);
            Bar(x,y+stride*.5f,600,2,Trim);
            float offset=boss?29:75;
            string label=move is BossMove ? T("FAZA ","PHASE ")+(i==0?"II   /   2/3":"III   /   1/3")
                +T(" PŻ I PANCERZA"," HP AND ARMOR") : GuideStyle(move.kind).ToUpperInvariant();
            Type(label,x-66,y+offset,468,32,23,Gold,
                 A.MidlineLeft,true,2);
            Type($"{i+1:00}",x+251,y+offset,94,32,23,Pale,A.MidlineRight);
            Type(move.Name,x,y+(boss?-1:30),600,39,boss?30:36,White);
            if(!boss)
            {
                float delay=move is BossMove?move.delay*(1-.09f*(i+1)):move.delay;
                string detail=T("Przygotowanie","Wind-up")+"   "+delay.ToString("0.##")+" s";
                if(move.count>1)detail+=T("     /     Seria","     /     Burst")+"   ×"+move.count;
                Type(detail,x,y-18,600,42,27,Pale,A.MidlineLeft,false);
            }
            Type(GuideCounter(move),x,y-(boss?33:67),600,38,boss?26:29,Aqua,A.MidlineLeft,false);
        }
    }

#if UNITY_EDITOR
    internal void VerifyBestiary()
    {
        static void Check(bool test,string step)
        {
            if(!test)throw new System.InvalidOperationException("Frontier / Bestiary / "+step);
        }
        BestiaryLog.Verify();
        int species=FoeCatalog.Units.Length;
        Check(GuideOrder.Length==species && GuideNames.Length==species && GuideWeapons.Length==species,"catalog");
        var ids=new HashSet<int>();
        var moves=new HashSet<string>();
        foreach(int id in GuideOrder)
        {
            Check(id>=0 && id<species && ids.Add(id) && !string.IsNullOrEmpty(GuideName(id)),"species "+id);
            foreach(int map in GuideVersions(id))
            {
                foreach(var move in GuideMoves(id,map))
                    Check(moves.Add(move.pl) && !string.IsNullOrEmpty(GuideCounter(move)),"counter "+move.Name);
                if(FoeCatalog.Units[id].rank==3)
                    foreach(var move in BossPhases.For(id,map).specials)
                        Check(moves.Add(move.pl) && !string.IsNullOrEmpty(GuideCounter(move)),"phase "+move.Name);
            }
        }
        int expected=FoeCatalog.Press.Length+FoeCatalog.Bosses.Length*6;
        foreach(var unit in FoeCatalog.Units)expected+=unit.kit.Length;
        Check(moves.Count==expected,"incomplete attack list");
        if(!deckRoot || tab!=0 || Time.timeScale!=0)return;
        int previousId=guideId, priorFilter=guideFilter, priorVariant=guideVariant;
        bool priorPhases=guidePhases;
        void Tap(string id)
        {
            var node=stage.Find(id);
            Check(node,id);
            node.GetComponent<Button>().onClick.Invoke();
        }
        try
        {
            guideFilter=0;
            SelectSpecimen(GuideOrder[0]);
            var texture=stage.Find("Guide.Portrait").GetComponent<RawImage>().texture;
            Check(texture && texture.width>0,"missing preview");
            Tap("Guide.Prev");
            Check(stage.Find("Guide.Unit."+GuideOrder[species-1]),"last page");
            Tap("Guide.Next");
            Check(guideId==GuideOrder[0],"page wrap");
            Tap("Guide.Filter.2");
            Tap("Guide.Unit.20");
            Tap("Guide.Variant");
            Check(GuideVersions(guideId)[guideVariant]==7,"boss variant");
            Tap("Guide.Variant");
            Tap("Guide.Variant");
            Check(GuideVersions(guideId)[guideVariant]==11,"Overseer variant");
            Tap("Guide.Variant");
            Check(GuideVersions(guideId)[guideVariant]==12,"Curator variant");
            Tap("Guide.Variant");
            Check(GuideVersions(guideId)[guideVariant]==13,"Smelter variant");
            Tap("Guide.Variant");
            Tap("Guide.Variant");
            Check(GuideVersions(guideId)[guideVariant]==15,"Frost Warden variant");
            Tap("Guide.Variant");
            Check(GuideVersions(guideId)[guideVariant]==16,"Commandant variant");
            Tap("Guide.Phases");
            Check(guidePhases,"phase counters");
            Tap("Guide.Phases");
            Check(!guidePhases,"basic attacks");
            Check(Time.timeScale==0,"mission clock");
            Debug.Log($"Frontier / Bestiary / OK / {species} species, {moves.Count} attacks, counters, pagination, portraits and boss variants");
        }
        finally
        {
            guideId=previousId;guideFilter=priorFilter;guideVariant=priorVariant;
            guidePhases=priorPhases;
            Draw(0);
        }
    }
#endif
}
}
