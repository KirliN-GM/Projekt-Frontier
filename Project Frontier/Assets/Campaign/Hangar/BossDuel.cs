namespace Frontier.Campaign
{
using UnityEngine;
using static UnityEngine.Mathf;

// The encounter is part of the existing attack queue. Timings use scaled time
// and every consequence belongs to the same locked footprint as the warning.
public partial class EnemyAttack
{
    internal static (float radius,float height,float speed,float impact) FinalProfile(int map) => map switch
    {
        3 => (2.12f,5.15f,3.24f,23),
        4 => (2.04f,5.66f,5.64f,17),
        5 => (2.19f,5.73f,1.56f,26),
        6 => (2.18f,4.59f,4.68f,24),
        7 => (2.08f,5.98f,1.95f,34),
        8 => (2.21f,5.04f,3.76f,28),
        9 => (2.17f,5.85f,2.18f,21),
        _ => (2.06f,5.9f,4.11f,31)
    };

    // The local press and the Queen use their original profiles.
    int DuelMap => colonyMap!=0 ? colonyMap : motor.Role==EnemyRole.Regent ? 1 : 2;
    float chargeHealth;
    float gustUntil, graftUntil;
    Vector3 gustDirection, graftGoal;
    int dodged;
    float DuelRushDuration => DuelMap switch {4=>.62f,6=>.53f,3=>.88f,_=>.76f};
    float DuelRecovery()
    {
        float tempo=DuelMap switch
        {
            1=>1.62f,2=>1.49f,3=>colonyKind==3?1.66f:1.28f,4=>.81f,5=>1.6f,
            6=>IsRush?1.14f:.98f,7=>1.96f,8=>1.22f,9=>1.55f,_=>.9f
        };
        return Max(.66f,tempo-.117f*(attackPhase-1));
    }

    float StrikeWeight()
    {
        if(IsRush) return DuelMap switch {4=>1.16f,6=>1.33f,_=>1.23f};
        if(IsVolley) return .84f;
        float hit=DuelMap switch
        {
            2=>1.09f,
            3 when colonyKind==4 && pattern.HasIsland=>1.28f,
            4 when attackPhase==3=>1.2f,
            5 when attackPhase==3=>1.18f,
            7 when pattern.HeatRing=>.76f,
            8 when pattern.LastInCycle=>1.17f,
            9 when pattern.LastInCycle=>1.25f,
            10 when pattern.LastInCycle=>1.15f,
            _=>1f
        };
        return hit*(1+.035f*(attackPhase-1));
    }

    static string Say(string pl,string en)=>LocalGameSettings.Text(pl,en);
    internal string DuelHint
    {
        get
        {
            if(Exposed)return Say("Odsłonięty rdzeń  ·  Atakuj!","Core exposed  ·  Attack!");
            if(Rushing || (IsRush && Charge>0))
                return Say("Szarża  ·  Unik w bok","Rush  ·  Dodge sideways");
            if(colonyKind==3)return Say("Odsuń się przed trzecim sygnałem","Move clear before the third beat");
            bool active=Charge>0;
            return DuelMap switch
            {
                1 when active && IsVolley => Say("Uskocz między pociskami","Slip between the projectiles"),
                1 => Say("Uniknij uderzenia w pokład","Evade the deck strike"),
                2 => Say("Przeskocz pęknięcie gruntu","Jump over the fault"),
                3 when active && pattern.HasIsland=>Say("Powódź  ·  Biegnij na zieloną wyspę","Flood  ·  Reach the green island"),
                3 when !active && attackPhase>=2=>Say("Wypatruj zielonej wyspy","Look for the green island"),
                3 => Say("Fala  ·  Zejdź z linii uderzenia","Breaker  ·  Leave the channel"),
                4 when active && pattern.CrownWind=>Say("Wir  ·  Wyjdź poza czerwony sektor","Vortex  ·  Leave the red sector"),
                4 => Say("Podmuch  ·  Unikaj wyładowań","Gust  ·  Avoid the lightning"),
                5 when active && RootsBroken=>Say("Korzenie pękły  ·  Unik!","Roots severed  ·  Dodge!"),
                5 => Say("Atakuj podczas wzrostu korzeni","Attack while the roots grow"),
                6 when dodged==1=>Say("Jeszcze jeden unik otworzy paszczę","One more dodge opens the jaws"),
                6 => Say("Dwa uniki odsłonią gardziel","Dodge twice to open the jaws"),
                7 when active && pattern.HeatRing=>Say("Wejdź do środka pierścienia","Move inside the heat ring"),
                7 => Say("Młot  ·  Wycofaj się z krateru","Hammer  ·  Leave the crater"),
                8 when active && pattern.CoversTarget(transform.position)=>Say("Ładunek nad bossem  ·  Uskocz!","Cargo over boss  ·  Dodge!"),
                8 => Say("Zwab Złomiarza pod ładunek","Lure the Scrapper under cargo"),
                9 when Time.time<graftUntil=>Say("Śledź zarodniki przy ziemi","Follow the ground spores"),
                9 => Say("Zielone pędy wskazują nowy cel","Green shoots mark the next host"),
                _ when active && pattern.VerdictRing => Say("Wyrok  ·  Omiń siatkę i pierścień","Verdict  ·  Avoid the grid and ring"),
                _ when dodged==2=>Say("Jeszcze jeden unik odsłoni rdzeń","One more dodge exposes the core"),
                _ when dodged==1=>Say("Dwa kolejne uniki odsłonią rdzeń","Two more dodges expose the core"),
                _ => Say("Uniknij trzech ataków z rzędu","Dodge three attacks in a row")
            };
        }
    }

    void ResetDuel()
    {
        gustUntil=graftUntil=0;
        dodged=0;
    }

    // Different footwork between attacks, constrained to that boss's arena.
    // Avoid a common "walk straight to cursor" target, especially for supports.
    internal Vector3 DuelDestination(Vector3 center,Vector3 goal,Vector3 away)
    {
        var side=new Vector3(away.z,0,-away.x);
        float shift=(sequence&1)==0?1:-1;
        float t=Time.time;
        Vector3 p;
        switch(DuelMap)
        {
            case 2:p=goal+away*8.6f+side*(4.4f*Sin(.75f*t));break;
            case 3:p=goal+away*(colonyKind==3?5:9)+side*(6*shift);break;
            case 4:p=center+Quaternion.Euler(0,t*38,0)*Vector3.forward*9.5f;break;
            case 5:p=center+away*3*Cos(t*.69f);break;
            case 6:p=goal+away*(attackPhase>=2?8.6f:6.5f)+side*shift*8;break;
            case 7:p=goal+away*4.4f;break;
            case 8:p=goal+away*4.85f+side*(shift*2.7f);break;
            case 9:p=Time.time<graftUntil?graftGoal:center+away*3.1f;break;
            default:p=center+Quaternion.Euler(0,120*sequence,0)*Vector3.forward*6.4f;break;
        }
        p.y=center.y;
        return center+Vector3.ClampMagnitude(p-center,PatrolRadius);
    }

    bool RootsBroken => chargeHealth-health.CurrentHealth>=Min(145,health.maxHealth*.035f);

    void EvadedMark()
    {
        if(!mark)return;
        if(DuelMap==1) Expose(1.48f);
        else if(player.TryGetComponent(out PlayerMovement actor) && actor.IsJumping &&
                mark.Contains(new Vector3(player.transform.position.x,1,player.transform.position.z)))
            Expose(2.38f);
    }

    void ResolveDuel(bool hit)
    {
        if(hit) dodged=0; else dodged++;
        switch(colonyMap)
        {
            case 3:
                if(!hit && pattern.ReachedIsland(player.transform.position)) Expose(2.76f);
                else if(!hit && !pattern.HasIsland && attackPhase==1) Expose(1.1f);
                break;
            case 4:
                if(hit && !player.IsDead)
                {
                    var d=player.transform.position-transform.position;d.y=0;
                    gustDirection=d.normalized;
                    gustUntil=Time.time+.35f;
                }
                if(pattern.LastInCycle) Expose(2.78f);
                break;
            case 5:
                if(RootsBroken)Expose(2.1f);
                else if(!hit && attackPhase==3)Expose(1.45f);
                break;
            case 6:
                if(dodged>=2){Expose(1.74f);dodged=0;}
                break;
            case 7:
                if(!hit && pattern.CrossedRing(player.transform.position))Expose(3.13f);
                break;
            case 8:
                // Cargo is fixed when the crane locks. A player can bait a
                // drop onto the machine itself, then roll off the landing zone.
                if(pattern.CoversTarget(transform.position))
                {
                    Expose(2.42f);
                    health.TakeDamage(health.maxHealth*.027f);
                }
                break;
            case 9:
                if(pattern.LastInCycle)Expose(hit?1.18f:2.33f);
                else if(pattern.HasGraft)
                {
                    graftGoal=pattern.GraftDestination; graftUntil=Time.time+1.23f;
                    nextAttackTime=Max(nextAttackTime,graftUntil+.14f);
                }
                break;
            case 10:
                if(dodged>=3) {Expose(3.1f);dodged=0;}
                break;
        }
    }

    // Grafted roots surge on the existing motor. No teleportation, no
    // untracked collider or hit during the transition.
    internal float GraftRate => Time.time<graftUntil ? 7.5f : 1f;

    // Damage is applied once at impact. The subsequent push respects the
    // same wall sweeps as a roll, cannot leave the arena, and ends on evade.
    void WindImpulse()
    {
        if(Time.time>=gustUntil)return;
        if(!player || player.IsDead || player.IsInvulnerable ||
           !player.TryGetComponent(out PlayerMovement body) || body.IsDodging ||
           body.IsJumping || !body.isActiveAndEnabled)
        {
            gustUntil=0;
            return;
        }
        var from=body.transform.position;
        var step=gustDirection*(18*Clamp01((gustUntil-Time.time)/.35f)*Time.deltaTime);
        var next=ArenaObstacleMotion.Move(from,step,.43f);
        var d=next-ArenaCenter;
        if(Abs(d.x)>19.8f || Abs(d.z)>22){gustUntil=0;return;}
        body.transform.position=next;
    }
}

public sealed partial class ColonyAttack
{
    internal bool HeatRing=>move==Move.Forge && count>0 && zones[0].shape==Shape.Annulus;
    internal bool CrownWind=>move==Move.Crown;
    internal bool VerdictRing=>move==Move.Verdict && count>0 && zones[0].shape==Shape.Annulus;
    internal bool HasIsland=>move==Move.Sluice;
    internal bool ReachedIsland(Vector3 p)=>HasIsland && Flat(p-safeIsland).sqrMagnitude<=25;
    internal bool CrossedRing(Vector3 p)=>HeatRing &&
        Flat(p-zones[0].origin).sqrMagnitude<zones[0].half*zones[0].half;
    internal bool CoversTarget(Vector3 p)
    {
        for(int i=0;i<count;i++)if(zones[i].Contains(p))return true;
        return false;
    }

    internal bool HasGraft{get;private set;}
    internal Vector3 GraftDestination{get;private set;}

    void RootBeacon(int turn)
    {
        HasGraft=false;
        if(LastInCycle)return;
        for(int i=0;i<8;i++)
        {
            var p=owner.ArenaCenter+Rotate(Vector3.forward,(turn*137+45*i)%360)*(i%2==0?7.5f:5.4f);
            var furrow=Flat(p-source);
            if(furrow.sqrMagnitude<4*4)continue;
            float t=Clamp01(Vector3.Dot(furrow,locked-source)/furrow.sqrMagnitude);
            // Don't target a host directly across the player's collision disc.
            if(Flat(p-locked).sqrMagnitude<5*5 || CoversTarget(p) ||
               Flat(source+furrow*t-locked).sqrMagnitude<4.2f*4.2f ||
               ArenaObstacleMotion.BlocksSight(source,p) ||
               ArenaObstacleMotion.BlocksSight(locked,p))continue;
            GraftDestination=p;
            HasGraft=true;
            return;
        }
    }

    void DrawSprouts(float fade)
    {
        if(!HasGraft || move!=Move.Spores)return;
        var a=Floor(source);
        var b=Floor(GraftDestination);
        var lateral=Side((b-a).normalized);
        Color glow=new Color(.064f,1,.6f)*fade;
        for(int i=0;i<11;i++)
        {
            float t=Repeat(charge*.82f+i/11f,1);
            var p=Vector3.Lerp(a,b,t)+lateral*(.48f*Sin(t*12.566f));
            Spark(p,.24f+charge*t*.52f,.075f,glow*(.21f+.63f*t));
        }
        for(int i=0;i<5;i++)
        {
            var tip=b+Rotate(Vector3.forward,i*72+charge*48)*.65f;
            Spark(tip,.84f+.47f*Sin(i+charge*10),.12f,glow);
        }
    }
}
}
