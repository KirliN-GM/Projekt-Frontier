namespace Frontier.Campaign
{
using UnityEngine;

// A separate pair of receipts belongs to each player instance on one map.
// UI can read the pair, but only a successful action can claim a reward.
internal sealed class MissionContracts
{
    static readonly (string main, string mainEN)[] goals={
        ("Zgraj dane lotu","Download flight data"), // Frontier
        ("Zniszcz moduł zakłócający","Destroy the jammer"), // Khepri
        ("Zniszcz prasę i osusz zaporę","Disable the press and drain the dam"), // Nereida
        ("Przywróć zasilanie przekaźnika","Power up the relay"), // Stratos
        ("Przywróć filtrację wody","Restore water filtration"), // Eden-0
        ("Napraw statek i osłoń odlot","Repair the ship and cover liftoff"), // Borealis
        ("Schłodź odlewnię","Cool the foundry"), // Vulcan
        ("Napraw transportowiec i obroń dok","Repair the hauler and defend the dock"), // Helix
        ("Opracuj i wyślij antidotum","Synthesize and deliver the cure"), // Lumen
        ("Odłącz matrycę i obroń nadajnik","Disconnect the matrix and defend the uplink"), // Nexus
        ("Przywróć zasilanie osady","Restore power to the settlement"), // Rusthaven
        ("Ewakuuj oddział Heliosa","Evacuate the Helios ward"), // Helios Bastion
        ("Odzyskaj piece dla kolonii","Reclaim the colony furnaces"), // Ferrum Foundry
        ("Wyłącz sygnał łowców","Silence the hunting signal"), // Night Arcade
        ("Wybudź kolonistów z kriokomór","Wake the colonists from cryosleep"), // Polar Station
        ("Powstrzymaj atak na konwój","Stop the attack on the convoy"), // Red Arsenal
    };

    internal static string Title(int map,bool side,int variant=-1)
    {
        if(map<1 || map>goals.Length)return string.Empty;
        var g=goals[map-1];
        return side?MissionVariants.Get(map,variant<0?MissionVariants.Index(map):variant).Title:LocalGameSettings.Text(g.main,g.mainEN);
    }
    internal static int XP(int map,bool side)=>side?30+5*(map-1):50+10*(map-1);
    internal static int Credits(int map,bool side)=>side?60+15*(map-1):100+25*(map-1);
    internal static string Format(int xp,int credits)=>
        "+"+xp+LocalGameSettings.Text(" PD   +"," XP   +")+credits+LocalGameSettings.Text(" KR"," CR");
    internal static string Prize(int map,bool side)=>Format(XP(map,side),Credits(map,side));

    internal static bool Complete(PlayerHealth hero,bool side)
    {
        if(!hero || !hero.TryGetComponent(out PlayerProgression progress))return false;
        return progress.AwardContract(side);
    }

    // Credits are never zero, even when a class has hit the XP cap.
    readonly int[] credits=new int[2],earned=new int[2];
    internal int TotalCredits=>credits[0]+credits[1];
    internal bool Claimed(bool side)=>credits[side?1:0]>0;
    internal string Receipt(bool side)
    {
        int i=side?1:0;
        return Claimed(side)?Format(earned[i],credits[i]):LocalGameSettings.Text("Pominięte","Skipped");
    }
    internal bool Record(int map,bool side,int actualXP)
    {
        if(Claimed(side) || map<1 || map>MissionTravel.MapCount)return false;
        int i=side?1:0;
        credits[i]=Credits(map,side);
        earned[i]=actualXP;
        return true;
    }
}
}
