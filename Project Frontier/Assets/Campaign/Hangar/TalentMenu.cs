namespace Frontier.Campaign
{
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;
using E=PilotTalents.Effect;
using P=PilotTalents;

public sealed partial class SoloMenu
{
    const int TalentPage=11;
    int talentSlot;

    void TalentButton()
    {
        int free=P.Budget(P.Level(preview))-P.Spent(P.Build(preview));
        Press("Pilot.Talents","",-141,-237,568,88,()=>{talentSlot=0;Draw(TalentPage);});
        Mark(S.Spark,-363,-235,52,52,Aqua);
        Type(T("TALENTY","TALENTS"),-172,-236,275,54,33,White,A.MidlineLeft,true,3);
        Type(free+T(" PKT"," PTS"),47,-236,140,51,29,free>0?Gold:Pale,A.MidlineRight);
    }

    static string BranchName(FrontierRole role,int row) => (role,row) switch
    {
        (FrontierRole.Scout,0)=>T("Zwiad","Recon"),
        (FrontierRole.Scout,1)=>T("Zasadzka","Ambush"),
        (FrontierRole.Assault,0)=>T("Natarcie","Advance"),
        (FrontierRole.Assault,1)=>T("Przetrwanie","Survival"),
        (FrontierRole.Medic,0)=>T("Medycyna polowa","Field medicine"),
        (FrontierRole.Medic,1)=>T("Ratownictwo","Rescue"),
        (FrontierRole.Technician,0)=>T("Fortyfikacja","Fortification"),
        (FrontierRole.Technician,1)=>T("Elektronika","Electronics"),
        (FrontierRole.Heavy,0)=>T("Przełamanie","Breakthrough"),
        _=>T("Artyleria","Artillery")
    };

    static string TalentStat(E effect) => effect switch
    {
        E.Health=>T("Bazowe zdrowie klasy","Class base health"),
        E.Armor=>T("Bazowy pancerz klasy","Class base armor"),
        E.Speed=>T("Bazowa prędkość ruchu","Base movement speed"),
        E.Damage=>T("Obrażenia broni głównej","Primary weapon damage"),
        E.Rate=>T("Szybkostrzelność broni głównej","Primary weapon fire rate"),
        E.Duration=>T("Czas działania mocy klasowej","Class power duration"),
        E.Cooldown=>T("Czas odnowienia mocy klasowej","Class power cooldown"),
        _=>T("Obrażenia szarży i fali uderzeniowej","Charge and shockwave damage")
    };

    static string TalentValue(P.Node node,int rank,int extra=0)
    {
        string unit=node.effect switch
        {
            E.Health=>" HP",
            E.Speed or E.Armor=>T(" p.p."," pp"),
            E.Duration or E.Cooldown=>" s",
            _=>"%"
        };
        return (rank==0 && extra==0?"":node.effect==E.Cooldown?"-":"+")+(node.step*rank+extra)+unit;
    }

    bool CanTrain => launching && progression && !MissionTravel.Busy && !ShuttleFlight.Active;

    void TalentTree()
    {
        var role=preview;
        int level=P.Level(role), build=P.Build(role), used=P.Spent(build);
        int total=P.Budget(level), free=total-used, next=P.NextLevel(level);
        bool edit=CanTrain;
        Mark(S.Panel,-323,0,1186,592,Ink,Trim);
        Mark(S.Panel,605,0,622,592,Ink,Trim);
        Type(T("TALENTY","TALENTS")+"   /   "+RoleName(role).ToUpperInvariant(),-538,236,662,63,41,White,A.MidlineLeft,true,1);
        Type(T("POZ. ","LV. ")+level,-108,236,170,54,30,Aqua,A.Center);
        Type(T("WOLNE PKT   ","PTS LEFT   ")+free,111,236,255,54,29,Gold,A.MidlineRight);
        Bar(-323,189,1110,2,Trim);
        for(int row=0;row<2;row++)
        {
            int offset=3*row;
            float y=63-row*228;
            int invested=P.Rank(build,offset)+P.Rank(build,offset+1)+P.Rank(build,offset+2);
            Type(BranchName(role,row).ToUpperInvariant(),-545,y+89,652,40,25,Aqua,A.MidlineLeft,true,3);
            Type(invested+" / 9",140,y+89,180,40,25,Pale,A.MidlineRight);
            for(int col=0;col<3;col++)
            {
                int slot=offset+col, count=P.Rank(build,slot);
                float x=-706+col*383;
                bool selected=slot==talentSlot, unlocked=P.Open(level,build,slot);
                if(col>0)
                {
                    Mark(S.Forward,x-191,y,32,49,unlocked?Aqua:Trim);
                }
                Press("Talent."+slot,"",x,y,333,129,()=>{talentSlot=slot;Draw(TalentPage);},selected);
                var color=selected?Aqua:unlocked?White:Pale;
                Type(P.At(role,slot).Name,x,y+21,298,48,30,color,A.Center);
                if(unlocked)
                {
                    for(int i=0;i<P.Ranks;i++)
                        Bar(x-86+86*i,y-26,74,9,i<count?Gold:Trim);
                }
                else
                {
                    int min=P.Requirement(slot);
                    string gate=level<min ? T("Od poz. ","Level ")+min : T("Wymaga rangi 2","Requires rank 2");
                    Type(gate,x,y-26,302,43,23,Pale,A.Center,false);
                }
            }
        }
        string progress=next>0?T("Kolejny punkt na poziomie ","Next point at level ")+next:T("Wszystkie punkty zdobyte","All points earned");
        bool lab=ResearchTree.Lab(progression.Stock)>0;
        Type(used+" / "+total+T(" pkt wydano"," pts spent")+"     •     "+progress,
            lab?-461:-323,-261,lab?791:1080,42,25,Pale,A.Center,false);
        if(lab)Press("Talent.Research",T("BADANIA","RESEARCH"),122,-261,243,56,
            ()=>OpenResearch(role,talentSlot),false,false,25);

        var node=P.At(role,talentSlot);
        int rank=P.Rank(build,talentSlot), required=P.Requirement(talentSlot);
        bool open=P.Open(level,build,talentSlot);
        bool train=edit && free>0 && open && rank<P.Ranks;
        Type(node.Name,606,234,540,70,42,White,A.Center);
        Type(T("RANGA  ","RANK  ")+rank+" / "+P.Ranks,606,173,515,48,26,Aqua,A.Center,true,3);
        Bar(606,136,527,2,Trim);
        Type(TalentStat(node.effect),606,93,546,56,28,Pale,A.Center,false);
        int extra=P.ResearchBonus(role,talentSlot,rank);
        string value=TalentValue(node,rank,extra);
        if(rank<P.Ranks)value+="    >    "+TalentValue(node,rank+1,P.ResearchBonus(role,talentSlot,rank+1));
        Type(value,606,extra>0?40:27,546,58,39,Gold,A.Center);
        if(extra>0)Type(T("w tym badania   ","incl. research   ")+TalentValue(node,0,extra),606,-5,530,31,22,Aqua,A.Center,false);

        string hint;
        if(!edit)hint=T("Zmieniaj talenty w bazie.","Change talents at base.");
        else if(rank==P.Ranks)hint=T("Osiągnięto najwyższą rangę.","Maximum rank reached.");
        else if(level<required)hint=T("Wymagany poziom klasy  ","Required class level  ")+required;
        else if(!open)hint=T("Wymagana ranga 2   /   ","Rank 2 required   /   ")+P.At(role,talentSlot-1).Name;
        else if(free==0)hint=T("Brak wolnych punktów.","No unspent points.");
        else hint=T("Koszt awansu   1 pkt","Upgrade cost   1 pt");
        Type(hint,606,-48,540,53,27,White,A.Center,false);
        Press("Talent.Train",T("ULEPSZ","UPGRADE"),606,-128,540,94,()=>TrainTalent(role,false),false,train,34).interactable=train;
        Press("Talent.Reset",T("ZWRÓĆ PUNKTY","REFUND POINTS"),606,-233,540,89,()=>RefundTalents(role),false,false,27).interactable=edit && used>0;
    }

    void TrainTalent(FrontierRole role,bool reset)
    {
        if(!CanTrain || role!=preview || tab!=TalentPage)return;
        float oldMax=scout?scout.MaxHealth:0;
        if(P.Allocate(role,talentSlot,reset) && scout && HeavyPilot.Role==role)
        {
            scout.RefreshArmor(oldMax);
            var gun=scout.GetComponentInChildren<WeaponShooting>(true);
            if(gun)gun.ApplyGear();
        }
        Draw(TalentPage);
    }

    void RefundTalents(FrontierRole role)
    {
        var block=Mark(S.Panel,0,0,4100,2200,new Color32(1,9,17,210));
        block.raycastTarget=true;
        Mark(S.Panel,0,0,1110,430,Ink,Trim);
        Type(RoleName(role).ToUpperInvariant(),0,132,1000,64,40,Aqua,A.Center,true,3);
        Type(T("Zwrócić punkty tej klasy?","Refund this class's points?"),0,50,1000,66,39,White,A.Center);
        Type(T("Wszystkie talenty tej klasy stracą rangi. Zwrot jest bezpłatny.",
            "All talents of this class lose their ranks. The refund is free."),0,-13,1020,55,28,Pale,A.Center,false);
        Press("Talent.Cancel",T("ANULUJ","CANCEL"),-252,-120,462,99,()=>Draw(TalentPage));
        Press("Talent.Confirm",T("ZWRÓĆ","REFUND"),252,-120,462,99,()=>TrainTalent(role,true),false,true);
    }

#if UNITY_EDITOR
    internal void VerifyTalents()
    {
        P.Verify();
        int oldTab=tab, oldSlot=talentSlot;
        var prior=preview;
        try
        {
            Draw(1);
            if(!stage.Find("Pilot.Talents"))throw new System.InvalidOperationException("Frontier / Missing talent link");
            for(int i=0;i<PlayerProgression.ClassCount;i++)
            {
                preview=(FrontierRole)i;
                talentSlot=i%2==0?0:5;
                Draw(TalentPage);
                for(int s=0;s<P.Slots;s++)
                    if(!stage.Find("Talent."+s))throw new System.InvalidOperationException("Frontier / Missing talent "+s);
                if(!stage.Find("Talent.Train") || !stage.Find("Talent.Reset"))
                    throw new System.InvalidOperationException("Frontier / Missing talent controls");
            }
            Debug.Log("Frontier / Talents / OK / 5 classes, 30 nodes, all budgets, gates, effects and free resets");
        }
        finally
        {
            preview=prior;
            talentSlot=oldSlot;
            Draw(oldTab);
        }
    }
#endif
}
}
