namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.UI;
using S=OrbitGraphic.Style;
using A=TMPro.TextAlignmentOptions;
using Request=GuildLedger.Request;
using Reply=GuildLedger.Reply;

public sealed partial class SoloMenu
{
    void GuildPage()
    {
        int radar=Outpost.Level(progression.Stock,Facility.Radar);
        if(radar<=0)
        {
            Mark(S.Panel,0,0,1170,501,Ink,Trim);
            Mark(S.Shield,0,155,100,100,Aqua);
            Type(T("GILDIA","GUILD"),0,50,960,78,51,White,A.Center,true,3);
            Type(T("Wybuduj radar w bazie, aby założyć gildię lub dołączyć do drużyny.",
                   "Build the radar at your base to create or join a guild."),0,-36,1080,63,29,Pale,A.Center,false);
            Press("Guild.Base",T("PRZEJDŹ DO BAZY","GO TO BASE"),0,-151,520,98,()=>Draw(7),false,true);
            return;
        }
        GuildConsole(GuildLedger.Load(),radar);
    }
    TMP_InputField GuildInput(string id,float y,string hint,int limit)
    {
        var box=Node(id,447,y,798,79);
        var fill=Plate(box,new Color32(22,51,67,255));
        var viewport=Node("View",0,0,749,73,box);
        viewport.gameObject.AddComponent<RectMask2D>();
        TextMeshProUGUI Line(string message,Color32 tone)
        {
            var line=Label(viewport,message,32,0,67);
            line.richText=false;
            line.textWrappingMode=TextWrappingModes.NoWrap;
            line.alignment=A.MidlineLeft;
            line.color=tone;
            line.raycastTarget=false;
            return line;
        }
        var entry=Line("",White);
        var placeholder=Line(hint,Pale);
        var input=box.gameObject.AddComponent<TMP_InputField>();
        input.targetGraphic=fill; input.textViewport=viewport;
        input.textComponent=entry; input.placeholder=placeholder;
        input.characterLimit=limit;
        input.lineType=TMP_InputField.LineType.SingleLine;
        input.richText=false;
        return input;
    }

