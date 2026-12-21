namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;
using UnityEngine.Events;
using TMPro;

// The display and touchscreen share a height-relative frame. Only the corner
// controls use the safe area, so a camera cutout cannot offset the wrist target.
internal sealed class FlightOverlay
{
    readonly RectTransform surface, safe;
    RectTransform chart;
    readonly Image fade;
    readonly Button skip, call;
    readonly TextMeshProUGUI title, destination;
    VirtualJoystick moveStick, turnStick;
    bool piloting;
    public bool Skipping {get; private set;}
    public void ResetSkip() => Skipping=false;
    public bool Called {get; private set;}
    // Await a deliberate choice after boarding. The base is a destination
    // of its own, never map 0 or a silent wrap back to map 1.
    public const int Base = -1;
    public int Choice {get; private set;}
    public float Tilt => piloting && turnStick && Mathf.Abs(turnStick.PitchInput)>.001f
        ? turnStick.PitchInput : piloting ? Held(KeyCode.UpArrow)-Held(KeyCode.DownArrow) : 0f;
    static string T(string pl,string en) => LocalGameSettings.Text(pl,en);
    static readonly Color Ink = new Color32(6,23,36,232);
    static readonly Color Mint = new Color32(99,248,225,255);

    public FlightOverlay()
    {
        var box=new GameObject("Shuttle link",typeof(RectTransform),typeof(Canvas),typeof(CanvasScaler),typeof(GraphicRaycaster));
        surface=(RectTransform)box.transform;
        var canvas=box.GetComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder=29800;
        var scaler=box.GetComponent<CanvasScaler>();
        scaler.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution=new Vector2(1920,1080);
        scaler.matchWidthOrHeight=1;
        Stretch(Plate("Input shield",surface,Color.clear,true).rectTransform);
        safe=Box("Safe area",surface);
        Fit();
        var foot=Plate("Lower matte",surface,new Color(0,0,0,.68f));
        Anchor(foot.rectTransform,.5f,0,0,17,6000,34);
        safe.SetAsLastSibling();
        skip=Key(safe,"Flight.Skip",T("Pomiń","Skip"),232,88,Ink,Color.white,32,()=>Skipping=true);
        var r=(RectTransform)skip.transform;
        r.anchorMin=r.anchorMax=r.pivot=Vector2.one;
        r.anchoredPosition=new Vector2(-40,-32);
        title=Label(safe,"Location",32,Mint);
        Anchor(title.rectTransform,.5f,1,0,-94,1150,72);
        destination=Label(safe,"Destination",44,Color.white);
        Anchor(destination.rectTransform,.5f,0,0,112,1500,76);
        call=Key(surface,"Flight.Call",T("Przywołaj statek","Call shuttle"),684,135,
            new Color32(1,43,59,208),Mint,52,()=>Called=true);
        call.gameObject.SetActive(false);
        fade=Plate("Shutter",surface,Color.black);
        Stretch(fade.rectTransform);
    }
    // The cockpit canvas is independent of the hidden gameplay canvas.
    // Clone the logical assignments so a left-handed layout stays swapped.
    public void Bind(PlayerHealth player)
    {
        if(!player || moveStick || turnStick) return;
        var movement=player.GetComponent<PlayerMovement>();
        var rotation=player.GetComponent<PlayerRotation>();
        if(movement) moveStick=CopyStick(movement.movementJoystick,"Flight.Move");
        if(rotation) turnStick=CopyStick(rotation.rotationJoystick,"Flight.Turn");
        Fit();
    }
    VirtualJoystick CopyStick(VirtualJoystick source,string name)
    {
        if(!source || !source.background || !source.handle) return null;
        var stick=Object.Instantiate(source,safe,false);
        stick.gameObject.name=name;
        stick.enabled=true;
        stick.handle.anchoredPosition=Vector2.zero;
        var pad=stick.background.GetComponent<Image>();
        pad.raycastTarget=true;
        pad.raycastPadding=Vector4.zero;
        stick.handle.GetComponent<Image>().raycastTarget=false;
        stick.gameObject.SetActive(piloting);
        return stick;
    }
    public void Piloting(bool enabled)
    {
        piloting=enabled;
        // VirtualJoystick.OnDisable releases the pointer and centers the thumb.
        if(moveStick) moveStick.gameObject.SetActive(enabled);
        if(turnStick) turnStick.gameObject.SetActive(enabled);
    }
    static float Held(KeyCode key) => Input.GetKey(key) ? 1f : 0f;
    public Vector2 Move
    {
        get
        {
            if(!piloting) return Vector2.zero;
            Vector2 stick=moveStick ? moveStick.InputDirection : Vector2.zero;
            if(stick.sqrMagnitude>0) return stick;
            return Vector2.ClampMagnitude(new Vector2(Held(KeyCode.D)-Held(KeyCode.A),
                Held(KeyCode.W)-Held(KeyCode.S)),1f);
        }
    }
    public float Turn
    {
        get
        {
            if(!piloting) return 0;
            float turn=turnStick ? turnStick.TurnInput : 0f;
            return turn!=0f ? turn : Held(KeyCode.E)-Held(KeyCode.Q);
        }
    }
    static void FitStick(VirtualJoystick stick,float scale)
    {
        if(!stick) return;
        var pad=stick.background;
        bool left=pad.anchorMin.x<.5f;
        pad.localScale=new Vector3(scale,scale,1);
        pad.anchoredPosition=new Vector2(left ? -1f : 1f,-1f)*(-184f*scale);
    }
    public void Fit()
    {
        var area=Screen.safeArea;
        float w=Mathf.Max(1,Screen.width),h=Mathf.Max(1,Screen.height);
        if(area.width<=0 || area.height<=0) area=new Rect(0,0,w,h);
        safe.anchorMin=new Vector2(area.xMin/w,area.yMin/h);
        safe.anchorMax=new Vector2(area.xMax/w,area.yMax/h);
        safe.offsetMin=safe.offsetMax=Vector2.zero;
        // Gameplay blends width and height equally. Flight uses height only.
        float scale=Mathf.Sqrt((w/1920f)/(h/1080f));
        FitStick(moveStick,scale);
        FitStick(turnStick,scale);
        if(chart)
        {
            float fit=Mathf.Min(1,Mathf.Min(1080*area.width/h/(chart.sizeDelta.x+64),1080*area.height/h/800));
            chart.localScale=new Vector3(fit,fit,1);
        }
    }
    public void Fade(float alpha) => fade.color=new Color(.009f,.023f,.041f,Mathf.Clamp01(alpha));
    public void Caption(string top,string bottom="",bool canSkip=true)
    {
        title.text=top;
        destination.text=bottom;
        skip.gameObject.SetActive(canSkip);
    }
    public void Call(bool show) => call.gameObject.SetActive(show);
    static string CampaignComplete=>MissionTravel.Name(MissionTravel.MapCount).ToUpperInvariant()+"   /   "+T("KAMPANIA UKOŃCZONA","CAMPAIGN COMPLETE");
    public void Route(int map)
    {
        bool last=map==MissionTravel.MapCount;
        Caption(last ? CampaignComplete
                     : $"{map:00}   /   {MissionTravel.Name(map).ToUpperInvariant()}   /   "+T("MISJA UKOŃCZONA","MISSION COMPLETE"),"",false);
        chart=Plate("Flight orders",safe,new Color32(4,16,30,237),true).rectTransform;
        Anchor(chart,.5f,0,0,55,1420,278);
        chart.pivot=new Vector2(.5f,0);
        Anchor(Plate("Line",chart,Mint).rectTransform,.5f,1,0,-2,1420,4);
        var heading=Label(chart,"Route",32,Mint);
        heading.text=T("WYBIERZ KURS","CHOOSE A DESTINATION");
        heading.characterSpacing=6;
        Anchor(heading.rectTransform,.5f,.5f,0,83,1060,57);
        void RouteKey(string id,int x,string text,string sub,Color color,UnityAction run)
        {
            var key=Key(chart,id,text,661,150,color,Color.white,42,run);
            var rt=(RectTransform)key.transform;
            rt.anchoredPosition=new Vector2(x,-31);
            key.navigation=new Navigation{mode=Navigation.Mode.None};
            var label=key.GetComponentInChildren<TextMeshProUGUI>();
            label.rectTransform.offsetMin=new Vector2(0,46);
            var note=Label(rt,"Detail",29,new Color32(214,236,248,255));
            note.text=sub;
            Anchor(note.rectTransform,.5f,.5f,0,-32,644,56);
        }
        RouteKey("Flight.Base",-346,T("WRÓĆ DO BAZY","RETURN TO BASE"),
            T("Magazyn i wyposażenie","Storage and loadout"),new Color32(26,52,76,255),()=>Select(Base));
        if(!last)
            RouteKey("Flight.Next",346,T("NASTĘPNA MAPA","NEXT MAP"),
                $"{map+1:00}   /   {MissionTravel.Name(map+1)}",new Color32(9,99,104,255),()=>Select(map+1));
        else
            RouteKey("Flight.Replay",346,T("WYBIERZ MAPĘ","SELECT A MAP"),
                T("Powtórz dowolną misję","Replay any mission"),new Color32(9,99,104,255),()=>{
                    if(Choice!=0)return;
                    chart.gameObject.SetActive(false);
                    Object.Destroy(chart.gameObject);
                    Orbit();
                });
        Fit();
    }
    void Select(int option)
    {
        if(Choice!=0 || (option!=Base && (option<1 || option>MissionTravel.MapCount)))return;
        Choice=option;
    }

