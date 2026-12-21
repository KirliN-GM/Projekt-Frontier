namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// New outdoor maps inherit the frontier climate and native population.
// Add enclosed locations here once for the UI, ecology, secrets and weather.
internal static class CampaignRules
{
    internal static bool Indoor(int map)=>map is 1 or 3 or 7 or 8 or 10 or 12 or 13 or 16;
    internal static string Forecast(int map)=>Indoor(map)?LocalGameSettings.Text("Awaria filtrów","Filter failure"):
        map is 6 or 15?LocalGameSettings.Text("Śnieżyca","Blizzard"):map is 4 or 14?LocalGameSettings.Text("Ulewa","Downpour"):
        map==9?LocalGameSettings.Text("Chmura zarodników","Spore cloud"):LocalGameSettings.Text("Burza piaskowa","Sandstorm");
}

public sealed partial class FieldJobs
{
    internal bool RadioFree=>!done && !Talking && !Defending && !puzzle && Time.time>=until;
    internal void Broadcast(string line)=>Notify(line,3.8f);
    internal void PulseShield(float duration)=>protectUntil=Max(protectUntil,Time.time+duration);
}

// Conditions are per sortie. Their RNG is deliberately separate from loot,
// contracts, enemy AI and the state saved for the active class.
[DisallowMultipleComponent]
public sealed class CampaignConditions : MonoBehaviour
{
    enum Incident { Recovery, Bounty, Protector }
    readonly Incident[] deck={Incident.Recovery,Incident.Bounty,Incident.Protector};
    PlayerHealth pilot;
    PlayerProgression career;
    EnemySpawner spawner;
    WeatherFront weather;
    IndustrialPower power;
    System.Random dice;
    int map,index,startKills;
    float elapsed,frontAt,duration,eventAt,deadline;
    string pending;
    float heal;
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);

    internal void Begin(PlayerHealth hero)
    {
        pilot=hero;
        career=pilot.GetComponent<PlayerProgression>();
        spawner=GetComponent<EnemySpawner>();
        map=MissionTravel.Map;
        dice=new System.Random(unchecked(System.Environment.TickCount*397 ^ GetInstanceID()));
        for(int i=deck.Length-1;i>0;i--)
        {
            int k=dice.Next(i+1);
            (deck[k],deck[i])=(deck[i],deck[k]);
        }
        weather=gameObject.AddComponent<WeatherFront>();
        weather.Init(pilot,map);
        if(CampaignRules.Indoor(map))
        {
            power=gameObject.AddComponent<IndustrialPower>();
            power.Begin(pilot,map);
        }
        gameObject.AddComponent<FieldAudio>().Begin(pilot,map);
        duration=dice.Next(17,29);
        frontAt=dice.Next(13,25);
        eventAt=frontAt+duration*.55f;
    }

    static float Intensity(float t,float span)=>
        SmoothStep(0,1,Clamp01(Min(t,span-t)/4f));

    void Update()
    {
        if(Time.timeScale<=0 || MissionTravel.Busy)return;
        var jobs=FieldJobs.For(pilot);
        if(!jobs || ShuttleFlight.Active || !pilot || pilot.IsDead)
        {
            weather.Set(0);return;
        }
        if(jobs.Talking)return;
        float dt=Time.deltaTime;
        if(power)power.Tick(dt,jobs);
        elapsed+=dt;
        float age=elapsed-frontAt;
        weather.Set(Intensity(age,duration));
        if(age>=0 && age<dt && jobs.RadioFree)
            jobs.Broadcast(CampaignRules.Forecast(map)+T("   •   Widoczność spada","   •   Visibility falling"));
        if(age>duration)
        {
            frontAt=elapsed+dice.Next(34,66);
            duration=dice.Next(17,29);
        }
        if(heal>0)
        {
            float tick=Min(heal,dt);
            pilot.FieldAid(tick*4);heal-=tick;
        }
        if(deadline>0)
        {
            bool success=spawner.DefeatedEnemies-startKills>=3;
            if(success || elapsed>=deadline)
            {
                deadline=0;
                if(success && career)
                {
                    career.CollectCache(6);
                    pending=T("Zlecenie wykonane   +6 materiałów","Bounty complete   +6 supplies");
                }
                else pending=T("Upłynął czas zlecenia","Bounty expired");
            }
        }
        if(!jobs.RadioFree)return;
        if(pending!=null){jobs.Broadcast(pending);pending=null;return;}
        if(elapsed<eventAt || index>=deck.Length || deadline>0)return;
        eventAt=elapsed+dice.Next(36,59);
        switch(deck[index++])
        {
            case Incident.Recovery:
                heal=10;
                jobs.Broadcast(T("Dron medyczny   +4 PŻ/s przez 10 s","Medic drone   +4 HP/s for 10 s"));
                break;
            case Incident.Bounty:
                startKills=spawner.DefeatedEnemies;
                deadline=elapsed+30;
                jobs.Broadcast(T("Pokonaj 3 wrogów w 30 s   +6 mat.","Defeat 3 foes in 30 s   +6 supplies"));
                break;
            case Incident.Protector:
                jobs.PulseShield(8);
                jobs.Broadcast(T("Impuls osłony   Ochrona przez 8 s","Shield pulse   Protected for 8 s"));
                break;
        }
    }

#if UNITY_EDITOR
    internal static void VerifyLive()
    {
        var c=FindAnyObjectByType<CampaignConditions>();
        if(!c || !c.pilot || !c.career || !c.weather || c.map!=MissionTravel.Map ||
           c.deck[0]==c.deck[1] || c.deck[0]==c.deck[2] || c.deck[1]==c.deck[2] ||
           Intensity(-1,18)!=0 || Intensity(8,18)!=1 || Intensity(19,18)!=0)
            throw new System.InvalidOperationException("Frontier / campaign conditions");
        c.weather.Set(1);c.weather.Set(0);
        IndustrialPower.Verify(c.power,c.map);
        c.GetComponent<FieldAudio>().VerifyLive(c.map);
        Debug.Log($"Frontier / Conditions / OK / {c.map} / {CampaignRules.Forecast(c.map)} / 3 events");
    }
#endif
}
}
