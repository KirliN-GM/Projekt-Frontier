namespace Frontier.Campaign
{
using UnityEngine;

// The positions in each row are stable save slots. Two bits per slot give
// exactly the four legal states (untrained, I, II, III) for each class.
internal static class PilotTalents
{
    internal enum Effect { Health, Armor, Speed, Damage, Rate, Duration, Cooldown, Rush }
    internal readonly struct Node
    {
        readonly string pl,en;
        internal readonly Effect effect;
        internal readonly int step;
        internal string Name => LocalGameSettings.Text(pl,en);

        internal Node(string pl,string en,Effect effect,int step)
        {
            this.pl=pl; this.en=en; this.effect=effect; this.step=step;
        }
    }

    // Each branch progresses from its first passive towards a specialization.
    // Changes to duration and recovery affect only the class power, never dodge.
    static readonly Node[,] tree={
        {
            new("Lekki krok","Light feet",Effect.Speed,3),
            new("Kamizelka","Flak vest",Effect.Armor,1),
            new("Długi cień","Long shadow",Effect.Duration,1),
            new("Celny strzał","Deadeye",Effect.Damage,4),
            new("Krótka seria","Short burst",Effect.Rate,2),
            new("Zniknięcie","Vanish",Effect.Cooldown,1)
        },{
            new("Szybki zamek","Rapid bolt",Effect.Rate,4),
            new("Pełny płaszcz","Full jacket",Effect.Damage,3),
            new("Drugi oddech","Second wind",Effect.Duration,1),
            new("Kondycja","Conditioning",Effect.Health,5),
            new("Twarda stal","Hardened steel",Effect.Armor,2),
            new("Zryw","Surge",Effect.Cooldown,1)
        },{
            new("Witalność","Vitality",Effect.Health,6),
            new("Szybka pomoc","First response",Effect.Cooldown,2),
            new("Intensywna opieka","Intensive care",Effect.Duration,1),
            new("Ewakuacja","Evacuation",Effect.Speed,3),
            new("Osłona","Cover",Effect.Armor,1),
            new("Ogień osłonowy","Covering fire",Effect.Rate,3)
        },{
            new("Kompozyt","Composite",Effect.Armor,2),
            new("Egzoszkielet","Exoskeleton",Effect.Health,4),
            new("Serwis drona","Drone service",Effect.Cooldown,2),
            new("Wzmacniacz","Amplifier",Effect.Damage,3),
            new("Chłodzenie","Cooling",Effect.Rate,3),
            new("Akumulator","Battery",Effect.Duration,1)
        },{
            new("Płyty czołowe","Front plating",Effect.Armor,2),
            new("Siłowniki","Actuators",Effect.Speed,3),
            new("Taran","Ram",Effect.Rush,12),
            new("Wytrzymałość","Endurance",Effect.Health,8),
            new("Napęd luf","Barrel drive",Effect.Rate,3),
            new("Ciężki kaliber","Heavy caliber",Effect.Damage,4)
        }
    };

    internal const int Slots=6, Ranks=3;
    const int Mask=(1<<(2*Slots))-1;
    static readonly int[] grants={2,3,4,6,8,10,12,15,18,22,26,30};
    static readonly int[] levels=new int[PlayerProgression.ClassCount];
    static readonly int[] builds=new int[PlayerProgression.ClassCount];
    static readonly int[] studies=new int[PlayerProgression.ClassCount];
    static readonly int[,] bonuses=new int[PlayerProgression.ClassCount,(int)Effect.Rush+1];
    static string Key(FrontierRole role) => "Frontier_TalentTree_v1_"+(int)role;
    internal static Node At(FrontierRole role,int slot) => tree[(int)role,slot];
    internal static int Level(FrontierRole role) => levels[(int)role];
    internal static int Build(FrontierRole role) => builds[(int)role];
    internal static int Rank(int build,int slot) => (build>>(slot*2))&3;
    internal static int Requirement(int slot) => (slot%3) switch {0=>2,1=>6,_=>12};
    internal static int Budget(int level)
    {
        int count=0;
        while(count<grants.Length && level>=grants[count])count++;
        return count;
    }
    internal static int NextLevel(int level)
    {
        int count=Budget(level);
        return count==grants.Length ? 0 : grants[count];
    }
    internal static int Spent(int build)
    {
        int count=0;
        for(int i=0;i<Slots;i++)count+=Rank(build,i);
        return count;
    }
    internal static bool Open(int level,int build,int slot) =>
        level>=Requirement(slot) && (slot%3==0 || Rank(build,slot-1)>=2);

    static bool Valid(int level,int build)
    {
        if((build&~Mask)!=0 || Spent(build)>Budget(level))return false;
        for(int i=0;i<Slots;i++)
            if(Rank(build,i)>0 && !Open(level,build,i))return false;
        return true;
    }

    static int Upgrade(int level,int build,int slot)
    {
        if((uint)slot>=Slots || !Open(level,build,slot) ||
           Rank(build,slot)==Ranks || Spent(build)>=Budget(level))return build;
        return build+(1<<(slot*2));
    }

    // Use the levels loaded before the mission. Uncommitted levels earned
    // mid-combat should never leave a permanent build behind on abort.
    internal static void Load(PlayerProgression progress)
    {
        for(int i=0;i<builds.Length;i++)
        {
            var role=(FrontierRole)i;
            int level=levels[i]=progress.LevelFor(role);
            int raw=PlayerPrefs.GetInt(Key(role),0);
            studies[i]=ResearchTree.Read(progress.Stock,role);
            Apply(role,Valid(level,raw)?raw:0);
        }
    }

    internal static void RefreshResearch(BaseStock stock,FrontierRole role)
    {
        studies[(int)role]=ResearchTree.Read(stock,role);
        Apply(role,Build(role));
    }

    internal static int ResearchBonus(FrontierRole role,int slot,int trained) =>
        Mathf.Min(trained,Rank(studies[(int)role],slot))*ResearchTree.Step(At(role,slot).effect);

    static void Apply(FrontierRole role,int build)
    {
        int id=(int)role;
        builds[id]=build;
        for(int i=0;i<bonuses.GetLength(1);i++)bonuses[id,i]=0;
        for(int i=0;i<Slots;i++)
        {
            var node=At(role,i);
            int rank=Rank(build,i);
            bonuses[id,(int)node.effect]+=node.step*rank+ResearchBonus(role,i,rank);
        }
    }

    internal static bool Allocate(FrontierRole role,int slot,bool reset)
    {
        int current=Build(role);
        int next=reset ? 0 : Upgrade(Level(role),current,slot);
        if(next==current || !Valid(Level(role),next))return false;
        Apply(role,next);
        PlayerPrefs.SetInt(Key(role),next);
        PlayerPrefs.Save();
        return true;
    }

    static int Bonus(FrontierRole role,Effect effect) => bonuses[(int)role,(int)effect];
    internal static float Power(FrontierRole role) => 1f+.01f*Bonus(role,Effect.Damage);
    internal static float Cadence(FrontierRole role) => 1f+.01f*Bonus(role,Effect.Rate);
    internal static float Rush => 1f+.01f*Bonus(FrontierRole.Heavy,Effect.Rush);
    internal static ClassPower.Profile Improve(FrontierRole role,ClassPower.Profile source)
    {
        if(Build(role)==0)return source;
        return new ClassPower.Profile(source.hp+Bonus(role,Effect.Health),
            source.speed+Bonus(role,Effect.Speed),source.armor+Bonus(role,Effect.Armor),
            source.duration+Bonus(role,Effect.Duration),source.cooldown-Bonus(role,Effect.Cooldown),
            source.pl,source.en);
    }

#if UNITY_EDITOR
    // Exercise every possible bit pattern independently of the player's saves.
    internal static void Verify()
    {
        static void Expect(bool ok,string part)
        {
            if(!ok)throw new System.InvalidOperationException("Frontier / Talents / "+part);
        }
        Expect(Budget(1)==0 && Budget(2)==1 && Budget(100)==12 && NextLevel(30)==0,"point schedule");
        Expect(!Valid(100,-1) && !Valid(100,4) && !Valid(100,Mask) && !Valid(1,1),"invalid saves");
        Expect(Upgrade(12,0,1)==0 && Upgrade(4,2,1)==2 && Upgrade(6,2,1)==6,"prerequisites");
        Expect(Upgrade(2,1,3)==1 && Upgrade(100,3,0)==3,"caps");
        Expect(tree.GetLength(0)==builds.Length && tree.GetLength(1)==Slots,"class coverage");
        for(int level=1;level<=30;level++)
        {
            for(int build=0;build<=Mask;build++)
            {
                if(!Valid(level,build))continue;
                for(int slot=0;slot<Slots;slot++)
                {
                    int next=Upgrade(level,build,slot);
                    Expect(Valid(level,next) && (next==build || Spent(next)==Spent(build)+1),"allocation");
                }
            }
        }
        for(int id=0;id<builds.Length;id++)
        {
            var role=(FrontierRole)id;
            int original=Build(role),originalStudies=studies[id];
            try
            {
                studies[id]=0;
                Apply(role,0);
                var basis=HeavyPilot.Spec(role);
                for(int s=0;s<Slots;s++)
                {
                    int legal=0;
                    for(int i=s/3*3;i<=s;i++)
                        for(int rank=0;rank<(i==s?3:2);rank++)legal=Upgrade(100,legal,i);
                    Apply(role,legal);
                    var spec=HeavyPilot.Spec(role);
                    var node=At(role,s);
                    int delta=node.effect switch
                    {
                        Effect.Health=>spec.hp-basis.hp,
                        Effect.Armor=>spec.armor-basis.armor,
                        Effect.Speed=>spec.speed-basis.speed,
                        Effect.Duration=>spec.duration-basis.duration,
                        Effect.Cooldown=>basis.cooldown-spec.cooldown,
                        Effect.Damage=>Mathf.RoundToInt((Power(role)-1f)*100),
                        Effect.Rate=>Mathf.RoundToInt((Cadence(role)-1f)*100),
                        _=>Mathf.RoundToInt((Rush-1f)*100)
                    };
                    Expect(delta==3*node.step && spec.cooldown>spec.duration,node.Name);
                    studies[id]=3<<(2*s);
                    Apply(role,legal);
                    Expect(Bonus(role,node.effect)==delta+3*ResearchTree.Step(node.effect),"research "+node.Name);
                    Apply(role,0);
                    Expect(Bonus(role,node.effect)==0 && Rank(studies[id],s)==3,"suspended research");
                    studies[id]=0;
                }
                Apply(role,0);
                Expect(Power(role)==1f && Cadence(role)==1f && HeavyPilot.Spec(role).hp==basis.hp,"respec");
            }
            finally {studies[id]=originalStudies;Apply(role,original);}
        }
    }
#endif
}
}