    void Orbit()
    {
        Caption(CampaignComplete,"",false);
        chart=Plate("Debrief",safe,Ink).rectTransform;
        Anchor(chart,.5f,0,0,40,1538,520);
        chart.pivot=new Vector2(.5f,0);
        var text=Label(chart,"Debrief title",38,Color.white);
        text.text=T("Wybierz lądowisko","Select a landing zone");
        Anchor(text.rectTransform,.5f,.5f,0,215,950,60);
        var home=Key(chart,"Flight.Base",T("DO BAZY","BASE"),250,70,new Color32(9,70,78,255),Mint,29,()=>Select(Base));
        ((RectTransform)home.transform).anchoredPosition=new Vector2(-601,215);
        Destination(1,"Flight.Restart");
        Destination(2,"Flight.Planet");
        Destination(3,"Flight.Nereida");
        Destination(4,"Flight.Stratos");
        Destination(5,"Flight.Eden");
        Destination(6,"Flight.Borealis");
        Destination(7,"Flight.Vulcan");
        Destination(8,"Flight.Helix");
        Destination(9,"Flight.Lumen");
        Destination(10,"Flight.Nexus");
        Destination(11,"Flight.Rusthaven");
        Destination(12,"Flight.Helios");
        Destination(13,"Flight.Ferrum");
        Destination(14,"Flight.Neon");
        Destination(15,"Flight.Polar");
        Destination(16,"Flight.Arsenal");
        Fit();

        void Destination(int map,string id)
        {
            Color accent=MissionTravel.Accent(map);
            var button=Key(chart,id,MissionTravel.Name(map).ToUpperInvariant(),239,126,
                Color.Lerp(new Color32(8,29,44,255),accent,.16f),Color.white,30,()=>Select(map));
            var rt=(RectTransform)button.transform;
            const int columns=6;
            int row=(map-1)/columns;
            int count=Mathf.Min(columns,MissionTravel.MapCount-row*columns);
            rt.anchoredPosition=new Vector2(((map-1)%columns-(count-1)*.5f)*251f,116-144*row);
            var name=button.GetComponentInChildren<TextMeshProUGUI>();
            name.enableAutoSizing=true;name.fontSizeMax=30;name.fontSizeMin=15;
            name.textWrappingMode=TextWrappingModes.NoWrap;
            name.rectTransform.offsetMax=new Vector2(-4,-38);
            name.rectTransform.offsetMin=new Vector2(4,0);
            var number=Label(rt,"Map",27,accent);
            number.text=map.ToString("00");
            Anchor(number.rectTransform,.5f,.5f,0,30,202,40);
            Anchor(Plate("Signal",rt,accent).rectTransform,.5f,1,0,-3,239,6);
        }
    }
#if UNITY_EDITOR
    internal static void VerifyRoutes()
    {
        // Exercise the real button callbacks without starting a scene transfer.
        for(int map=1;map<=MissionTravel.MapCount;map++)
        {
            for(int path=0;path<(map==MissionTravel.MapCount?4:2);path++)
            {
                var demo=new FlightOverlay();
                try
                {
                    demo.Route(map);
                    void Press(string id)
                    {
                        var btn=demo.chart.Find(id)?.GetComponent<Button>();
                        if(!btn || !btn.interactable || !btn.gameObject.activeInHierarchy)
                            throw new System.InvalidOperationException("Missing route "+id);
                        btn.onClick.Invoke();
                    }
                    if(path==0)Press("Flight.Base");
                    else if(map<MissionTravel.MapCount)Press("Flight.Next");
                    else {Press("Flight.Replay");Press(path==1?"Flight.Restart":path==2?"Flight.Base":"Flight.Arsenal");}
                    int expected=path switch { 1=>map==MissionTravel.MapCount?1:map+1, 3=>MissionTravel.MapCount, _=>Base };
                    if(demo.Choice!=expected)throw new System.InvalidOperationException("Flight choice "+map);
                    demo.Select(expected==Base?1:Base);
                    if(demo.Choice!=expected)throw new System.InvalidOperationException("Double flight choice");
                }
                finally{demo.Remove();}
            }
        }
        Debug.Log($"Frontier / Routes / OK / {MissionTravel.MapCount} returns, {MissionTravel.MapCount-1} continuations, final chart, double taps");
    }
#endif
    public void Remove()
    {
        if(surface) { surface.gameObject.SetActive(false); Object.Destroy(surface.gameObject); }
    }

