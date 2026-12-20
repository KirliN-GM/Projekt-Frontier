namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using static UnityEngine.Mathf;

// A self-contained, paused receiver. The dotted trace and the audio reference
// are derived from the same three dials as the signal the scout can adjust.
[DisallowMultipleComponent]
public sealed class SignalPanel : MonoBehaviour
{
    const int MaxStep=8, Samples=256, Rate=24000;
    const float ScopeX=-315, ScopeY=-41, ScopeWidth=820, DialX=475, Settle=.5f;
    static readonly Color Ink=new Color32(9,12,31,255), Glass=new Color32(23,28,58,255),
        Rim=new Color32(59,73,112,255), TextColor=new Color32(235,244,255,255),
        Muted=new Color32(169,185,221,255), Blue=new Color32(75,220,255,255),
        Gold=new Color32(255,194,81,255), Green=new Color32(96,249,199,255),
        Violet=new Color32(153,137,255,255);
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);
    static string NameOf(int index,int delta)=>
        (index==0 ? "Signal.Frequency" : index==1 ? "Signal.Gain" : "Signal.Phase")+
        (delta>0 ? ".Up" : ".Down");
    static float DialY(int index)=>164-183*index;
    static int Frequency(int value)=>240+value*60;
    static int Gain(int value)=>20+10*value;
    static int Phase(int value)=>(value-4)*30;

    int stage,score,lastDial=-1;
    int[] tune,goal;
    readonly float[] target=new float[Samples+1],received=new float[Samples+1];
    readonly TextMeshProUGUI[] readout=new TextMeshProUGUI[3];
    readonly Button[,] keys=new Button[3,2];
    TextMeshProUGUI confidence,help;
    SignalPanelScope graph;
    RectTransform face;
    AudioSource speaker;
    AudioClip tone,lockTone;
    readonly float[] pcm=new float[Rate/6];
    VirtualJoystick[] sticks;
    GameObject selection;
    System.Action<bool> done;
    bool closed,locked,ownsPause;
    float previousScale,lastStep=-1,nextFrame,lockedAt;
    Rect previousSafe;
    int width,height;
    VertexHelper mesh;

    public static SignalPanel Open(int stage,System.Action<bool> done)
    {
        var existing=FindAnyObjectByType<SignalPanel>();
        if(existing && !existing.closed) return existing;
        var go=new GameObject("Signal.Panel",typeof(RectTransform),typeof(Canvas),
            typeof(CanvasScaler),typeof(GraphicRaycaster));
        var panel=go.AddComponent<SignalPanel>();
        panel.stage=Clamp(stage,1,3);
        panel.done=done;
        panel.Setup();
        return panel;
    }

    // One tap changes exactly one dial by one detent. Reducing the sum of
    // absolute differences by one therefore always gives a shortest solution.
    int NextDial()
    {
        if(locked || closed) return -1;
        for(int i=0;i<3;i++) if(tune[i]!=goal[i]) return i;
        return -1;
    }

    public string SuggestButton()
    {
        int i=NextDial();
        return i<0 ? null : NameOf(i,goal[i]-tune[i]);
    }

    void Assist()
    {
        int i=NextDial();
        if(i>=0) Step(i,goal[i]>tune[i]?1:-1);
    }

    void Setup()
    {
        // The first beacon has a fixed phase. Later signals add an echo and
        // a modulated carrier, respectively. All settings reset on reopening.
        tune=stage switch { 1=>new[]{2,3,4}, 2=>new[]{6,5,2}, _=>new[]{2,2,7} };
        goal=stage switch { 1=>new[]{4,5,4}, 2=>new[]{3,3,5}, _=>new[]{7,6,3} };
        Trace(goal,target);

        var canvas=GetComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder=27000;
        var scaler=GetComponent<CanvasScaler>();
        scaler.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution=new Vector2(1920,1080);
        scaler.matchWidthOrHeight=1;
        var shield=Node("Signal.Shield",transform,0,0,0,0);
        shield.anchorMin=Vector2.zero;shield.anchorMax=Vector2.one;
        shield.offsetMin=shield.offsetMax=Vector2.zero;
        shield.gameObject.AddComponent<Image>().color=new Color32(5,5,20,236);
        face=Node("Signal.Receiver",transform,0,0,1620,980);
        graph=face.gameObject.AddComponent<SignalPanelScope>();
        graph.panel=this;
        graph.raycastTarget=false;
        Fit();
        string title=stage==1 ? T("Namierz sygnał SOS","Locate the SOS signal") :
            stage==2 ? T("Namierz wrak","Locate the wreck") : T("Odszyfruj sygnał","Decode the signal");
        if(MissionTravel.Map==9)title=T("Zbadaj widmo próbki","Analyse sample spectrum");
        string station=MissionTravel.Name(MissionTravel.Map).ToUpperInvariant();
        Label(title,-245,392,772,78,51,TextColor,true);
        Label(station+"   /   0"+stage,275,392,348,66,33,Violet);
        Label(T("Anuluj","Cancel"),641,392,190,88,34,TextColor);
        Key("Signal.Cancel",611,392,278,108,()=>Finish(false));
        Label(T("Przyciskami + i - dopasuj niebieską falę do złotych kresek.",
            "Use + and - to match the blue wave to the gold dashes."),0,302,1488,60,35,Muted);

        Label(T("Wzorzec","Target"),-534,193,229,57,32,Gold,true);
        Label(T("Odbiornik","Receiver"),-178,193,252,57,32,Blue,true);
        for(int i=0;i<3;i++)
        {
            int k=i;
            float y=DialY(i);
            string label=i==0 ? T("Częstotliwość","Frequency") : i==1 ? T("Wzmocnienie","Gain") : T("Faza","Phase");
            Label(label,DialX,y+44,264,47,30,Muted);
            readout[i]=Label("",DialX,y-4,252,56,40,TextColor);
            keys[i,0]=Key(NameOf(k,-1),DialX-197,y,130,148,()=>Step(k,-1));
            keys[i,1]=Key(NameOf(k,1),DialX+197,y,130,148,()=>Step(k,1));
        }
        confidence=Label("",-489,-378,467,76,37,TextColor,true);
        help=Label(T("Dostrój o krok","Auto step"),511,-378,410,80,40,Ink);
        Key("Signal.Hint",DialX,-378,539,115,Assist);
        BuildAudio();
        Refresh();

        previousScale=Time.timeScale;
        ownsPause=true;
        Time.timeScale=0;
#if UNITY_6000_6_OR_NEWER
        sticks=FindObjectsByType<VirtualJoystick>();
#else
        sticks=FindObjectsByType<VirtualJoystick>(FindObjectsSortMode.None);
#endif
        for(int i=0;i<sticks.Length;i++)
            if(sticks[i].enabled) sticks[i].enabled=false;
            else sticks[i]=null;
        if(EventSystem.current && !EventSystem.current.alreadySelecting)
        {
            selection=EventSystem.current.currentSelectedGameObject;
            EventSystem.current.SetSelectedGameObject(null);
        }
        PlayFeedback();
    }

    bool Fixed(int i)=>i==2 && stage==1;

    void Step(int i,int delta)
    {
        if(locked || closed || Fixed(i)) return;
        int n=Clamp(tune[i]+delta,0,MaxStep);
        if(n==tune[i]) return;
        tune[i]=n;
        lastDial=i;
        lastStep=Time.unscaledTime;
        Refresh();
        PlayFeedback();
    }

    void Refresh()
    {
        int error=0;
        for(int i=0;i<3;i++)
        {
            error+=Abs(tune[i]-goal[i]);
            readout[i].text=i==0 ? Frequency(tune[i])+" Hz" : i==1 ? Gain(tune[i])+"%" :
                Fixed(i) ? T("Stała","Fixed") : Phase(tune[i])+"°";
            readout[i].color=tune[i]==goal[i] ? Green : TextColor;
            keys[i,0].interactable=!Fixed(i) && tune[i]>0;
            keys[i,1].interactable=!Fixed(i) && tune[i]<MaxStep;
        }
        locked=error==0;
        score=RoundToInt(100f*(1-error/(stage==1?16f:24f)));
        confidence.text=locked ? T("Sygnał odebrany","Signal acquired") :
            T("Zgodność","Match")+"   "+score+"%";
        if(locked)
        {
            lockedAt=Time.unscaledTime;
            confidence.color=Green;
            help.text=T("Połączono","Connected");
        }
        Trace(tune,received);
        graph.SetVerticesDirty();
    }

    // The full width is a 1/120-second sample. Recalculate once per click.
    void Trace(int[] state,float[] values)
    {
        float cycles=Frequency(state[0])/120f;
        float offset=Deg2Rad*Phase(state[2]);
        float amplitude=Gain(state[1])*1.63f;
        for(int j=0;j<=Samples;j++)
        {
            float t=(float)j/Samples;
            float x=cycles*t*(2*PI)+offset;
            float y=Sin(x);
            if(stage==2) y=(y+.27f*Sin(2*x+.7f))/1.27f;
            if(stage==3) y=(y+.28f*Cos(3*x)+.15f*Sin(5*x))*((.84f+.16f*Sin(4*PI*t))/1.43f);
            values[j]=amplitude*y;
        }
    }

    void BuildAudio()
    {
        speaker=gameObject.AddComponent<AudioSource>();
        speaker.playOnAwake=false;
        speaker.ignoreListenerPause=true;
        speaker.spatialBlend=0;
        tone=AudioClip.Create("Receiver beat",pcm.Length,1,Rate,false);
        var chord=new float[Rate*42/100];
        for(int n=0;n<chord.Length;n++)
        {
            float t=(float)n/Rate;
            float note=330f*(t<.12f?1f:t<.24f?1.5f:2);
            float local=t<.12f?t:t<.24f?t-.12f:t-.24f;
            float envelope=Clamp01(local*150)*Exp(-14*local)*Clamp01((.42f-t)*50);
            chord[n]=envelope*(.64f*Sin(2*PI*note*local)+.18f*Sin(4*PI*note*local));
        }
        lockTone=AudioClip.Create("Receiver lock",chord.Length,1,Rate,false);
        lockTone.SetData(chord,0);
    }

    void PlayFeedback()
    {
        if(LocalGameSettings.EffectsMuted) return;
        speaker.Stop();
        if(!locked)
        {
            float hz=Frequency(tune[0]),reference=Frequency(goal[0]);
            float gain=Gain(tune[1])*.0041f;
            float phase=(Phase(tune[2])-Phase(goal[2]))*Deg2Rad;
            for(int n=0;n<pcm.Length;n++)
            {
                float t=(float)n/Rate;
                float mix=.32f*Sin(2*PI*reference*t)+gain*Sin(2*PI*hz*t+phase);
                pcm[n]=mix*Clamp01(t*180)*Clamp01((pcm.Length-n)*.003f)*Exp(-7*t);
            }
            tone.SetData(pcm,0);
        }
        speaker.volume=.26f;
        speaker.clip=locked?lockTone:tone;
        speaker.Play();
    }

    void Update()
    {
        if(closed) return;
        if(locked && Time.unscaledTime-lockedAt>=Settle){Finish(true);return;}
        if(!locked && Input.GetKeyDown(KeyCode.Escape)){Finish(false);return;}
        Fit();
        if(Time.unscaledTime>=nextFrame)
        {
            nextFrame=Time.unscaledTime+1f/30;
            graph.SetVerticesDirty();
        }
    }

    void Finish(bool solved)
    {
        if(closed || (locked && !solved)) return;
        closed=true;
        var callback=done;
        done=null;
        gameObject.SetActive(false);
        Destroy(gameObject);
        callback?.Invoke(solved);
    }

    void OnDisable()
    {
        if(!ownsPause) return;
        ownsPause=false;
        Time.timeScale=previousScale;
        foreach(var stick in sticks) if(stick) stick.enabled=true;
        if(EventSystem.current && !EventSystem.current.alreadySelecting)
            EventSystem.current.SetSelectedGameObject(selection && selection.activeInHierarchy ? selection : null);
    }

    void OnDestroy()
    {
        if(tone) Destroy(tone);
        if(lockTone) Destroy(lockTone);
    }

    void Fit()
    {
        Rect safe=Screen.safeArea;
        if(width==Screen.width && height==Screen.height && safe==previousSafe) return;
        width=Max(1,Screen.width);
        height=Max(1,Screen.height);
        previousSafe=safe;
        if(safe.width<=0 || safe.height<=0) safe=new Rect(0,0,width,height);
        float scale=1080f/height;
        face.anchoredPosition=(safe.center-new Vector2(width*.5f,height*.5f))*scale;
        face.localScale=Vector3.one*(Min(safe.width/1620f,safe.height/980f)*scale);
    }

    static RectTransform Node(string name,Transform parent,float x,float y,float w,float h)
    {
        var rt=new GameObject(name,typeof(RectTransform)).GetComponent<RectTransform>();
        rt.SetParent(parent,false);
        rt.anchoredPosition=new Vector2(x,y);
        rt.sizeDelta=new Vector2(w,h);
        return rt;
    }

    TextMeshProUGUI Label(string caption,float x,float y,float w,float h,float size,Color tint,bool left=false)
    {
        var label=Node("Label",face,x,y,w,h).gameObject.AddComponent<TextMeshProUGUI>();
        label.raycastTarget=false;
        label.alignment=left ? TextAlignmentOptions.MidlineLeft : TextAlignmentOptions.Center;
        label.color=tint;
        label.fontStyle=FontStyles.Bold;
        label.fontSize=size;
        label.enableAutoSizing=true;
        label.fontSizeMin=size*.79f;
        label.fontSizeMax=size;
        label.textWrappingMode=TextWrappingModes.NoWrap;
        label.text=caption;
        return label;
    }

    Button Key(string name,float x,float y,float w,float h,UnityEngine.Events.UnityAction click)
    {
        var plate=Node(name,face,x,y,w,h).gameObject.AddComponent<Image>();
        plate.color=new Color(1,1,1,.16f);
        var button=plate.gameObject.AddComponent<Button>();
        button.targetGraphic=plate;
        button.navigation=new Navigation{mode=Navigation.Mode.None};
        var colors=ColorBlock.defaultColorBlock;
        colors.normalColor=colors.selectedColor=colors.disabledColor=new Color(1,1,1,.05f);
        colors.highlightedColor=new Color(1,1,1,.32f);
        colors.pressedColor=Color.white;
        colors.fadeDuration=.046f;
        button.colors=colors;
        button.onClick.AddListener(click);
        return button;
    }

    static Vector2 P(float x,float y)=>new(x,y);
    static Color Alpha(Color c,float a){ c.a=a; return c; }

    void Quad(Vector2 a,Vector2 b,Vector2 c,Vector2 d,Color tint)
    {
        int i=mesh.currentVertCount;
        Color32 rgb=tint;
        mesh.AddVert(a,rgb,Vector2.zero);mesh.AddVert(b,rgb,Vector2.zero);
        mesh.AddVert(c,rgb,Vector2.zero);mesh.AddVert(d,rgb,Vector2.zero);
        mesh.AddTriangle(i,i+1,i+2);mesh.AddTriangle(i,i+2,i+3);
    }

    void Stroke(Vector2 a,Vector2 b,float width,Color tint)
    {
        Vector2 v=b-a,n=P(-v.y,v.x).normalized*(width*.5f);
        Quad(a-n,a+n,b+n,b-n,tint);
    }

    void Box(float x,float y,float w,float h,Color tint)
    {
        w*=.5f; h*=.5f;
        Quad(P(x-w,y-h),P(x-w,y+h),P(x+w,y+h),P(x+w,y-h),tint);
    }

    void Arc(Vector2 center,float r,float start,float end,float width,Color tint,int count=9)
    {
        Vector2 u=P(Cos(start*Deg2Rad),Sin(start*Deg2Rad));
        float a=(end-start)*Deg2Rad/count,c=Cos(a),s=Sin(a);
        for(int i=0;i<count;i++)
        {
            Vector2 v=P(u.x*c-u.y*s,u.x*s+u.y*c);
            Quad(center+u*(r-width),center+u*r,center+v*r,center+v*(r-width),tint);
            u=v;
        }
    }

    void Round(float x,float y,float w,float h,float r,Color tint)
    {
        float a=w*.5f-r,b=h*.5f-r;
        Box(x,y,w,2*b,tint);
        Box(x,y+b+r*.5f,2*a,r,tint);
        Box(x,y-b-r*.5f,2*a,r,tint);
        Arc(P(x+a,y+b),r,0,90,r,tint,6);
        Arc(P(x-a,y+b),r,90,180,r,tint,6);
        Arc(P(x-a,y-b),r,180,270,r,tint,6);
        Arc(P(x+a,y-b),r,270,360,r,tint,6);
    }

    void Check(float x,float y,Color color)
    {
        Stroke(P(x-14,y+1),P(x-3,y-10),6,color);
        Stroke(P(x-6,y-10),P(x+15,y+11),6,color);
    }

    void DrawDial(int i,float now)
    {
        bool hit=tune[i]==goal[i];
        Color accent=hit?Green:Blue;
        float y=DialY(i);
        float pulse=i==lastDial?Clamp01(1-(now-lastStep)*4):0;
        Round(DialX,y,539,164,26,Color.Lerp(hit?Alpha(Green,.57f):Rim,accent,pulse));
        Round(DialX,y,534,159,24,Color.Lerp(Glass,accent,.085f*pulse));
        for(int side=-1;side<=1;side+=2)
        {
            float x=DialX+197*side;
            bool enabled=!locked && keys[i,side<0?0:1].interactable;
            Round(x,y,116,132,17,enabled?(Color)new Color32(47,59,103,255):Ink);
            Color mark=enabled?TextColor:Rim;
            Box(x,y,45,7,mark);
            if(side>0) Box(x,y,7,45,mark);
        }
        // The middle tick is the zero phase. A diamond marks the selected stop.
        for(int j=0;j<=MaxStep;j++)
        {
            float x=DialX+(j-4)*24;
            if(j==tune[i])
                Quad(P(x-10,y-51),P(x,y-41),P(x+10,y-51),P(x,y-61),accent);
            else Box(x,y-51,12,6,Rim);
        }
        if(hit) Check(DialX+96,y-4,Green);
    }

    void DrawScope(float now)
    {
        const float left=ScopeX-ScopeWidth*.5f;
        Color live=locked?Green:Blue;
        Round(ScopeX,-17,900,540,32,Rim);
        Round(ScopeX,-17,895,535,30,Glass);
        Round(ScopeX,ScopeY,854,416,17,Ink);
        for(int i=0;i<3;i++) Box(left+10+i*21,193,14,5,Gold);
        Box(-354,193,60,6,live);
        for(int i=0;i<=20;i++)
        {
            float x=left+i*ScopeWidth/20;
            Box(x,ScopeY,i==10?2:1.5f,390,Alpha(Rim,i%5==0?.74f:.34f));
            Box(x,ScopeY,2,12,Muted);
        }
        for(int i=-5;i<=5;i++)
        {
            float y=ScopeY+i*39;
            Box(ScopeX,y,ScopeWidth,i==0?2:1.5f,Alpha(Rim,i==0?.94f:.46f));
            Box(ScopeX,y,12,2,Muted);
        }

        // Stable traces, with a separate moving playhead. Maintain the target's
        // dash spacing along the curve, including near steep carrier crossings.
        float t=Repeat(now*.39f,1);
        int scan=Min(Samples-1,FloorToInt(t*Samples));
        float px=left+ScopeWidth*t;
        float py=ScopeY+Lerp(received[scan],received[scan+1],t*Samples-scan);
        Box(px,ScopeY,2,390,Alpha(live,.5f));
        Vector2 a=P(left,ScopeY+target[0]),b=P(left,ScopeY+received[0]);
        float dash=0;
        for(int j=1;j<=Samples;j++)
        {
            float x=left+j*ScopeWidth/Samples;
            Vector2 next=P(x,ScopeY+received[j]);
            Stroke(b,next,17,Alpha(live,.12f));
            Stroke(b,next,6,live);
            b=next;
            if(locked) continue;
            Vector2 end=P(x,ScopeY+target[j]);
            float length=(end-a).magnitude;
            for(float from=-dash;from<length;from+=28)
            {
                if(from+16<=0) continue;
                Vector2 start=Vector2.Lerp(a,end,from/length);
                Vector2 stop=Vector2.Lerp(a,end,(from+16)/length);
                Stroke(start,stop,11,Alpha(Ink,.64f));
                Stroke(start,stop,5,Gold);
            }
            dash=Repeat(dash+length,28);
            a=end;
        }
        Arc(P(px,py),19,0,360,19,Alpha(live,.24f),20);
        Arc(P(px,py),8,0,360,8,Color.white,16);
        // Small signal bars above the graticule.
        for(int j=0;j<5;j++)
        {
            float h=10+7*j;
            Box(15+17*j,179+h*.5f,10,h,score>=20*(j+1)?live:Rim);
        }
    }

    internal void Draw(VertexHelper targetMesh)
    {
        mesh=targetMesh;
        float now=Time.unscaledTime;
        Color live=locked?Green:Blue;
        Round(0,-11,1590,949,50,Alpha(Color.black,.4f));
        Round(0,0,1570,946,44,Rim);
        Round(0,0,1565,941,42,Ink);
        Vector2 antenna=P(-699,392);
        Arc(antenna,10,0,360,10,live,18);
        for(int j=0;j<2;j++)
        {
            float r=29+18*j;
            Arc(antenna,r,-50,50,6,live);
            Arc(antenna,r,130,230,6,live);
        }
        Round(275,392,330,66,21,Alpha(Violet,.1f));
        Round(611,392,278,108,23,Rim);
        Round(611,392,273,103,21,Glass);
        Stroke(P(508,378),P(536,406),6,Muted);
        Stroke(P(508,406),P(536,378),6,Muted);

        DrawScope(now);
        for(int i=0;i<3;i++) DrawDial(i,now);
        for(int j=0;j<24;j++)
        {
            float x=-267+j*16;
            Box(x,-378,11,47,j<RoundToInt(score*.24f)?live:Glass);
        }
        Round(DialX,-378,539,115,24,live);
        if(locked) Check(265,-378,Ink);
        else for(int i=0;i<2;i++)
        {
            float x=247+i*19;
            Stroke(P(x,-394),P(x+16,-378),7,Ink);
            Stroke(P(x+16,-378),P(x,-362),7,Ink);
        }
        mesh=null;
    }
}

[RequireComponent(typeof(CanvasRenderer))]
internal sealed class SignalPanelScope : MaskableGraphic
{
    internal SignalPanel panel;
    public SignalPanelScope(){useLegacyMeshGeneration=false;}

    protected override void OnPopulateMesh(VertexHelper v)
    {
        v.Clear();
        if(panel) panel.Draw(v);
    }
}
}
