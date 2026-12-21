namespace Frontier.Campaign
{
using System;
using System.Collections.Generic;
using TMPro;
using UnityEngine;
using UnityEngine.UI;
using K=FieldProp.Kind;

// One independent main chain and one optional contract on each world.
// The same node owns the model, collision, action and navigation target.
public sealed partial class FieldJobs : MonoBehaviour
{
    sealed class Job
    {
        public FieldProp model;
        public BoxCollider box;
        public K kind;
        public string pl,en;
        public int circuit;
        public float seconds;
        public bool onDeck;
        // Combat objectives belong to the existing damage system. Never
        // overlay a second collider or allow the use key to destroy them.
        public Transform subject;
        public Vector3 anchor;
        public bool Combat=>!model;
        public Vector3 Pos=>box?box.transform.position:subject?subject.position:anchor;
        public float Pin=>model?model.MarkerHeight:2.86f;
        public string Text=>T(pl,en);
        public bool Item=>model && model.Collect;
        public float Reach=>kind==K.Shuttle ? 5.6f : 3.65f;
        public bool InReach(Vector3 centre)=>Vector3.Distance(centre-Vector3.up,Pos)<=Reach &&
            (!onDeck || GantryGuard.Surface(centre)==GantryGuard.Rise);
    }
    readonly List<Job> route=new(10), rescue=new(4);
    Job main=>Step<route.Count?route[Step]:null;
    Job optional=>SideStep<rescue.Count?rescue[SideStep]:null;
    Job Active,nearest;
    PlayerHealth hero;
    HangarBreakable jammer;
    bool sealedDeck;
    Camera eye;
    HangarRoutes grid;
    ColonyWorks works;
    int map,variant;
    internal int Variant=>variant;
    const int FoundrySupplies=20;
    bool Escort=>map==2 && variant==1;
    bool deployed;
    float held,until,nextRead;
    string note;
    string who,requestPL,requestEN;
    bool puzzle,done;
    FieldDialogue dialogue;
    static FieldJobs owner;
    float protectUntil,nextPing,serum=45;
    bool rescueUsed;
    public static FieldJobs Current=>owner && !owner.done?owner:null;
    public static FieldJobs For(PlayerHealth player)=>Current && owner.hero==player?owner:null;
    public bool PassedModule=>map==2 && !Open && hero.transform.position.z>main.Pos.z+7;
    public string Caption(bool side)
    {
        Job j=side?optional:main;
        if(j==null)return null;
        if(side && sealedDeck)return T("Zamknięte","Locked");
        string action=!j.Combat && j.kind==K.Survivor
            ? SideStep==0 ? T("Porozmawiaj","Talk")+" · "+who : T("Wróć","Return")+" · "+who
            : j.Text;
        int n=side?rescue.Count:route.Count;
        return n==1?action:$"{(side?SideStep:Step)+1}/{n} · {action}";
    }
    public bool Talking=>dialogue && dialogue.isActiveAndEnabled;
    public static bool Protected(PlayerHealth player)=>owner && owner.hero==player &&
        !owner.done && (owner.Talking || Time.time<owner.protectUntil);
    public int Step {get;private set;}
    public int SideStep {get;private set;}
    public bool Open=>Step==route.Count;
    public bool Helped=>SideStep==rescue.Count;
    public bool Defending=>Active!=null;
    public string Goal=>main==null?null:$"{Step+1}/{route.Count}   {main.Text}";
    public float Range=>main==null?0:Distance(main);
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);
    float Distance(Job j)=>Vector3.Distance(hero.transform.position-Vector3.up,j.Pos);

    // From the player's feet to the live interaction point, including height.
    // Convoy and combat steps can move, so positions must never be cached.
    internal int Metres(bool side)
    {
        Job target=side?optional:main;
        return target==null || !hero || done || (side && sealedDeck)
            ? -1 : Mathf.RoundToInt(Distance(target));
    }
#if UNITY_EDITOR
    internal bool GalleryMarkers;

    // Run after the deployment checks, just before unloading Khepri.
    // Complete actual combat and pickup callbacks with a separate in-memory pilot.
    internal void VerifySettlement(bool preview)
    {
        if(variant!=0)return;
        if(map!=2 || !MissionTravel.Busy || Time.timeScale!=0 || Open || Helped)
            throw new InvalidOperationException("Settlement checks require a fresh, paused test scene");
        var save=hero;
        var isolated=new GameObject("Contracts / Khepri probe");
        isolated.SetActive(false);
        var random=UnityEngine.Random.state;
        try
        {
            var pilot=PlayerProgression.TestCareer(isolated);
            hero=isolated.AddComponent<PlayerHealth>();
            UnityEngine.Random.InitState(1712);
            Finish(optional);
            if(SideStep!=1 || Helped || pilot.Contracts.TotalCredits!=0)
                throw new InvalidOperationException("Early fuel reward");
            jammer.DamageBy(999);
            jammer.DamageBy(999);
            if(!Open || Helped || pilot.Contracts.TotalCredits!=MissionContracts.Credits(map,false))
                throw new InvalidOperationException("Jammer reward");
            Finish(optional);
            long payout=MissionContracts.Credits(map,false)+MissionContracts.Credits(map,true);
            long xp=MissionContracts.XP(map,false)+MissionContracts.XP(map,true);
            if(!Helped || pilot.Stock.credits!=19+payout || pilot.ExperienceEarned!=xp)
                throw new InvalidOperationException("Fuel reward");
            pilot.CompleteRound(0);
            pilot.CompleteRound(0);
            if(pilot.Stock.credits!=19+payout+pilot.Chest.credits || pilot.ExperienceEarned!=xp)
                throw new InvalidOperationException("Settlement repeated at extraction");
            Debug.Log($"Frontier / Khepri / OK / jammer, both pickups, {xp} XP, {payout} CR once, chest awarded={pilot.Chest.Awarded}");
            if(preview)RoundRewardsView.Show(pilot.Chest,pilot.Drops,pilot.Level,xp,0,
                T("Khepri  /  Test nagród","Khepri  /  Reward test"),T("Kontynuuj","Continue"),()=>{},career:pilot);
        }
        finally
        {
            hero=save;
            UnityEngine.Random.state=random;
            Destroy(isolated);
        }
    }

    Vector3 TestTarget(bool side)
    {
        Job j=side?optional:main;
        int mask=LayerMask.GetMask("ArenaObstacle");
        Vector3 offset=(map==1?Vector3.right:Vector3.forward)*(j.Combat?3:j.kind==K.Shuttle?3.7f:2.1f);
        for(int i=0;i<16;i++)
        {
            Vector3 p=j.Pos-Quaternion.Euler(0,i*22.5f,0)*offset;
            p.y=1+CommandBridge.Surface(j.onDeck?p+Vector3.up:p);
            if(!Physics.CheckSphere(p,.51f,mask,QueryTriggerInteraction.Ignore) && j.InReach(p))return p;
        }
        throw new InvalidOperationException($"Map {map}, {j.pl} at {j.Pos} has no clear approach");
    }

    internal static void Verify()
    {
        MissionVariants.Verify();
        for(int n=1;n<=MissionTravel.MapCount;n++)
        {
            if(string.IsNullOrEmpty(MissionContracts.Title(n,false)) || string.IsNullOrEmpty(MissionContracts.Title(n,true)) ||
                MissionContracts.XP(n,false)<=0 || MissionContracts.XP(n,true)<=0 ||
                MissionContracts.Credits(n,false)<=0 || MissionContracts.Credits(n,true)<=0)
                throw new InvalidOperationException($"Missing contract or prize on map {n}");
        }
    }

    // Inspect both sequences on the built map. No Finish, combat, events,
    // grant or save. Restore both cursors even if a check fails.
    internal void VerifyLive()
    {
        void Require(bool ok,string part)
        {
            if(!ok)throw new InvalidOperationException($"Map {map} / {Step}.{SideStep} / {part}");
        }
        Require(Current==this && For(hero)==this,"inactive objectives");
        Require(Metres(false)>=0 && Metres(true)>=0,"two active objective distances");
        Require(map==MissionTravel.Map && hero.TryGetComponent(out PlayerProgression pilot) &&
            pilot.Contracts.TotalCredits==0 && Step==0 && SideStep==0,"objectives carried over from prior scene");
        Require(variant==MissionVariants.Index(map) && MissionContracts.Title(map,true,variant)==MissionContracts.Title(map,true),"preview mismatch");
        Require(route.Count==Mathf.Max(1,map-2) && rescue.Count==(Escort?5:map==1?1:map<=3?2:map>=8?4:3),"chain length");
        if(map>=11)
        {
            Require(route[route.Count-1].Pos.z-DuneWorld.Origin<ColonyPath.Final,"final objective beyond locked gate");
            Require(rescue[0].kind==K.Survivor && rescue[0].model==rescue[3].model &&
                !string.IsNullOrEmpty(Reply()) && !string.IsNullOrEmpty(Benefit()),"survivor hand-off");
        }
        if(map==16)
        {
            Require(route[2].kind==K.Console && route[2].circuit==2 && route[12].kind==K.CommandKey &&
                route[12].Item && route[9].seconds==10 && route[13].kind==K.Beacon && route[13].seconds==13,
                "arsenal override and shutdown");
            for(int i=0;i<route.Count;i++)
            {
                Require(route[i].onDeck==(i==2 || i==12),"arsenal deck "+i);
                if(i>0)Require(route[i].Pos.z>route[i-1].Pos.z && !string.IsNullOrEmpty(SignalFromArsenal(i)),"arsenal route "+i);
            }
            Require(variant switch {
                0=>rescue[1].kind==K.Archive && rescue[2].kind==K.Scanner && rescue[2].circuit==-3,
                1=>rescue[1].kind==K.Cell && rescue[2].kind==K.Console && rescue[2].circuit==3,
                _=>rescue[1].kind==K.Drone && rescue[2].kind==K.Beacon && rescue[2].seconds==9
            },"quartermaster's assignment");
            Require(ArenaShield(16,50,100)==0 && ArenaShield(16,49,100)==4,"emergency shield threshold");
        }
        if(map==15)
        {
            Require(route[0].kind==K.Scanner && route[4].kind==K.Generator && route[8].kind==K.Valve &&
                route[12].kind==K.Beacon,"polar power and evacuation");
            for(int i=9;i<=10;i++)
            {
                Job pod=route[i];
                Require(pod.kind==K.CryoPod && !pod.Item && Mathf.FloorToInt((pod.Pos.z-DuneWorld.Origin)/50)==i-1 &&
                    DefenceTime(pod,false)==(i==9?10:13) && DefenceTime(pod,true)==pod.seconds-3,"cryo ward "+(i-8));
            }
            Require(variant switch {
                0=>rescue[1].kind==K.Archive && rescue[2].circuit==-3,
                1=>rescue[1].kind==K.FuelPack && rescue[2].circuit==3,
                _=>rescue[1].kind==K.Drone && DefenceTime(rescue[2],true)==9
            },"Mira's rescue operation");
        }
        if(map==14 && variant==0)Require(works && rescue[2].kind==K.Console,"tram power cut");
        if(map==13)
        {
            for(int i=0;i<route.Count;i++)
                Require(Mathf.FloorToInt((route[i].Pos.z-DuneWorld.Origin)/50)==i,"foundry sector "+(i+1));
            Require(route[4].kind==K.Reactor && route[8].kind==K.Furnace &&
                route[9].seconds>0 && route[10].circuit==4,"production line");
            Require(rescue[1].Item && !rescue[2].Item && rescue[2].kind!=K.Survivor,"foundry hand-off");
        }
        Physics.SyncTransforms();
        int savedMain=Step,savedSide=SideStep;
        try
        {
            Step=SideStep=0;
            if(map==15)
            {
                string alone=SignalFromStation(11);
                SideStep=rescue.Count;
                Require(SignalFromStation(11)!=alone,"personal rescue message");
                SideStep=0;
            }
            foreach(bool second in new[]{false,true})
            {
                var chain=second?rescue:route;
                for(int index=0;index<chain.Count;index++)
                {
                    if(second)SideStep=index;else Step=index;
                    Job j=chain[index];
                    Require((second?optional:main)==j && !string.IsNullOrEmpty(Caption(second)) &&
                        !string.IsNullOrEmpty(j.pl) && !string.IsNullOrEmpty(j.en),"step");
                    Require(Metres(second)==Mathf.RoundToInt((j.Pos+Vector3.up-hero.transform.position).magnitude),"current 3D distance");
                    if(second && Escort)
                    {
                        Require(j.Combat && j.subject && convoy,"convoy stage");
                        continue;
                    }
                    if(!second && (map==2 || map==3))
                        Require(j.Combat && j.subject && (map==3 || (jammer && !jammer.Broken)),"combat target");
                    else Require(j.box && j.model && (j.seconds<=0 || works),"interactive target");
                    Vector3 approach=TestTarget(second);
                    if(j.onDeck)
                    {
                        // CheckGantries walks through both the centre line and the gallery end at x=-8.
                        Vector3 below=ColonyPath.Point(j.Pos.z-DuneWorld.Origin,j.kind==K.CommandKey?-8:0);
                        Vector3 above=below+Vector3.up*GantryGuard.Rise;
                        int obstacles=LayerMask.GetMask("ArenaObstacle");
                        Require(Mathf.Abs(j.box.bounds.min.y-GantryGuard.Rise)<.01f &&
                            Mathf.Abs(approach.y-(GantryGuard.Rise+1))<.01f && j.InReach(above) &&
                            !Physics.CheckSphere(above,.51f,obstacles,QueryTriggerInteraction.Ignore) &&
                            Physics.Linecast(below,above,LayerMask.GetMask("Ground")),"upper approach");
                        Require(!j.InReach(below) && !j.InReach(below+Vector3.up*FrontierMotion.JumpHeight) &&
                            !Physics.CheckSphere(below,.51f,obstacles,QueryTriggerInteraction.Ignore),
                            "lower floor clear, no use through grating");
                    }
                }
                if(second)SideStep=chain.Count;else Step=chain.Count;
                Require(Open && Helped==second && Caption(second)==null && Metres(second)<0,"independent completion");
                if(!second)Require(Metres(true)>=0,"side distance after main completion");
            }
        }
        finally { Step=savedMain;SideStep=savedSide; }
        if(convoy)convoy.Verify();
        Debug.Log($"Frontier / Objectives / OK / {map} / {route.Count} + {rescue.Count} / variant {variant}");
    }
#endif
    public void Begin(PlayerHealth explorer, HangarRoutes routes,ColonyWorks gate,Camera camera)
    {
        hero=explorer;grid=routes;works=gate;
        eye=camera;map=MissionTravel.Map;owner=this;
        variant=MissionVariants.Index(map);
        Physics.SyncTransforms();
        // Keep props clear of checkpoints, ambush cover and patrols.
        Job Add(K kind,float z,float x,string pl,string en,int circuit=0,float seconds=0,bool onDeck=false)
        {
            var obj=new GameObject("Site."+kind+"."+z){layer=LayerMask.NameToLayer("ArenaObstacle")};
            obj.transform.SetParent(transform,false);
            obj.transform.position=onDeck?ColonyPath.Point(z,x)+Vector3.up*(GantryGuard.Rise-1):
                (map<=3 || map>=11)?ClearSite(z,x):ColonyPath.Point(z,x)-Vector3.up;
            if(map==1)obj.transform.rotation=Quaternion.Euler(0,90,0);
            var model=obj.AddComponent<FieldProp>();
            model.Build(kind,map);
            if(kind==K.Survivor)model.FaceVisitor(hero.transform);
            var col=obj.AddComponent<BoxCollider>();
            float w=kind==K.Shuttle?4.8f:kind==K.Survivor?.85f:1.55f;
            float y=Mathf.Clamp(model.MarkerHeight-.26f,.6f,2.77f);
            // Stairs need a navigation footprint at ground level. A gantry must stay passable underneath.
            float height=onDeck?0:Mathf.Max(0,obj.transform.position.y);
            col.center=Vector3.up*((y-height)*.5f);col.size=new Vector3(w,y+height,w);
            return new Job{model=model,box=col,kind=kind,pl=pl,en=en,circuit=circuit,seconds=seconds,onDeck=onDeck};
        }
        void Task(K kind,int sector,string pl,string en,int panel=0,float defend=0)
        {
            float x=route.Count%2==0?7.45f:-7.45f;
            if(map>=6 && (map+sector)%4==2)x=-x;
            route.Add(Add(kind,sector*50-7,x,pl,en,panel,defend));
        }
        void SideJob(MissionVariants.Action action,float z,float x)
        {
            rescue.Add(Add(action.kind,z,x,action.pl,action.en,action.circuit,action.seconds));
        }
        void Aid(string npc,MissionVariants.Story story)
        {
            who=npc;requestPL=story.request;requestEN=story.requestEN;
            float meetup=map switch {14=>74,5=>31,6=>58,7=>12,8=>54,9=>85,10=>71,>=11=>66,_=>11};
            float lateral=map switch {14=>-7.9f,5=>-9.2f,6=>-7.5f,7=>6.9f,8=>-8,9=>-8,10=>-8.8f,>=11=>-7.55f,_=>-5.7f};
            // Each traveller stays at their original post for the hand-off.
            rescue.Add(Add(K.Survivor,meetup,lateral,"Porozmawiaj","Talk"));
            SideJob(story.first,map<=5?64:map<9?111:161,7.85f);
            if(map>=8)SideJob(story.second,map==8?78:106,-8.25f);
            Job start=rescue[0];
            rescue.Add(new Job{model=start.model,box=start.box,kind=K.Survivor,
                pl=variant==0 && map!=14?"Przekaż znalezisko":"Zdaj raport",en=variant==0 && map!=14?"Hand over the item":"Report back"});
        }
        var offer=MissionVariants.Get(map,variant);
        switch(map){
        case 1:
            route.Add(Add(K.Console,106,-3.18f,"Zgraj dane lotu","Download flight data",1));
            SideJob(offer.first,61,3.8f);
            break;
        case 2:
            var site=ClearSite(168,-5);
            jammer=FieldHazards.Spawn(site,HazardKind.Module);
            route.Add(new Job {anchor=site,subject=jammer.transform,pl="Zniszcz zagłuszacz",en="Shoot the jammer"});
            jammer.Destroyed+=JammerDown;
            if(Escort)BeginConvoy();
            else
            {
                SideJob(offer.first,55,5);
                SideJob(offer.second,104,-6);
            }
            break;
        case 3:
            route.Add(new Job {anchor=ColonyPath.Point(225),pl="Pokonaj Prasę",en="Defeat the press"});
            SideJob(offer.first,61,-7);
            SideJob(offer.second,143,7);
            break;
        case 4:
            Task(K.Cell,1,"Zabierz ogniwo","Collect the power cell");
            Task(K.Generator,4,"Napraw generator","Repair the generator",1);
            Aid("Ira",offer);
            break;
        case 5:
            Task(K.Sample,1,"Pobierz próbkę wody","Collect a water sample");
            Task(K.Valve,3,"Otwórz zawór","Open the valve");
            Task(K.Beacon,5,"Chroń filtr wody","Defend the water filter",0,6);
            Aid("Milo",offer);
            break;
        case 6:
            Task(K.Scanner,1,"Skanuj sygnał SOS","Scan the SOS",-1);
            Task(K.Cell,2,"Odbierz akumulator","Collect the battery");
            Task(K.Shuttle,5,"Napraw statek","Repair the shuttle",2);
            Task(K.Beacon,7,"Osłoń ewakuację","Cover the evacuation",0,8);
            Aid("Kai",offer);
            break;
        case 7:
            Task(K.Valve,1,"Odetnij dopływ lawy","Shut off the lava");
            Task(K.Case,2,"Weź chłodziwo","Collect coolant");
            Task(K.Generator,4,"Uruchom chłodnię","Start the cooler",2);
            Task(K.Console,6,"Chroń sterownik","Defend the controller",0,9);
            Task(K.Valve,8,"Upuść ciśnienie","Release pressure");
            Aid("Nia",offer);
            break;
        case 8:
            Task(K.Scanner,1,"Skanuj wraki","Scan the wrecks",-2);
            Task(K.Archive,2,"Zabierz rejestrator","Take the flight recorder");
            Task(K.Drone,4,"Wyślij drona","Deploy the drone",2);
            Task(K.Cell,5,"Znajdź zasilacz","Find a power pack");
            Task(K.Shuttle,7,"Napraw transportowiec","Repair the transport",3);
            Task(K.Beacon,9,"Chroń dok","Defend the dock",0,10);
            Aid("Teo",offer);
            break;
        case 9:
            Task(K.Sample,1,"Zbierz zarodniki","Collect spores");
            Task(K.Console,2,"Analizuj próbkę","Analyse the sample",-2);
            Task(K.Valve,3,"Odblokuj odpływ","Open the drain");
            Task(K.Sample,5,"Pobierz enzym","Extract the enzyme");
            Task(K.Reactor,7,"Chroń syntezę","Protect synthesis",0,11);
            Task(K.Drone,8,"Wyślij antidotum","Send the antidote",3);
            Task(K.Beacon,10,"Oczyść tunel","Purge the tunnel",0,8);
            Aid("Ada",offer);
            break;
        case 10:
            Task(K.Archive,1,"Odzyskaj klucz","Retrieve the key");
            Task(K.Console,2,"Złam szyfr","Break the cipher",-3);
            Task(K.Cell,3,"Zabierz ogniwo rdzenia","Take a core cell");
            Task(K.Generator,5,"Chroń węzeł","Defend the node",0,10);
            Task(K.Drone,6,"Przeprogramuj drona","Reprogram the drone",3);
            Task(K.Archive,8,"Przejmij kod","Take the override");
            Task(K.Reactor,9,"Odłącz matrycę","Disconnect the matrix",4);
            Task(K.Beacon,11,"Chroń nadajnik","Defend the uplink",0,14);
            Aid("Sol",offer);
            break;
        case 11:
            Task(K.Scanner,1,"Namierz zwarcie","Trace the short circuit",-3);
            Task(K.Valve,2,"Odetnij dopływ paliwa","Shut off the fuel");
            Task(K.Case,3,"Zabierz bezpieczniki","Get the fuses");
            Task(K.Generator,4,"Podłącz prąd w garażach","Power the garages",3);
            Task(K.Cell,5,"Odzyskaj ogniwo z wraku","Salvage a power cell");
            Task(K.Console,7,"Broń rozdzielni","Guard the substation",0,10);
            Task(K.Drone,8,"Wyślij drona do mieszkań","Send a drone to the flats",2);
            Task(K.Reactor,9,"Uruchom reaktor osady","Restart the reactor",4);
            Task(K.Beacon,11,"Obroń przekaźnik","Defend the relay",0,14);
            Aid("Runa",offer);
            break;
        case 12:
            Task(K.Console,1,"Otwórz oddział","Open the ward",2);
            Task(K.Archive,2,"Zabierz listę pacjentów","Take the patient list");
            Task(K.Scanner,3,"Wykryj źródło skażenia","Locate contamination",-3);
            Task(K.Sample,4,"Pobierz wymaz","Take a swab");
            Task(K.Reactor,5,"Osłoń sterylizator","Guard the sterilizer",0,10);
            Task(K.Valve,6,"Odetnij nawiew","Shut off the vent");
            Task(K.Generator,7,"Zasil windy medyczne","Power the medical lifts",3);
            Task(K.Drone,8,"Wyślij drona po nosze","Send for stretchers",2);
            Task(K.Beacon,9,"Obroń strefę ewakuacji","Defend the evacuation zone",0,14);
            Task(K.Console,11,"Uruchom kapsuły","Launch the pods",4);
            Aid("Lena",offer);
            break;
        case 13:
            Task(K.Console,1,"Odblokuj śluzę dostaw","Unlock the freight airlock",2);
            Task(K.Archive,2,"Zabierz rejestr ważeń","Take the weighbridge log");
            Task(K.Scanner,3,"Namierz sygnał SI","Trace the AI signal",-3);
            Task(K.Generator,4,"Broń zasilania awaryjnego","Guard backup power",0,10);
            Task(K.Reactor,5,"Odłącz linię dronów","Shut down the drone line",3);
            Task(K.Valve,6,"Otwórz obieg chłodzenia","Open the coolant loop");
            Task(K.Cell,7,"Zabierz ogniwo zapłonowe","Collect the ignition cell");
            Task(K.Drone,8,"Dostarcz ogniwo do pieców","Send the cell to the furnaces",2);
            Task(K.Furnace,9,"Rozpal piece indukcyjne","Fire up the furnaces",3);
            Task(K.Beacon,10,"Osłoń pierwszy wytop","Guard the first melt",0,14);
            Task(K.Console,11,"Oddaj sterowanie załodze","Return control to the crew",4);
            Aid("Igor",offer);
            break;
        case 14:
            route.Add(Add(K.Archive,22,6.7f,"Zabierz listę częstotliwości","Take the frequency list"));
            Task(K.Scanner,1,"Namierz fałszywy alarm","Trace the false alarm",-2);
            Task(K.Console,2,"Odblokuj linię kurierską","Unlock the courier line",2);
            Task(K.Drone,3,"Wyślij sondę do głośników","Probe the loudspeakers",3);
            Task(K.Case,4,"Odbierz filtr sygnału","Collect the signal filter");
            Task(K.Generator,5,"Broń podstacji","Guard the substation",0,10);
            Task(K.Cell,6,"Wyjmij ogniwo wzmacniacza","Remove the amplifier cell");
            Task(K.Valve,7,"Schłodź przewody metra","Cool the metro lines");
            Task(K.Console,8,"Przekieruj transmisję","Reroute the transmission",-3);
            Task(K.Sample,9,"Pobierz próbkę przynęty","Sample the lure");
            Task(K.Beacon,10,"Osłoń sygnał zastępczy","Guard the decoy signal",0,13);
            Task(K.Reactor,11,"Odłącz syreny łowców","Disconnect the hunting sirens",4);
            Aid("Ewa",offer);
            break;
        case 15:
            route.Add(Add(K.Scanner,22,6.7f,"Dostrój odbiornik SOS","Tune the SOS receiver",-2));
            Task(K.Archive,1,"Odczytaj raport ewakuacji","Read the evacuation report");
            Task(K.Valve,2,"Zamknij uszkodzony obieg","Isolate the ruptured line");
            Task(K.Cell,3,"Zabierz ogniwo rozruchowe","Take the starter cell");
            Task(K.Generator,4,"Zasil kriokomory","Power the cryo wards",3);
            Task(K.Console,5,"Odbierz SI kontrolę nad stacją","Override AI control",3);
            Task(K.Scanner,6,"Sprawdź tętno kolonistów","Check the colonists' pulses",-3);
            Task(K.Drone,7,"Wyślij drona z lekami","Launch the medical drone",2);
            Task(K.Valve,8,"Otwórz dopływ ciepła","Open the heating valve");
            Task(K.CryoPod,9,"Osłoń wybudzanie grupy A","Guard group A as they wake",0,10);
            Task(K.CryoPod,10,"Osłoń wybudzanie grupy B","Guard group B as they wake",0,13);
            route.Add(Add(K.Console,522,-6.7f,"Włącz światła lądowiska","Turn on the landing lights",4));
            Task(K.Beacon,11,"Daj promowi sygnał do lądowania","Send the landing signal",-3);
            Aid("Mira",offer);
            break;
        case 16:
            route.Add(Add(K.Scanner,22,6.7f,"Zeskanuj etykietę skrzyni","Scan the crate label",-2));
            Task(K.Archive,1,"Zabierz list przewozowy","Take the waybill");
            route.Add(Add(K.Console,72.6f,1.68f,"Na kładce otwórz zbrojownię","Unlock armoury from gantry",2,onDeck:true));
            Task(K.Generator,2,"Odłącz taśmę załadunkową","Stop the loading belt");
            Task(K.Case,3,"Zabierz moduł łączności","Take the comms unit");
            Task(K.Console,4,"Przechwyć rozkaz ataku","Intercept the attack order",-3);
            Task(K.Valve,5,"Odetnij paliwo wyrzutni","Cut fuel to the launcher");
            Task(K.Drone,6,"Wyślij drona do konwoju","Send a drone to the convoy",2);
            Task(K.Cell,7,"Zabierz ogniwo rezerwowe","Take the spare cell");
            Task(K.Generator,8,"Osłoń rozruch agregatu","Guard generator start-up",0,10);
            Task(K.Archive,9,"Zdobądź szyfr dowództwa","Get the command cipher");
            Task(K.Console,10,"Przejmij łącze wyrzutni","Take over the launcher link",3);
            route.Add(Add(K.CommandKey,525,-9.5f,"Zabierz klucz z lewej galerii","Get the key on the left gallery",onDeck:true));
            Task(K.Beacon,11,"Broń nadajnika blokady","Defend the shutdown relay",0,13);
            Aid("Borys",offer);
            break;
        }
        MakeUI();
    }

    // Prefer a clear interaction arc on the approach side. Moving inside a
    // short level strip keeps every target on the original floor/terrace.
    Vector3 ClearSite(float depth,float offset)
    {
        int mask=LayerMask.GetMask("ArenaObstacle");
        Vector3 Position(float z,float x)=>map switch {
            1=>ShipMission.East(x,z),
            2=>new Vector3(DuneWorld.Center(z)+x,KhepriRoute.Floor(z),DuneWorld.Origin+z),
            _=>ColonyPath.Point(z,x)-Vector3.up
        };
        bool ClearPosts(Vector3 p)
        {
            if(map>=3)return true; // Planet guards are placed after these colliders.
            var group=map==1?AmbushLayout.Decks[depth>80?3:2]:AmbushLayout.Canyon;
            var point=new Vector2(p.x,p.z-(map==1?0:DuneWorld.Origin));
            foreach(var pad in group)if((point-pad).sqrMagnitude<5.29f)return false;
            return true;
        }
        Vector3 approach=map==1?Vector3.right:Vector3.forward;
        for(int pass=0;pass<2;pass++)
        for(int k=0;k<8;k++)
        for(int j=0;j<7;j++)
        {
            float x=offset+Mathf.Sign(offset)*((k+1)/2)*(k%2==0?1.32f:-1.32f);
            if(Mathf.Abs(x)<2.45f || Mathf.Abs(x)>8.95f)continue;
            float z=depth+((j+1)/2)*(j%2==0?1.24f:-1.24f);
            Vector3 p=Position(z,pass==0?x:-x);
            if(!ClearPosts(p))continue;
            if(Physics.CheckBox(p+Vector3.up*1.1f,new Vector3(1.02f,.98f,1.02f),
                Quaternion.identity,mask,QueryTriggerInteraction.Ignore))continue;
            if(!Physics.CheckSphere(p-approach*2.15f+Vector3.up,.76f,mask,QueryTriggerInteraction.Ignore))return p;
        }
        return Position(depth,offset);
    }
    internal void FollowPress(EnemyHealth press)
    {
        if(map==3 && !Open)main.subject=press.transform;
    }
    internal void PressDown()
    {
        if(map==3 && !Open)Finish(main);
    }
    void JammerDown()
    {
        if(map==2 && !Open)Finish(main);
    }
    internal void Sealed()
    {
        sealedDeck=true;
        nearest=null;
        if(canvas)canvas.enabled=false;
    }

    public void EndJobs()
    {
        done=true;
        if(dialogue)dialogue.Abort();
        if(canvas)canvas.gameObject.SetActive(false);
    }
    void Notify(string msg,float sec=3.6f){note=msg;until=Time.time+sec;nextRead=0;}
    void Use()
    {
        if(Time.timeScale<=0 || done || hero.IsDead || puzzle || Talking || ShuttleFlight.Active || MissionTravel.Busy || Active!=null)return;
        var job=nearest;
        if(job==null || (job!=main && job!=optional) || !job.InReach(hero.transform.position))return;
        nearest=null;
        if(job.kind==K.Survivor){
            bool handover=SideStep!=0;
            canvas.enabled=false;
            string goal=handover?Benefit():rescue[1].Text;
            if(!handover && map>=13)goal+="\n"+Benefit();
            dialogue=FieldDialogue.Open(job.model, map,who,handover?Reply():T(requestPL,requestEN),
                goal,handover,()=>{
                dialogue=null;
                if(!this || done || !hero || hero.IsDead || MissionTravel.Busy)return;
                protectUntil=Mathf.Max(protectUntil,Time.time+1);
                Finish(job);
            });
        }else if(job.seconds>0){
            ScoutMotion.Interact(hero,job.Pos,false);
            held=0;Active=job;until=0;works.DefenceRing(job.Pos,true);
            if(map==11 && Helped && job==main)protectUntil=Time.time+5;
            HangarSignals.Emit(HangarSignals.Cue.Warning);
        } else if(job.circuit!=0){
            puzzle=true;
            void Result(bool ok){puzzle=false;if(ok && this && !done)Finish(job);}
            if(job.circuit<0)SignalPanel.Open(-job.circuit,Result);
            else CircuitPanel.Open(job.circuit,Result);
        } else Finish(job);
    }

    string Award(bool side)
    {
        bool paid=MissionContracts.Complete(hero,side);
        if(!hero.TryGetComponent(out PlayerProgression progress))return string.Empty;
        string receipt=progress.Contracts.Receipt(side);
        // Only a new hand-in can add cargo. As with the hidden cache, a
        // successful extraction is required before it goes into storage.
        if(paid && side && map==13)
        {
            progress.CollectCache(FoundrySupplies);
            receipt+="   +"+FoundrySupplies+T(" mat."," supplies");
        }
        return receipt;
    }

    static float DefenceTime(Job job,bool aided)=>aided && job.kind==K.CryoPod ? job.seconds-3 : job.seconds;

    void Finish(Job j)
    {
        if(done || j==null || j!=main && j!=optional)return;
        // Animate confirmed actions only. Combat callbacks and timed defence
        // completions can fire while the player is far from the device.
        if(j.seconds<=0 && (!j.Combat || j.circuit!=0) && (j.kind!=K.Survivor || SideStep>0))
            ScoutMotion.Interact(hero,j.Pos,j.Item);
        if(j.Item || j.kind==K.Shuttle || j.kind==K.Drone){
            var bounds=j.box.bounds;
            j.box.enabled=false;grid.RefreshArea(bounds);
        }
        if(j.model && (j.kind!=K.Survivor || SideStep>0))j.model.Complete();
        if(j==main){
            Step++;
            // Brief protection on the last objective must not automatically
            // count as the two successive dodges needed to expose the boss.
            if(Helped && map==6) protectUntil=Time.time+(Open ? 3 : 6);
            if(Helped && map==8) hero.FieldAid(18);
            if(Open){
                if(works)works.Open(grid);
                Notify(T("Główne ukończone   ","Main completed   ")+Award(false));
            }else if(map==16)Notify(SignalFromArsenal(Step));
            else if(map==15)Notify(SignalFromStation(Step));
            else Notify(T("Etap wykonany","Stage complete")+
                (Helped && map==6?T("   Osłona 6 s","   Shield 6 s"):Helped && map==8?T("   +18 PŻ","   +18 HP"):""),1.8f);
        } else {
            SideStep++;
            if(map==14 && variant==0 && j.kind==K.Console && works)works.BrakeTrams();
            if(Helped){
                string earned=Award(true);
                if(map>=4)hero.FieldAid(35);
                if(map==7)foreach(var job in route)if(job.seconds>0)job.seconds=Mathf.Max(3,job.seconds-3);
                Notify((map>=4?who+"   ":T("Poboczne   ","Optional   "))+earned+
                    (map>=4?T("   +35 PŻ","   +35 HP"):""));
            } else Notify(optional.kind==K.Survivor?who+"   "+optional.Text:optional.Text);
        }
        HangarSignals.Emit(HangarSignals.Cue.Cleared);
    }

    // The AI filed a false evacuation report. Each recovered signal tells the other half of the story.
    string SignalFromStation(int step)=>step switch {
        1=>T("SOS  ·  Odcięli nam prąd. Wciąż tu jesteśmy!","SOS  ·  They cut the power. We're still here!"),
        2=>T("Raport SI  ·  Ewakuacja zakończona. Stacja pusta.","AI report  ·  Evacuation complete. Station empty."),
        5=>T("Zasilanie wróciło. SI blokuje wybudzanie.","Power restored. The AI has locked the pods."),
        6=>T("Rozkaz SI  ·  Strażniku Szronu, zablokuj lądowisko.","AI order  ·  Frost Warden, block the landing pad."),
        7=>T("Dwanaście serc. Wszyscy żyją.","Twelve heartbeats. Everyone is alive."),
        10=>T("Grupa A  ·  Sześć osób na nogach. Co z resztą?","Group A  ·  Six of us awake. Where are the others?"),
        11 when Helped && variant==0=>T("Olek  ·  Mira, słyszysz mnie? Wszyscy żyjemy!","Olek  ·  Mira, can you hear me? We all made it!"),
        11 when Helped && variant==1=>T("Grupa B  ·  Idziemy do ciepłego namiotu.","Group B  ·  We're heading for the heated tent."),
        11 when Helped && variant==2=>T("Grupa B  ·  Patrol prowadzi nas na lądowisko.","Group B  ·  The patrol is taking us to the pad."),
        11=>T("Grupa B  ·  Jesteśmy! Pokażcie nam drogę.","Group B  ·  We're here! Light the way for us."),
        12=>T("Pilot  ·  Widzę światła. Podajcie sygnał do lądowania.","Pilot  ·  I see lights. Give me the landing signal."),
        _=>T("Etap wykonany","Stage complete")
    };

    string SignalFromArsenal(int step)=>step switch {
        1=>T("Na skrzyni znak pomocy. W środku pociski.","Relief markings on the crate. Missiles inside."),
        2=>T("Odbiorca  ·  Komendant. Terminal jest na kładce.","Consignee  ·  Commandant. Terminal on the gantry."),
        3=>T("Zbrojownia otwarta. Zatrzymaj taśmę na dole.","Armoury open. Stop the belt downstairs."),
        4=>T("Taśma stoi. Jedna wyrzutnia już załadowana.","Belt stopped. One launcher already loaded."),
        5=>T("Na kanale dowództwa słychać głos Komendanta.","The Commandant is on the command channel."),
        6=>T("Komendant  ·  Ognia, gdy konwój minie bramę.","Commandant  ·  Fire when the convoy clears the gate."),
        7=>T("Paliwo odcięte. Mają zapas w zbiorniku!","Fuel cut off. They have a reserve tank!"),
        8 when Helped && variant==2=>T("Konwój  ·  Widzimy światło! Zmieniamy trasę.","Convoy  ·  We see the light! Changing course."),
        8=>T("Konwój  ·  Dron dotarł. Zostajemy za osłoną.","Convoy  ·  Drone received. Staying in cover."),
        9=>T("Ogniwo wystarczy do zasilenia nadajnika.","The cell can power the shutdown relay."),
        10=>T("Nadajnik działa. Brakuje szyfru dowództwa.","Relay online. Command cipher required."),
        11=>T("Szyfr przyjęty. Przejmij łącze wyrzutni.","Cipher accepted. Take over the launcher link."),
        12=>T("Na ostatniej kładce skręć w lewo po klucz.","Turn left on the last gantry for the key."),
        _=>T("Zejdź do nadajnika. Broń go do końca blokady.","Head down to the relay. Guard it until shutdown.")
    };

    string Reply()=>map switch {
        4=>T("Mam sygnał. Widzę ruch na dachach i pod pomostami. Będę pilnować twoich pleców.","Signal restored. I see movement on the roofs and under the walkways. I'll watch your back."),
        5=>T("Ranni są bezpieczni. Zostawiłem w twoim kombinezonie automatyczny opatrunek.","The wounded are safe. I fitted your suit with an emergency dressing."),
        6=>T("Trzy kapsuły nadal nadają. Przekieruję część energii ze stacji do twojej osłony.","Three pods are still transmitting. I'll route some station power to your shield."),
        7=>T("Mogę już wejść do sterowni. Włączam awaryjny obieg chłodzenia.","I can get into the control room now. I'm switching on the emergency cooling loop."),
        8=>T("Wszyscy przeszli do kapsuł. Uruchamiam zdalne naprawy twojego kombinezonu.","Everyone made it to the pods. Repair service is back online. Your suit is linked."),
        9=>T("To ten sam szczep. Surowica z kultury grzyba pomoże też leczyć twoje rany.","It's the same strain. The serum from this culture will help heal your wounds too."),
        16=>variant switch {
            0=>T("Plomby z transportu leków! Ktoś zamienił skrzynie przy bramie. Już wiem, gdzie szukać leków.","The seals are from the medical shipment! Someone switched crates at the gate. Now I know where to find the medicine."),
            1=>T("Z windy wysiadło sześć osób. To cała moja zmiana! Podłączymy twój pancerz do zapasowych ogniw.","Six people stepped out of that lift. My whole shift! We'll hook your suit up to our spare cells."),
            _=>T("Widzę światła ciężarówek przy bramie. Kierowcy znają już drogę. Zajmę się twoją osłoną.","I see headlights at the gate. The drivers know the way now. I'll take care of your shield.")
        },
        15 when Step>=11=>variant switch {
            0=>T("Olek, mój brat, był w grupie B. Mam już wszystkie nazwiska. Nikt nie zaginął.","My brother Olek was in group B. I have all the names now. Nobody is missing."),
            1=>T("W namiocie jest już ciepło. Cała dwunastka może się tu schronić.","The tent is warm now. All twelve can take shelter here."),
            _=>T("Patrol dotarł do mostu. Ratownicy odprowadzą wszystkich na lądowisko.","The patrol made it to the bridge. The medics will escort everyone to the landing pad.")
        },
        15=>variant switch {
            0=>T("Olek. Komora B. Mój brat. Znam już dawki leków dla całej dwunastki. Przesyłam je do komór.","Olek. Ward B. My brother. Now I know the right dose for all twelve. Sending the records to the pods."),
            1=>T("Już czuję ciepło. Przełączę nadwyżkę mocy na wymiennik w komorach.","I can feel the heat already. I'll divert the spare power to the heat exchanger in the wards."),
            _=>T("Widzę latarki na moście! Mamy dość rąk, żeby obsłużyć oba panele medyczne naraz.","I see flashlights on the bridge! We have enough hands to run both medical panels at once.")
        },
        14=>T("Na peronie cisza. Podłączyłam twój pancerz do zapasowej sieci. Gdy wejdziesz na plac, dostaniesz sześć sekund osłony.","The platform is quiet. I linked your suit to the backup grid. You get six seconds of shielding when you enter the square."),
        13=>T("Teraz mamy z czego odlać rury dla kolonii. Twoją część zapasów dopisałem do ładunku. Wróci z tobą do bazy.","Now we can cast pipes for the colony. I've added your share of the supplies to the cargo. It'll come back to base with you."),
        12=>T("Dzięki tobie możemy zabrać wszystkich. Przygotowałam opatrunek ratunkowy. Kombinezon poda go, gdy stracisz większość zdrowia.","We can get everyone out thanks to you. I packed an emergency dressing. Your suit will apply it if your health drops below 40%."),
        11=>T("Resztą zajmie się moja ekipa. Przy rozdzielni i przekaźniku włączę ci osłonę z zapasowych ogniw.","My crew can take it from here. I'll use spare cells to shield you at the substation and relay."),
        _=>T("Znam już drogę do kolonii. Przy wejściu do komory rdzenia przechwycę ich pole ochronne.","I have the route to the colony. I'll hijack their shield when you enter the core chamber.")
    };
    string Benefit()=>map switch {
        4=>T("Ostrzeżenia o wrogach za plecami","Early warning of enemies behind you"),
        5=>T("Poniżej 30% zdrowia raz odzyskasz 50 PŻ","Once below 30% health, recover 50 HP"),
        6=>T("Osłona po zadaniu 6 s, przed areną 3 s","6 s shield after objectives, 3 s before arena"),
        7=>T("Obrona sterownika krótsza o 3 s","Defend the controller for 3 s less"),
        8=>T("Naprawa po każdym głównym zadaniu  +18 PŻ","Repairs after each main objective  +18 HP"),
        9=>T("Przy zdrowiu poniżej 50% odnawia do 45 PŻ","Restores up to 45 HP while below 50% health"),
        16=>T("Na arenie poniżej 50% PŻ raz zyskasz 4 s osłony","In the arena, 4 s shield once below 50% HP"),
        15 when Step>=11=>T("Obie grupy już wybudzone","Both groups are awake"),
        15 when Step==10=>T("Grupa B wybudzi się o 3 s szybciej","Group B wakes 3 s sooner"),
        15=>T("Wybudzanie krótsze o 3 s na grupę","Each group wakes 3 s sooner"),
        14=>T("6 s osłony po wejściu na plac","6 s shield on entering the square"),
        13=>"+"+FoundrySupplies+T(" materiałów po ewakuacji"," supplies on extraction"),
        12=>T("Poniżej 40% zdrowia jednorazowo +65 PŻ","Recover 65 HP once below 40% health"),
        11=>T("5 s osłony na początku każdej obrony sieci","5 s of shielding at the start of each grid defence"),
        _=>T("3 s osłony przy wejściu na arenę","3 s shield on entering the arena")
    };

    static int ArenaShield(int world,float health,float maximum)=>world switch {
        16=>health<maximum*.5f?4:0,
        14=>6,
        10=>3,
        _=>0
    };

    // Earned help belongs to the current expedition only. Use scaled time so
    // neither panels nor a backgrounded game consume timers or grant healing.
    void Support()
    {
        if(!Helped || rescueUsed)return;
        if(map==4 && Time.time>=nextPing && until<=Time.time && Active==null){
            nextPing=Time.time+.35f;
            var player=hero.transform;
            foreach(var enemy in EnemyMovement.Units){
                if(!enemy || !enemy.isActiveAndEnabled || enemy.target!=player)continue;
                Vector3 delta=enemy.transform.position-player.position;
                if(delta.sqrMagnitude>13*13 || Vector3.Dot(delta,player.forward)>-1)continue;
                Notify(T("Ira   Uwaga, za tobą!","Ira   Watch your back!"),1.65f);
                HangarSignals.Emit(HangarSignals.Cue.Warning);
                nextPing=Time.time+9;
                break;
            }
        }else if(map==5 && hero.CurrentHealth<hero.MaxHealth*.3f){
            hero.FieldAid(50);
            Notify(T("Milo   Opatrunek   +50 PŻ","Milo   Dressing   +50 HP"),2);
            rescueUsed=true;
        }else if(map==12 && hero.CurrentHealth<hero.MaxHealth*.4f){
            hero.FieldAid(65);
            Notify(T("Lena   Opatrunek   +65 PŻ","Lena   Dressing   +65 HP"),2);
            rescueUsed=true;
        }else if(map==9 && hero.CurrentHealth<hero.MaxHealth*.5f){
            float dose=Mathf.Min(serum,Mathf.Min(3*Time.deltaTime,.5f*hero.MaxHealth-hero.CurrentHealth));
            hero.FieldAid(dose);
            serum-=dose;
            rescueUsed=serum<=0;
        }else if(Open && hero.transform.position.z-DuneWorld.Origin>=ColonyPath.Final){
            int duration=ArenaShield(map,hero.CurrentHealth,hero.MaxHealth);
            if(duration<=0)return;
            PulseShield(duration);
            rescueUsed=true;
        }
    }
    Canvas canvas;
    RectTransform root;
    Image action,toast;
    TextMeshProUGUI label,message;
    sealed class Pointer
    {
        public RectTransform spot;
        public TextMeshProUGUI name;
        public RectTransform arrow;
    }
    Pointer primary,side;
    static readonly Color32 Ink=new(5,19,30,222), Gold=new(255,191,79,255), Cyan=new(96,248,227,255);
    void MakeUI()
    {
        var go=new GameObject("Contracts",typeof(RectTransform),typeof(Canvas),typeof(CanvasScaler),typeof(GraphicRaycaster));
        canvas=go.GetComponent<Canvas>();canvas.renderMode=RenderMode.ScreenSpaceOverlay;canvas.sortingOrder=110;
        root=(RectTransform)go.transform;
        var scaler=go.GetComponent<CanvasScaler>();scaler.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution=new Vector2(1920,920);scaler.matchWidthOrHeight=1;
        Image Box(Transform parent,string id,Color32 color,float w,float h,float x,float y)
        {
            var obj=new GameObject(id,typeof(RectTransform),typeof(Image));
            var im=obj.GetComponent<Image>();im.color=color;im.raycastTarget=false;
            var r=im.rectTransform;r.SetParent(parent,false);r.sizeDelta=new Vector2(w,h);r.anchoredPosition=new Vector2(x,y);
            return im;
        }
        TextMeshProUGUI Text(RectTransform parent,Color32 color,float size)
        {
            var obj=new GameObject("Title",typeof(RectTransform),typeof(TextMeshProUGUI));
            var t=obj.GetComponent<TextMeshProUGUI>();var r=t.rectTransform;r.SetParent(parent,false);
            r.anchorMin=Vector2.zero;r.anchorMax=Vector2.one;r.sizeDelta=new Vector2(-14,-4);
            t.raycastTarget=false;t.alignment=TextAlignmentOptions.Center;t.fontSize=size;t.enableAutoSizing=true;
            t.textWrappingMode=TextWrappingModes.NoWrap;t.fontSizeMin=size*.66f;t.fontSizeMax=size;t.color=color;t.fontStyle=FontStyles.Bold;
            return t;
        }
        Pointer Marker(Color32 color)
        {
            var p=new Pointer();
            p.spot=Box(root,"Signal",Ink,164,43,0,0).rectTransform;
            p.name=Text(p.spot,color,24);
            p.arrow=Box(p.spot,"Pin",color,15,15,0,-30).rectTransform;
            p.arrow.localRotation=Quaternion.Euler(0,0,45);
            return p;
        }
        primary=Marker(Cyan);side=Marker(Gold);
        toast=Box(root,"Field note",Ink,576,54,0,255);
        message=Text(toast.rectTransform,Color.white,25);
        action=Box(root,"Job.Use",Cyan,366,97,46,-357);
        var stripe=Box(action.transform,"Border",new Color32(1,12,24,206),366,5,0,-46);
        action.raycastTarget=true;
        label=Text(action.rectTransform,new Color32(4,23,33,255),31);
        var button=action.gameObject.AddComponent<Button>();
        button.targetGraphic=action;
        button.navigation=new Navigation{mode=Navigation.Mode.None};
        button.onClick.AddListener(Use);
        canvas.enabled=false;
    }

    void Mark(Pointer p,Job j,bool bonus,bool refresh)
    {
        bool show=j!=null;
        p.spot.gameObject.SetActive(show);
        if(!show)return;
        Vector3 screen=eye.WorldToViewportPoint(j.Pos+Vector3.up*(j.Pin+.48f));
        float w=root.rect.width*.5f;
        bool behind=screen.z<0;
        float x=(screen.x*2-1)*w;
        // The large aim stick, roll, wave and orb occupy the right-hand arc.
        // Shift off-screen markers inside that arc and leave the health display clear.
        float left=-w+216+(Screen.safeArea.xMin/Screen.height)*920;
        float right=Mathf.Max(22,w-602-((Screen.width-Screen.safeArea.xMax)/Screen.height)*920);
        bool off=behind || x>right || x<left;
        if (behind)x=(x>0?-1:1)*w;
        x=Mathf.Clamp(x,left,right);
        float y=off?126:Mathf.Clamp((screen.y-.5f)*920+42,-147,191);
        float hudScale=920*Mathf.Sqrt((float)Screen.width*Screen.height/(1920*1080))/Screen.height;
        if(x<left-216+392*hudScale+88)
        {
#if FRONTIER_PRIVATE_TEST || UNITY_EDITOR || FRONTIER_FPS
            const float occupied=358;
#else
            const float occupied=284;
#endif
            float top=460-(Screen.height-Screen.safeArea.yMax)*920/Screen.height;
            y=Mathf.Min(y,top-occupied*hudScale-26);
        }
        p.spot.anchoredPosition=new Vector2(x,y);
        if(refresh || string.IsNullOrEmpty(p.name.text)){
            string d=Metres(bonus)+" m";
            if(j.onDeck)d=T("GÓRA  ","UPPER  ")+d;
            if(bonus)d=(j.kind==K.Survivor?who:T("Pob.","Side"))+"  "+d;
            p.name.text=off ? (x<0?"<  "+d:d+"  >") : d;
        }
    }

    void LateUpdate()
    {
        if(done || !canvas || !hero)return;
        bool visible=!sealedDeck && !hero.IsDead && !puzzle && !Talking && Time.timeScale>0 && !ShuttleFlight.Active && !MissionTravel.Busy;
#if UNITY_EDITOR
        visible|=GalleryMarkers;
#endif
        canvas.enabled=visible;
        if(!visible){if(hero.IsDead && Active!=null){Active=null;held=0;works.DefenceRing(Vector3.zero,false);}return;}
        if(!deployed && Time.timeScale>0 && !MissionTravel.Busy && !ShuttleFlight.Active)
        {
            deployed=true;
            MissionVariants.Deploy(map,variant);
        }
        // A voluntary defence can be abandoned and restarted. Otherwise its
        // timer would prevent the pilot from interacting with main objectives.
        if(Active!=null && Active==optional && Distance(Active)>9)
        {
            Active=null;
            held=0;
            works.DefenceRing(Vector3.zero,false);
            Notify(T("Obrona przerwana. Możesz wrócić.","Defence stopped. Return to restart."),1.8f);
        }
        Support();
        if(map>=2 && Open && hero.transform.position.z-DuneWorld.Origin>=(map==2?207:ColonyPath.Final)){
            // The boss health and telegraph occupy the upper mission strip.
            nearest=null;canvas.enabled=false;return;
        }
        bool refresh=nextRead<=Time.time;
        if(refresh)nextRead=Time.time+.12f;
        if(Active!=null)
        {
            bool near=Distance(Active)<=8;
            if(near)held+=Time.deltaTime;
            float required=DefenceTime(Active,Helped);
            if(held>=required){
                var j=Active;Active=null;held=0;works.DefenceRing(Vector3.zero,false);Finish(j);
            } else if(refresh || !toast.gameObject.activeSelf){
                note=near?T("Utrzymaj pozycję   ","Hold position   ")+Mathf.CeilToInt(required-held)+" s":
                         T("Wróć do strefy obrony","Return to the defence area");
                until=Time.time+.4f;
            }
        }
        nearest=null;
        if(Active==null){
            if(main!=null && !main.Combat && main.InReach(hero.transform.position))nearest=main;
            if(optional!=null && (!optional.Combat || ConvoyRepair) && optional.InReach(hero.transform.position))nearest=optional;
        }
        Mark(primary,main,false,refresh);
        Mark(side,optional,true,refresh);
        if(primary.spot.gameObject.activeSelf && side.spot.gameObject.activeSelf){
            var gap=side.spot.anchoredPosition-primary.spot.anchoredPosition;
            if(Mathf.Abs(gap.x)<168 && Mathf.Abs(gap.y)<75)
            {
                var point=primary.spot.anchoredPosition;
                side.spot.anchoredPosition=point+Vector2.up*(point.y< -77?79:-79);
            }
        }
        bool show=nearest!=null;
        action.gameObject.SetActive(show);
        if(show){
            action.color=nearest==optional?Gold:Cyan;
            label.text=nearest.Text;
        }
        bool tip=until>Time.time;
        bool ask=!tip && optional!=null && optional.kind==K.Survivor && SideStep==0 && Distance(optional)<13.5f;
        bool shoot=map==2 && !Open && Range<12f;
        bool lastChance=map==1 && !Helped && hero.transform.position.x>145;
        toast.gameObject.SetActive(tip || ask || shoot || lastChance);
        if(tip || ask || shoot || lastChance)
        {
            message.color=tip?Color.white:shoot?Cyan:Gold;
            if(tip)message.text=note;
            else if(refresh || message.text==note)
                message.text=shoot?T("Strzel w moduł zakłócający","Shoot the jamming module"):
                    lastChance?T("Za śluzą stracisz cel poboczny","The airlock will seal off the side objective"):
                    T("Pomoc dla ocalałego   ","Help a survivor   ")+MissionContracts.Prize(map,true);
        }
    }
    void OnDisable(){if(dialogue)dialogue.Abort();}
    void OnDestroy()
    {
        if(jammer)jammer.Destroyed-=JammerDown;
        if(owner==this)owner=null;
        if(canvas)Destroy(canvas.gameObject);
    }
}
}