    static RectTransform Box(string name,Transform parent)
    {
        var rt=new GameObject(name,typeof(RectTransform)).GetComponent<RectTransform>();
        rt.SetParent(parent,false); return rt;
    }
    static void Stretch(RectTransform r)
    {
        r.anchorMin=Vector2.zero; r.anchorMax=Vector2.one;
        r.offsetMin=r.offsetMax=Vector2.zero;
    }
    static void Anchor(RectTransform r,float u,float v,float x,float y,float w,float h)
    {
        r.anchorMin=r.anchorMax=new Vector2(u,v);
        r.sizeDelta=new Vector2(w,h);r.anchoredPosition=new Vector2(x,y);
    }
    static Image Plate(string name,Transform parent,Color c,bool ray=false)
    {
        var im=Box(name,parent).gameObject.AddComponent<Image>();
        im.color=c; im.raycastTarget=ray;return im;
    }
    static TextMeshProUGUI Label(Transform parent,string name,float size,Color color)
    {
        var txt=Box(name,parent).gameObject.AddComponent<TextMeshProUGUI>();
        txt.raycastTarget=false;txt.color=color;
        txt.fontSize=size;txt.alignment=TextAlignmentOptions.Center;
        txt.fontStyle=FontStyles.Bold;txt.outlineColor=new Color32(3,14,24,255);txt.outlineWidth=.18f;
        return txt;
    }
    static Button Key(Transform p,string id,string text,float w,float h,Color c,Color ink,float size,UnityAction action)
    {
        var im=Plate(id,p,c,true);
        Anchor(im.rectTransform,.5f,.5f,0,0,w,h);
        var btn=im.gameObject.AddComponent<Button>();
        btn.targetGraphic=im;btn.onClick.AddListener(action);
        var label=Label(im.transform,"Text",size,ink);Stretch(label.rectTransform);
        label.text=text;
        return btn;
    }
}
}
