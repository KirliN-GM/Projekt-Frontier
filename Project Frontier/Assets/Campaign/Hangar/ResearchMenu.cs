namespace Frontier.Campaign
{
using UnityEngine;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;
using P=PilotTalents;
using R=ResearchTree;

public sealed partial class SoloMenu
{
    const int LabPage=15;
    FrontierRole? labRole;
    int labSlot;

    void OpenResearch(FrontierRole role,int slot)
    {
        labRole=role;
        labSlot=slot;
        Draw(LabPage);
    }

    void ResearchPage()
    {
        var stock=progression.Stock;
        int lab=R.Lab(stock);
        if(lab==0)
        {
            Mark(S.Panel,0,0,1120,440,Ink,Trim);
            Type(T("LABORATORIUM","LABORATORY"),0,118,1010,76,45,White,A.Center);
            Type(T("Zbuduj laboratorium, aby rozwijać talenty klas.","Build the technology lab to improve class talents."),0,13,1010,72,31,Pale,A.Center,false);
            Press("Research.Base",T("DO BAZY","BASE"),0,-116,540,100,()=>Draw(7),false,true);
            return;
        }

        var role=labRole??HeavyPilot.Role;
        int learned=R.Read(stock,role), build=P.Build(role), slot=labSlot;
        int owned=P.Rank(learned,slot), trained=P.Rank(build,slot), next=owned+1;
        var node=P.At(role,slot);
        int materials=stock.TotalMaterials;
        Mark(S.Panel,-323,0,1186,592,Ink,Trim);
        Mark(S.Panel,605,0,622,592,Ink,Trim);
        Type(T("BADANIA   /   LAB. ","RESEARCH   /   LAB ")+lab,-645,237,461,64,35,Aqua,A.MidlineLeft,true,1);
        void Cycle(int d) => OpenResearch((FrontierRole)(((int)role+d+PlayerProgression.ClassCount)%PlayerProgression.ClassCount),0);
        Press("Research.Previous","",-334,238,93,82,()=>Cycle(-1));
        Mark(S.Back,-334,238,38,38,White);
        Type(RoleName(role).ToUpperInvariant(),-65,238,396,52,32,White,A.Center,true,2);
        Press("Research.Next","",199,238,93,82,()=>Cycle(1));
        Mark(S.Forward,199,238,38,38,White);
        Bar(-323,184,1110,2,Trim);
        for(int row=0;row<2;row++)
        {
            float y=57-216*row;
            int offset=3*row;
            int ranks=P.Rank(learned,offset)+P.Rank(learned,offset+1)+P.Rank(learned,offset+2);
            Type(BranchName(role,row).ToUpperInvariant(),-531,y+89,680,38,26,Aqua,A.MidlineLeft,true,3);
            Type(ranks+" / 9",137,y+89,178,38,24,Pale,A.MidlineRight);
            for(int col=0;col<3;col++)
            {
                int i=offset+col, count=P.Rank(learned,i), active=Mathf.Min(count,P.Rank(build,i));
                float x=-706+col*383;
                var gate=R.Check(lab,materials,build,learned,i);
                bool selected=slot==i;
                if(col>0)Mark(S.Forward,x-191,y,32,48,P.Rank(learned,i-1)>0?Aqua:Trim);
                Press("Research."+i,"",x,y,333,135,()=>OpenResearch(role,i),selected);
                Type(P.At(role,i).Name,x,y+34,304,46,29,selected?Aqua:White,A.Center);
                for(int rank=0;rank<P.Ranks;rank++)
                    Bar(x-86+86*rank,y-1,74,8,rank<active?Gold:rank<count?Pale:Trim);
                string badge=gate==R.Gate.Maximum ? T("Ukończono","Complete") :
                    gate==R.Gate.Ready ? T("Dostępne","Ready") :
                    gate==R.Gate.Talent ? T("Talent • ranga ","Talent • rank ")+(count+1) :
                    gate==R.Gate.Previous ? T("Poprzednie badanie","Earlier research") :
                    gate==R.Gate.Materials ? T("Brak materiałów","Missing materials") :
                    T("Lab. od poz. ","Lab level ")+R.MinimumLab(i,count+1);
                if(active<count)badge=T("Nieaktywne rangi","Dormant ranks");
                Type(badge,x,y-37,304,38,23,gate==R.Gate.Ready?Gold:Pale,A.Center,false);
            }
        }
        Type(T("Badania są trwałe. Działają do aktualnej rangi talentu.",
            "Research is permanent. Its bonus scales up to your trained rank."),-323,-263,1100,42,25,Pale,A.Center,false);

        var state=R.Check(lab,materials,build,learned,slot);
        Type(node.Name,605,245,550,64,40,White,A.Center);
        Type(T("Talent  ","Talent  ")+trained+"/3      •      "+T("Badania  ","Research  ")+owned+"/3",
            605,189,550,47,28,Aqua,A.Center);
        Bar(605,155,536,2,Trim);
        Type(TalentStat(node.effect),605,117,543,52,27,Pale,A.Center,false);
        int step=R.Step(node.effect);
        string bonus=TalentValue(node,0,Mathf.Min(trained,owned)*step);
        if(owned<P.Ranks)bonus+="   >   "+TalentValue(node,0,next*step);
        Type(bonus,605,66,535,64,40,Gold,A.Center);

        string reason=state switch
        {
            R.Gate.Lab=>T("Wymagany poziom laboratorium  ","Required lab level  ")+R.MinimumLab(slot,next),
            R.Gate.Talent=>T("Wymagana ranga talentu  ","Required talent rank  ")+next,
            R.Gate.Previous=>P.At(role,slot-1).Name+T("   /   badania ","   /   research ")+Mathf.Min(next,2),
            R.Gate.Materials=>T("Brakuje materiałów  ","Materials needed  ")+(R.Cost(slot,next)-materials),
            R.Gate.Maximum=>T("Zakończono badania talentu.","Research complete."),
            _=>T("Bonus aktywny po zakupie","Bonus applied on purchase")
        };
        if(trained<owned)reason=T("Odnów talent, aby przywrócić bonus.","Retrain the talent to restore its bonus.");
        if(!CanTrain)reason=T("Badaj między misjami.","Research between missions.");
        Type(reason,605,8,538,44,26,White,A.Center,false);
        int cost=owned<P.Ranks?R.Cost(slot,next):0;
        Type(T("Materiały   ","Materials   ")+materials.ToString("N0")+"      /      "+T("Koszt   ","Cost   ")+cost,
            605,-52,534,51,28,Pale,A.Center);
        bool enabled=CanTrain && state==R.Gate.Ready;
        Press("Research.Buy",owned==P.Ranks?T("UKOŃCZONO","COMPLETE"):T("BADAJ","RESEARCH"),
            605,-137,540,94,()=>BuyStudy(role,slot,owned),false,enabled,32).interactable=enabled;
        Press("Research.Talent",T("DRZEWKO TALENTÓW","TALENT TREE"),605,-237,540,85,()=>
        {
            preview=role;
            talentSlot=slot;
            Draw(TalentPage);
        },false,false,27);
    }

    void BuyStudy(FrontierRole role,int slot,int rank)
    {
        if(tab!=LabPage || !CanTrain || slot!=labSlot || role!=(labRole??HeavyPilot.Role))return;
        float oldMax=scout?scout.MaxHealth:0;
        if(!R.Buy(progression.Stock,role,slot,P.Build(role),rank))return;
        P.RefreshResearch(progression.Stock,role);
        progression.SaveOutfit();
        if(scout && HeavyPilot.Role==role)
        {
            scout.RefreshArmor(oldMax);
            var gun=scout.GetComponentInChildren<WeaponShooting>(true);
            if(gun)gun.ApplyGear();
        }
        Draw(LabPage);
    }

#if UNITY_EDITOR
    internal void VerifyResearch()
    {
        static void Expect(bool ok,string what)
        {
            if(!ok)throw new System.InvalidOperationException("Frontier / Research / "+what);
        }
        var stock=new BaseStock{ settlement=new Outpost{levels=new[]{20,20,20,20,20,20}} };
        stock.materials[0]=10000;
        stock.EnsureSlots();
        // One fully trained branch fits the 12-point budget. Retrain for
        // the second branch to exercise retaining the first six bits.
        const int branch=63, mastered=branch|(branch<<6);
        var legacy=new BaseStock();
        Expect(R.Read(legacy,FrontierRole.Medic)==0 &&
            !R.Buy(legacy,FrontierRole.Medic,0,branch,0),"legacy save");
        Expect(!R.Buy(stock,FrontierRole.Medic,1,branch,0),"chain");
        Expect(!R.Buy(stock,FrontierRole.Medic,0,0,0),"untrained");
        Expect(R.Check(1,7,branch,0,0)==R.Gate.Ready,"lab 1");
        Expect(R.Check(19,999,branch,2|(2<<2)|(2<<4),2)==R.Gate.Lab,"lab 20");
        Expect(R.Check(20,0,branch,0,0)==R.Gate.Materials,"materials");
        Expect(stock.TotalMaterials==10000,"rejected cost");
        int spent=0;
        for(int id=0;id<PlayerProgression.ClassCount;id++)
        {
            var role=(FrontierRole)id;
            Expect(R.Read(stock,role)==0,"independent classes");
            for(int i=0;i<P.Slots;i++)
            {
                int build=i<3?branch:branch<<6;
                for(int step=0;step<3;step++)
                {
                    Expect(R.Buy(stock,role,i,build,step),"purchase");
                    spent+=R.Cost(i,step+1);
                    Expect(!R.Buy(stock,role,i,build,step),"repeated click");
                }
                Expect(!R.Buy(stock,role,i,build,3),"cap");
            }
        }
        Expect(stock.TotalMaterials==10000-spent,"material debit");
        var copy=JsonUtility.FromJson<BaseStock>(JsonUtility.ToJson(stock));
        for(int id=0;id<PlayerProgression.ClassCount;id++)
            Expect(R.Read(copy,(FrontierRole)id)==mastered,"save");
        int priorTab=tab, priorSlot=labSlot;
        var old=progression.Stock.settlement;
        var previous=labRole;
        try
        {
            progression.Stock.settlement=new Outpost();
            Draw(LabPage);
            Expect(stage.Find("Research.Base"),"locked lab");
            progression.Stock.settlement=stock.settlement;
            OpenResearch(FrontierRole.Heavy,5);
            Expect(stage.Find("Research.Buy") && stage.Find("Research.Talent") &&
                stage.Find("Research.5") && stage.Find("Research.Next"),"lab UI");
        }
        finally
        {
            progression.Stock.settlement=old;
            labRole=previous;
            labSlot=priorSlot;
            Draw(priorTab);
        }
        Debug.Log("Frontier / Research / OK / 90 ranks, lab gates, material debits, class isolation and save");
    }
#endif
}
}