    void GuildConsole(GuildLedger crew,int radar)
    {
        bool leader=crew?.Leader==true;
        int capacity=GuildLedger.Capacity(radar);
        if(leader)crew.limit=capacity;
        var link=stage.gameObject.AddComponent<GuildLink>();
        Mark(S.Panel,-482,0,858,582,Ink,Trim);
        Mark(S.Panel,447,0,927,582,Glass,Trim);
        Mark(S.Shield,-831,216,78,78,Gold);
        Type(crew?.name??T("GILDIA","GUILD"),-430,228,655,62,43,White).richText=false;
        Type("RADAR    "+radar+" / 20     •     "+T("WSPÓLNA SIEĆ WI-FI","SAME WI-FI NETWORK"),
            -430,175,655,42,23,Aqua,A.MidlineLeft,true,1);
        Bar(-482,133,772,2,Trim);
        var feedback=Type("",447,-244,830,46,24,Gold,A.Center,false);
        string nick=GuildLedger.Clean(PlayerPrefs.GetString(NickKey,"Pilot"));
        if(nick.Length==0)nick="Pilot";
        string how=T("Kod dowódcy działa przez 5 minut w tej samej sieci Wi-Fi.",
                     "Use the commander's 5-minute code on the same Wi-Fi network.");
        string offline=T("Brak odpowiedzi. Sprawdź sieć Wi-Fi i poproś o nowy kod.",
                         "No reply. Check Wi-Fi and ask for a new code.");
        var head=Type("",447,226,837,65,41,White,A.Center,true,2);
        var hint=Type("",447,159,830,52,27,Pale,A.Center,false);
        System.Action refresh=null;
        if(crew==null)
        {
            Mark(S.World,-482,16,134,134,Aqua);
            Type(T("Załoga do ","Crew of up to ")+capacity+T(" graczy"," players"),-482,-103,726,66,40,White,A.Center);
            Type(T("Każdy kolejny poziom radaru dowódcy dodaje jedno miejsce.",
                   "Each commander radar level adds a seat."),-482,-173,772,53,24,Pale,A.Center,false);
            Type(T("Dołączenie udostępnia nick drużynie.","Joining shares your nickname with the crew."),
                -482,-230,775,52,24,Aqua,A.Center,false);
            head.text=T("NOWA ZAŁOGA","NEW CREW");
            hint.text=T("Załóż gildię lub wpisz kod od dowódcy.","Found a guild or enter a code from its commander.");
            var name=GuildInput("Guild.Name",78,T("Nazwa gildii  •  3–20 znaków","Guild name  •  3–20 characters"),20);
            var code=GuildInput("Guild.Code",-97,T("Kod zaproszenia Wi-Fi","Wi-Fi invitation code"),28);
            var create=Press("Guild.Create",T("ZAŁÓŻ GILDIĘ","CREATE GUILD"),447,-5,798,72,()=>{
                var founded=GuildLedger.Found(name.text,GuildLedger.LocalPilot(),nick,radar);
                if(founded==null){feedback.text=T("Nazwa musi mieć przynajmniej 3 znaki.","Enter a name of at least 3 characters.");return;}
                GuildLedger.Save(founded);Draw(8);
            },false,true,28);
            Press("Guild.Join",T("DOŁĄCZ PRZEZ WI-FI","JOIN OVER WI-FI"),447,-181,798,72,()=>{
                if(!link.Open)Send(code.text,Request.Join,create);
            },true,false,28);
        }
        else
        {
            int offset=0;
            var count=Type("",-635,88,465,52,26,Aqua);
            var number=Type("",-246,88,182,52,26,Pale,A.Center);
            var rows=new TextMeshProUGUI[5];
            var roleLabels=new TextMeshProUGUI[5];
            var remove=new Button[5];
            Press("Guild.Previous","<",-369,88,92,68,()=>{offset=Mathf.Max(0,offset-5);refresh();});
            Press("Guild.Next",">",-122,88,92,68,()=>{if(offset+5<crew.pilots.Length)offset+=5;refresh();});
            for(int i=0;i<5;i++)
            {
                float y=11-i*59;
                rows[i]=Type("",-590,y,556,47,30,White);
                rows[i].richText=false;
                if(leader)
                {
                    int row=i;
                    remove[i]=Press("Guild.Remove."+i,"",-207,y,201,49,()=>{
                        if(link.Open){feedback.text=T("Najpierw zamknij zaproszenia.","Close invitations first.");return;}
                        int index=offset+row;
                        if(index==0 || index>=crew.pilots.Length)return;
                        Confirm(T("Usunąć z gildii gracza ","Remove guild member ")+crew.pilots[index]+"?",
                            ()=>{crew.Remove(index);GuildLedger.Save(crew);refresh();});
                    });
                }
                roleLabels[i]=Type("",-207,y,217,46,22,Aqua,A.Center);
                if(i!=4)Bar(-482,y-29,755,1,Trim);
            }
            refresh=()=>{
                if(offset>=crew.pilots.Length)offset=0;
                count.text=T("SKŁAD    ","CREW    ")+crew.pilots.Length+" / "+crew.limit;
                number.text=(1+offset/5)+" / "+((crew.pilots.Length+4)/5);
                for(int i=0;i<5;i++)
                {
                    int slot=offset+i;
                    rows[i].text=slot<crew.pilots.Length?(slot+1).ToString("00")+"    "+crew.pilots[slot]:"";
                    rows[i].color=slot==crew.self?Gold:White;
                    bool canRemove=leader && slot>0 && slot<crew.pilots.Length;
                    if(leader)remove[i].gameObject.SetActive(canRemove);
                    roleLabels[i].text=slot==0?T("DOWÓDCA","COMMANDER"):slot==crew.self?T("TY","YOU"):
                        canRemove?T("USUŃ","REMOVE"):"";
                }
            };
            refresh();
            head.text=leader?T("ZAPROŚ DO GILDII","INVITE TO GUILD"):T("ŁĄCZNOŚĆ","LINK TO GUILD");
            hint.text=how;
            if(leader)
            {
                var code=Type("",447,73,811,75,44,Gold,A.Center,true,2);
                string closed=T("Zaproszenia zamknięte","Invitations closed");
                code.text=closed;
                var switchLabel=Type("",447,-27,735,64,28,Aqua,A.Center);
                void Stop()
                {
                    link.Close();
                    switchLabel.text=T("OTWÓRZ ZAPROSZENIA","OPEN INVITATIONS");
                    code.text=closed;
                }
                Stop();
                Press("Guild.Invite","",447,-27,797,85,()=>{
                    if(link.Open){Stop();return;}
                    string token=link.Invite(crew,refresh,Stop);
                    if(token==null){feedback.text=T("Połącz się z siecią Wi-Fi i spróbuj ponownie.","Connect to Wi-Fi and try again.");return;}
                    feedback.text=T("Podaj kod tylko zaufanym graczom.","Share the code only with trusted players.");
                    code.text=token;
                    switchLabel.text=T("ZAMKNIJ ZAPROSZENIA","CLOSE INVITATIONS");
                },true);
                switchLabel.transform.SetAsLastSibling();
            }
            else
            {
                var code=GuildInput("Guild.Code",73,T("Aktualny kod od dowódcy","Current commander code"),28);
                Press("Guild.Refresh",T("ODŚWIEŻ SKŁAD","SYNC ROSTER"),247,-31,387,84,
                      ()=>Send(code.text,Request.Sync,null),true,false,28);
                Press("Guild.Leave",T("OPUŚĆ GILDIĘ","LEAVE GUILD"),649,-31,387,84,()=>{
                    if(link.Open)return;
                    Confirm(T("Opuścić gildię przez Wi-Fi?","Leave this guild over Wi-Fi?"),()=>Send(code.text,Request.Leave,null));
                },false,false,28);
            }
            Press("Guild.Clear",leader?T("ROZWIĄŻ GILDIĘ","DISBAND GUILD"):T("USUŃ LOKALNY WPIS","FORGET LOCAL GUILD"),
                447,-148,797,79,()=>{
                    if(link.Open){feedback.text=T("Najpierw zakończ połączenie.","Close the connection first.");return;}
                    Confirm(leader?T("Usunąć gildię i listę załogi?","Remove this guild and its roster?"):
                        T("U dowódcy wpis pozostanie. Usunąć go tutaj?","The commander keeps your record. Forget it here?"),
                        ()=>{GuildLedger.Save(null);Draw(8);});
                },false,false,25);
        }

        void Confirm(string question,System.Action run)
        {
            var modal=Node("Guild.Confirm",0,0,1840,592);
            var prior=stage;
            void Dismiss(){modal.gameObject.SetActive(false);Destroy(modal.gameObject);}
            try
            {
                stage=modal;
                Plate(modal,new Color32(2,12,24,195));
                Mark(S.Panel,0,0,1020,422,Ink,Trim);
                var text=Type(question,0,78,890,136,36,White,A.Center);
                text.textWrappingMode=TextWrappingModes.Normal;
                Press("Guild.No",T("ANULUJ","CANCEL"),-215,-86,391,91,Dismiss);
                Press("Guild.Yes",T("POTWIERDŹ","CONFIRM"),215,-86,391,91,()=>{
                    Dismiss();run();
                },false,true);
            }
            finally{stage=prior;}
        }
        void Send(string token,int operation,Button other)
        {
            if(link.Open)return;
            var action=Request.Make(operation,GuildLedger.LocalPilot(),nick,crew);
            if(other)other.interactable=false;
            void Finish(string message){if(other)other.interactable=true;feedback.text=message;}
            if(!link.Connect(token,action,result=>{
                switch(result.status)
                {
                    case Reply.Ok:GuildLedger.Save(result.snapshot);Draw(8);break;
                    case Reply.Left:GuildLedger.Save(null);Draw(8);break;
                    case Reply.Missing:Finish(T("Nie ma Cię w tej załodze. Usuń lokalny wpis.","No membership found. Forget your local record."));break;
                    case Reply.Full:Finish(T("Brak miejsc. Dowódca musi ulepszyć radar.","No seats. Ask the commander to upgrade the radar."));break;
                    default:Finish(T("Kod pochodzi z innej gildii.","Code belongs to another guild."));break;
                }
            },()=>Finish(offline)))
            {Finish(T("Sprawdź kod i połączenie Wi-Fi.","Check the code and Wi-Fi network."));return;}
            feedback.text=T("Łączenie z dowódcą…","Connecting to commander…");
        }
    }
}
}

