namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;

public sealed partial class MissionHud
{
    // One passive strip beneath health and class XP. The thin tabs match the
    // two world markers. Keep the centre of the screen free for combat cues.
    const float OrderTop=138, OrderWidth=364, OrderGap=4, OrderHeight=66;
    const float OrderBottom=OrderTop+2*OrderHeight+OrderGap;
    static readonly Color32 Amber=new(255,195,82,255), Settled=new(137,237,164,255);
    RectTransform orders;
    OrderRow primary,secondary;
    FieldJobs displayed;
    PlayerProgression recipient;
    int orderMap,orderRoom,primaryStep,secondaryStep;
    bool defending,mainPaid,sidePaid,orderEnglish;

    sealed class OrderRow
    {
        readonly bool side;
        readonly Image plate,tab;
        readonly TextMeshProUGUI label,prize;
        internal readonly TextMeshProUGUI caption;
        internal OrderRow(RectTransform parent,bool side)
        {
            this.side=side;
            plate=Plate(parent,side?"Secondary":"Primary",0,side?OrderHeight+OrderGap:0,OrderWidth,OrderHeight,Ink);
            var row=plate.rectTransform;
            tab=Plate(row,"Marker",0,0,5,OrderHeight,Mint);
            label=Label(row,"Order",15,3,155,27,19,Mint);
            label.fontStyle=FontStyles.Bold;
            label.characterSpacing=2;
            prize=Label(row,"Reward",174,3,177,27,20,Ice,TextAlignmentOptions.MidlineRight);
            caption=Label(row,"Activity",15,29,336,33,24,Color.white);
            caption.fontStyle=FontStyles.Bold;
            caption.fontSizeMin=14;
        }

        internal void Render(int map,string step,bool complete,MissionContracts ledger=null,int variant=-1)
        {
            Color32 accent=complete?Settled:side?Amber:Mint;
            tab.color=accent;
            label.color=accent;
            plate.color=complete?new Color32(11,38,34,224):Ink;
            string kind=side?LocalGameSettings.Text("POBOCZNE","SIDE"):LocalGameSettings.Text("GŁÓWNE","MAIN");
            label.text=complete?kind+"   /   OK":kind;
            // A capped class may only have received the credit part of the offer.
            prize.text=complete && ledger!=null?ledger.Receipt(side):MissionContracts.Prize(map,side);
            prize.color=complete?Settled:Ice;
            caption.text=complete || string.IsNullOrEmpty(step)?MissionContracts.Title(map,side,variant):step;
            caption.color=complete?Settled:Color.white;
        }

#if UNITY_EDITOR
        internal void Verify(int map,int variant=0)
        {
            Render(map,null,false,null,variant);
            string start=caption.text, award=prize.text, pending=label.text;
            Render(map,"1/2",false,null,variant);
            if(caption.text!="1/2" || string.IsNullOrWhiteSpace(start) || string.IsNullOrWhiteSpace(award))
                throw new System.InvalidOperationException("Frontier / Mission HUD / empty order on "+map);
            Render(map,null,true,null,variant);
            if(caption.text!=start || prize.text!=award || pending==label.text)
                throw new System.InvalidOperationException("Frontier / Mission HUD / completion on "+map);
            var full=new MissionContracts();
            full.Record(map,side,0);
            Render(map,null,true,full,variant);
            if(prize.text!=full.Receipt(side))
                throw new System.InvalidOperationException("Frontier / Mission HUD / capped award on "+map);
        }
#endif
    }

    void BuildOrders()
    {
        orders=Box(safe,"Mission orders",16,OrderTop,OrderWidth,OrderBottom-OrderTop);
        primary=new OrderRow(orders,false);
        secondary=new OrderRow(orders,true);
    }

    void RefreshOrders(bool show)
    {
        if(orders.gameObject.activeSelf!=show)orders.gameObject.SetActive(show);
        if(!show || !player)return;
        var jobs=FieldJobs.For(player);
        int map=MissionTravel.Map;
        if(!recipient)recipient=player.GetComponent<PlayerProgression>();
        var ledger=recipient?recipient.Contracts:null;
        bool earned=ledger!=null && ledger.Claimed(false),helped=ledger!=null && ledger.Claimed(true);
        int step=jobs?jobs.Step:0,side=jobs?jobs.SideStep:0;
        bool active=jobs && jobs.Defending;
        bool english=LocalGameSettings.English;
        if(displayed==jobs && orderMap==map && orderRoom==lastRoom && primaryStep==step &&
            secondaryStep==side && active==defending && mainPaid==earned && sidePaid==helped && orderEnglish==english)return;
        displayed=jobs;orderMap=map;orderRoom=lastRoom;
        primaryStep=step;secondaryStep=side;defending=active;
        mainPaid=earned;sidePaid=helped;orderEnglish=english;
        primary.Render(map,jobs?jobs.Caption(false):null,earned,ledger);
        secondary.Render(map,jobs?jobs.Caption(true):null,helped,ledger,jobs?jobs.Variant:-1);
    }

#if UNITY_EDITOR
    internal static void VerifyContracts()
    {
        // The launch menu can be open before the ship's first Tick. Exercise
        // the actual row prefab code without unpausing or issuing any reward.
        var hud=FindAnyObjectByType<PlayerHealthHud>();
        var area=hud?hud.transform.Find("HUD Safe Area"):null;
        var vitals=area?area.Find("Player Health") as RectTransform:null;
        if(!vitals || -vitals.anchoredPosition.y+vitals.sizeDelta.y>OrderTop)
            throw new System.InvalidOperationException("Frontier / Mission HUD / health overlap");
        var test=Box(area,"Order layout check",16,OrderTop,OrderWidth,OrderBottom-OrderTop);
        try
        {
            var main=new OrderRow(test,false);
            var side=new OrderRow(test,true);
            for(int map=1;map<=MissionTravel.MapCount;map++)
            {
                main.Verify(map);
                for(int index=0;index<3;index++)
                {
                    side.Verify(map,index);
                    if(main.caption.text==side.caption.text || side.caption.text!=MissionVariants.Get(map,index).Title)
                        throw new System.InvalidOperationException("Frontier / Mission HUD / wrong objective on "+map);
                }
            }
            foreach(var item in test.GetComponentsInChildren<Graphic>(true))
                if(item.raycastTarget)throw new System.InvalidOperationException("Frontier / Mission HUD / blocked touch");
            Debug.Log($"Frontier / Mission HUD / OK / {MissionTravel.MapCount} main + {3*MissionTravel.MapCount} side stories, progress, reward, completion, HP clearance and touch pass-through");
        }
        finally{test.gameObject.SetActive(false);Destroy(test.gameObject);}
    }
#endif
}
}
