namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;
using static UnityEngine.Mathf;

// Two-ended conductors. Bits 0..3 are north, east, south and west;
// rotating the nibble by one bit is a clockwise quarter turn.
[DisallowMultipleComponent]
public sealed class CircuitPanel : MonoBehaviour
{
    const float BoardY=-11, PortX=586;
    const float SuccessDuration=.42f, TurnDuration=.14f;
    readonly int[] liveOrder=new int[12];
    readonly float[] touched=new float[12];
    int[] cells;
    int columns,rows,input,output,turns,optimal,next,assist=-1;
    float pitch,previousScale,connectedAt,nextDraw;
    bool connected,closed,ownsPause;
    System.Action<bool> result;
    RectTransform face;
    CircuitPanelArt drawing;
    TextMeshProUGUI turnLabel,status,exitLabel;
    AudioSource sounds;
    AudioClip tap,complete;
    VirtualJoystick[] sticks;
    GameObject priorSelection;
    Rect lastSafe;
    int width,height;

    static readonly Color Ink=new Color32(5,19,29,255), Teal=new Color32(89,247,216,255),
        Amber=new Color32(255,187,78,255), Paper=new Color32(228,248,249,255),
        Muted=new Color32(166,198,209,255), Trace=new Color32(105,147,161,255),
        Border=new Color32(49,83,98,255), Tile=new Color32(20,52,66,255);
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);
    static string TileId(int i)=>"Circuit.Tile."+i.ToString("00");

    public static CircuitPanel Open(int stage,System.Action<bool> done)
    {
        var existing=FindAnyObjectByType<CircuitPanel>();
        if(existing && !existing.closed) return existing;
        var box=new GameObject("Circuit.Panel",typeof(RectTransform),typeof(Canvas),
            typeof(CanvasScaler),typeof(GraphicRaycaster));
        var panel=box.AddComponent<CircuitPanel>();
        panel.result=done;
        panel.Setup(Clamp(stage,1,4));
        return panel;
    }

    // The test harness can raycast and press the same button as a player.
    // No rotation is applied by this method.
    public string SuggestButton()=>closed || connected || next<0 ? null : TileId(next);

    void Setup(int stage)
    {
        Stage=stage;
        columns=stage%2==1 ? 3 : 4;
        rows=stage<3 ? 2 : 3;
        pitch=rows==2 ? 214 : 176;
        input=stage==1 ? 0 : stage==4 ? 2 : 1;
        output=stage%2==1 ? 1 : 0;
        // Minimum clockwise turns 3, 5, 8 and 12. The third board has two
        // valid paths. The player can finish via either one.
        cells=stage switch
        {
            1 => new[]{10,3,6, 5,3,5},
            2 => new[]{9,10,6,3, 9,10,9,9},
            3 => new[]{3,3,9, 12,10,9, 12,9,3},
            _ => new[]{9,10,3,3, 3,3,12,9, 10,3,5,9}
        };
        for(int i=0;i<cells.Length;i++) touched[i]=-10;

        var canvas=GetComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder=27000;
        var scaler=GetComponent<CanvasScaler>();
        scaler.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution=new Vector2(1920,1080);
        scaler.matchWidthOrHeight=1;
        var shield=Node("Circuit.Shield",transform,0,0,0,0);
        shield.anchorMin=Vector2.zero; shield.anchorMax=Vector2.one;
        shield.offsetMin=shield.offsetMax=Vector2.zero;
        shield.gameObject.AddComponent<Image>().color=new Color32(2,9,18,232);
        face=Node("Circuit.Console",transform,0,0,1600,980);
        drawing=face.gameObject.AddComponent<CircuitPanelArt>();
        drawing.panel=this;
        drawing.raycastTarget=false;
        Fit();

        Text(T("Przywróć zasilanie","Restore power"),-283,390,691,84,53,Paper,TextAlignmentOptions.MidlineLeft);
        Text(T("OBWÓD","CIRCUIT")+"   "+stage.ToString("00")+" / 04",247,400,310,55,30,Teal);
        Text(T("Dotknij płytki, aby obrócić ją w prawo. Połącz wejście z wyjściem.",
            "Tap a tile to turn it clockwise. Connect the input to the output."),
            0,302,1440,60,35,Muted);
        Text(T("WEJŚCIE","INPUT"),-PortX,Legend(input),263,58,32,Teal);
        exitLabel=Text(T("WYJŚCIE","OUTPUT"),PortX,Legend(output),263,58,32,Amber);
        turnLabel=Text("",-528,-384,319,67,35,Paper,TextAlignmentOptions.MidlineLeft);
        status=Text("",-84,-384,424,65,33,Muted);
        Text(T("Anuluj","Cancel"),623,390,184,80,34,Paper);
        Text(T("Obróć za mnie","Auto rotate"),552,-382,320,85,36,Ink);

        for(int i=0;i<cells.Length;i++)
        {
            int tile=i;
            Vector2 p=Center(tile);
            ButtonAt(TileId(tile),p.x,p.y,pitch-4,pitch-4,()=>Turn(tile,false));
        }
        ButtonAt("Circuit.Cancel",588,390,288,104,()=>Finish(false));
        ButtonAt("Circuit.Hint",504,-382,445,116,()=>Turn(next,true));
        sounds=gameObject.AddComponent<AudioSource>();
        sounds.playOnAwake=false;
        sounds.spatialBlend=0;
        tap=Resources.Load<AudioClip>("FrontierAudio/Hit");
        complete=Resources.Load<AudioClip>("FrontierAudio/Cleared");
        Check();

        previousScale=Time.timeScale;
        ownsPause=true;
        Time.timeScale=0;
        // The input shield stops new touches. Relinquish any pointer that
        // was already dragging a gameplay joystick before the panel opened.
        sticks=FindObjectsByType<VirtualJoystick>(FindObjectsSortMode.None);
        for(int i=0;i<sticks.Length;i++)
            if(sticks[i].enabled) sticks[i].enabled=false;
            else sticks[i]=null;
        if(EventSystem.current)
        {
            priorSelection=EventSystem.current.currentSelectedGameObject;
            EventSystem.current.SetSelectedGameObject(null);
        }
        drawing.SetVerticesDirty();
    }

    int Stage { get; set; }
    float Row(int y)=>BoardY+((rows-1)*.5f-y)*pitch;
    float Legend(int y)=>Row(y)+(Row(y)>90 ? -88 : 88);
    Vector2 Center(int i)=>new((i%columns-(columns-1)*.5f)*pitch,Row(i/columns));
    static int Rotate(int mask)=>((mask<<1)&15)|(mask>>3);
    static int DX(int side)=>side==1 ? 1 : side==3 ? -1 : 0;
    static int DY(int side)=>side==2 ? 1 : side==0 ? -1 : 0;

    // A two-port tile cannot branch or split a path. Test each simple
    // route and sum the clockwise turns needed from the current orientations.
    // At most 12 tiles are visited on any branch. No board copies or lists.
    void Search(int x,int y,int from,int seen,int cost,int first)
    {
        if(x<0 || y<0 || x>=columns || y>=rows || cost>=optimal) return;
        int i=x+y*columns, bit=1<<i;
        if((seen&bit)!=0) return;
        int pattern=cells[i];
        int variants=pattern==5 || pattern==10 ? 2 : 4;
        for(int step=0;step<variants;step++,pattern=Rotate(pattern))
        {
            if((pattern&(1<<from))==0 || cost+step>=optimal) continue;
            int exit=SideIndex(pattern^(1<<from));
            int turn=first<0 && step>0 ? i : first;
            if(x==columns-1 && y==output && exit==1)
            {
                optimal=cost+step;
                next=turn;
            }
            else Search(x+DX(exit),y+DY(exit),(exit+2)%4,seen|bit,cost+step,turn);
        }
    }

    static int SideIndex(int bit)=>bit==1 ? 0 : bit==2 ? 1 : bit==4 ? 2 : 3;

    void Check()
    {
        System.Array.Clear(liveOrder,0,liveOrder.Length);
        int x=0,y=input,from=3,order=0;
        while(x>=0 && x<columns && y>=0 && y<rows)
        {
            int i=x+columns*y;
            if(liveOrder[i]!=0 || (cells[i]&(1<<from))==0) break;
            liveOrder[i]=++order;
            int exit=SideIndex(cells[i]^(1<<from));
            x+=DX(exit);
            y+=DY(exit);
            from=(exit+2)%4;
        }
        optimal=int.MaxValue;
        next=-1;
        Search(0,input,3,0,0,-1);
        connected=optimal==0;
        turnLabel.text=T("Obroty","Turns")+"   "+turns;
        status.text=connected ? T("Zasilanie przywrócone","Power restored") :
            T("Obwód otwarty","Circuit open");
        if(connected)
        {
            connectedAt=Time.unscaledTime;
            status.color=exitLabel.color=Teal;
        }
    }

    void Turn(int i,bool automatic)
    {
        if(closed || connected || i<0) return;
        cells[i]=Rotate(cells[i]);
        touched[i]=Time.unscaledTime;
        assist=automatic ? i : -1;
        turns++;
        Check();
        if(!LocalGameSettings.EffectsMuted)
        {
            var cue=connected ? complete : tap;
            if(cue) sounds.PlayOneShot(cue,connected?.22f:.15f);
        }
        nextDraw=0;
        drawing.SetVerticesDirty();
    }

    void Update()
    {
        if(closed) return;
        Fit();
        if(connected)
        {
            if(Time.unscaledTime-connectedAt>=SuccessDuration){Finish(true);return;}
        }
        else if(Input.GetKeyDown(KeyCode.Escape)){Finish(false);return;}
        if(Time.unscaledTime>=nextDraw)
        {
            nextDraw=Time.unscaledTime+1f/30;
            drawing.SetVerticesDirty();
        }
    }

    void Finish(bool solved)
    {
        if(closed || (connected && !solved)) return;
        closed=true;
        var callback=result;
        result=null;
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
            EventSystem.current.SetSelectedGameObject(priorSelection && priorSelection.activeInHierarchy ?
                priorSelection : null);
    }

    void Fit()
    {
        Rect safe=Screen.safeArea;
        if(width==Screen.width && height==Screen.height && safe==lastSafe) return;
        width=Max(1,Screen.width);
        height=Max(1,Screen.height);
        lastSafe=safe;
        if(safe.width<=0 || safe.height<=0) safe=new Rect(0,0,width,height);
        float factor=1080f/height;
        face.anchoredPosition=(safe.center-new Vector2(width*.5f,height*.5f))*factor;
        float scale=Min(safe.width/1600f,safe.height/980f)*factor;
        face.localScale=Vector3.one*scale;
    }

    static RectTransform Node(string name,Transform parent,float x,float y,float w,float h)
    {
        var r=new GameObject(name,typeof(RectTransform)).GetComponent<RectTransform>();
        r.SetParent(parent,false);
        r.anchoredPosition=new Vector2(x,y);
        r.sizeDelta=new Vector2(w,h);
        return r;
    }
    TextMeshProUGUI Text(string text,float x,float y,float w,float h,float size,Color tint,
        TextAlignmentOptions align=TextAlignmentOptions.Center)
    {
        var label=Node("Label",face,x,y,w,h).gameObject.AddComponent<TextMeshProUGUI>();
        label.raycastTarget=false;
        label.alignment=align;
        label.color=tint;
        label.fontStyle=FontStyles.Bold;
        label.fontSize=size;
        label.enableAutoSizing=true;
        label.fontSizeMin=size*.79f;
        label.fontSizeMax=size;
        label.textWrappingMode=TextWrappingModes.NoWrap;
        label.text=text;
        return label;
    }
    void ButtonAt(string name,float x,float y,float w,float h,UnityEngine.Events.UnityAction click)
    {
        var plate=Node(name,face,x,y,w,h).gameObject.AddComponent<Image>();
        plate.color=Color.white;
        var button=plate.gameObject.AddComponent<Button>();
        button.targetGraphic=plate;
        button.navigation=new Navigation{mode=Navigation.Mode.None};
        var colors=ColorBlock.defaultColorBlock;
        colors.normalColor=colors.selectedColor=new Color(1,1,1,.004f);
        colors.highlightedColor=new Color(1,1,1,.05f);
        colors.pressedColor=new Color(1,1,1,.18f);
        colors.fadeDuration=0f;
        button.colors=colors;
        button.onClick.AddListener(click);
    }

    VertexHelper mesh;
    static Vector2 P(float x,float y)=>new(x,y);
    static Vector2 Radial(float degrees)=>new(Cos(degrees*Deg2Rad),Sin(degrees*Deg2Rad));
    static Vector2 Normal(Vector2 v)=>new(-v.y,v.x);
    static Color Alpha(Color c,float a){ c.a=a; return c; }
    void Quad(Vector2 a,Vector2 b,Vector2 c,Vector2 d,Color tint)
    {
        int i=mesh.currentVertCount;
        Color32 rgb=tint;
        mesh.AddVert(a,rgb,Vector2.zero); mesh.AddVert(b,rgb,Vector2.zero);
        mesh.AddVert(c,rgb,Vector2.zero); mesh.AddVert(d,rgb,Vector2.zero);
        mesh.AddTriangle(i,i+1,i+2); mesh.AddTriangle(i,i+2,i+3);
    }

    void Stroke(Vector2 a,Vector2 b,float w,Color color)
    {
        var off=Normal(b-a).normalized*(w*.5f);
        Quad(a-off,a+off,b+off,b-off,color);
    }

    void Plate(Vector2 p,float width,float height,float cut,Color color)
    {
        var x=Vector2.right*(width*.5f);
        var y=Vector2.up*(height*.5f);
        var edge=x-Vector2.right*cut;
        var side=y-Vector2.up*cut;
        Quad(p-x-side,p-x+side,p+x+side,p+x-side,color);
        if(cut<=0) return;
        Quad(p-x+side,p-edge+y,p+edge+y,p+x+side,color);
        Quad(p-x-side,p-edge-y,p+edge-y,p+x-side,color);
    }

    void Arc(Vector2 center,float radius,float thickness,float start,float sweep,int steps,Color tint)
    {
        var a=Radial(start)*radius;
        float inner=1-thickness/radius;
        float step=Deg2Rad*sweep/steps;
        float ca=Cos(step),sa=Sin(step);
        for(int i=0;i<steps;i++)
        {
            var b=ca*a+sa*Normal(a);
            Quad(center+a*inner,center+a,center+b,center+b*inner,tint);
            a=b;
        }
    }

    void Bolt(Vector2 p,float k,Color color)
    {
        Quad(p+P(7,22)*k,p+P(-14,-3)*k,p+P(-1,-3)*k,p+P(2,3)*k,color);
        Quad(p+P(-7,-22)*k,p+P(14,3)*k,p+P(1,3)*k,p+P(-2,-3)*k,color);
    }

    void Terminal(bool left,float clock)
    {
        int sign=left ? -1 : 1;
        float y=Row(left?input:output);
        var p=P(sign*PortX,y);
        var edge=P(sign*columns*pitch*.5f,y);
        var lineEnd=p-P(sign*44,0);
        var c=left || connected ? Teal : Amber;
        Stroke(edge,lineEnd,44,Ink);
        Stroke(edge,lineEnd,32,Alpha(c,.22f));
        Stroke(edge,lineEnd,16,c);
        Stroke(edge,lineEnd,5,Paper);
        float wave=.5f+.5f*Sin(clock*5);
        Arc(p,60+4*wave,5,0,360,32,Alpha(c,.2f+.17f*wave));
        Arc(p,48,48,0,360,32,Ink);
        Arc(p,48,6,0,360,32,c);
        Arc(p,37,37,0,360,28,Alpha(c,.17f));
        if(left) Bolt(p,1.18f,c);
        else if(connected)
        {
            Stroke(p+P(-19,0),p+P(-6,-14),8,c);
            Stroke(p+P(-8,-14),p+P(19,15),8,c);
        }
        else Arc(p,18,8,0,360,24,c);
        for(int k=0;k<2;k++)
        {
            var tip=p+P(-110+k*25,0);
            Stroke(tip-P(13,15),tip,6,c);
            Stroke(tip-P(13,-15),tip,6,c);
        }
    }

    void DrawTile(int index,float clock)
    {
        var p=Center(index);
        int live=liveOrder[index];
        float age=clock-touched[index];
        float rotation=1-SmoothStep(0,1,Clamp01(age/TurnDuration));
        float blink=1-Clamp01(age/(assist==index?.68f:.31f));
        float pulse=live==0 ? 0 : .5f+.5f*Cos(6*clock-live*.79f);
        float size=pitch-9;
        Color cable=live>0 ? Teal : Trace;
        Color border=live>0 ? Color.Lerp(Border,Teal,.5f) : Border;
        Color surface=live>0 ? new Color32(11,70,78,255) : Tile;
        Plate(p,size,size,18,Color.Lerp(border,Amber,blink));
        Plate(p,size-6,size-6,16,Color.Lerp(surface,Amber,blink*.24f));
        // The small retaining pins stay on the plate as the conductor turns.
        for(int s=-1;s<=1;s+=2)
        {
            Vector2 pin=p+P(1,1)*((size*.5f-20)*s);
            Plate(pin,11,11,3,Ink);
            Stroke(pin-P(3,0),pin+P(3,0),2,Trace);
        }

        var dir=Radial(90*rotation);
        for(int side=0;side<4;side++)
        {
            if((cells[index]&(1<<side))==0) continue;
            var f=dir*DX(side)-Normal(dir)*DY(side);
            var end=p+f*(pitch*.5f);
            var normal=Normal(f);
            Stroke(p,end,46,Ink);
            Stroke(p,end,36,Alpha(cable,.26f+.17f*pulse));
            Stroke(p,end,21,cable);
            Stroke(p,end,7,live>0?Paper:Muted);
            var neck=end-f*14;
            Stroke(neck-normal*17,neck+normal*17,9,Ink);
            Stroke(neck-normal*15,neck+normal*15,4,cable);
        }
        Arc(p,31,31,0,360,20,Ink);
        Arc(p,26,6,0,360,20,cable);
        Arc(p,14+2*pulse,14+2*pulse,0,360,16,live>0 ? Color.Lerp(Teal,Paper,pulse):Trace);
        if(live==0)
        {
            var slit=dir*9;
            Stroke(p-slit,p+slit,4,Ink);
        }
    }

    internal void Draw(VertexHelper target)
    {
        mesh=target;
        float clock=Time.unscaledTime;
        Plate(P(0,-8),1570,948,48,Alpha(Color.black,.47f));
        Plate(Vector2.zero,1568,946,46,Border);
        Plate(Vector2.zero,1561,939,43,new Color32(9,31,44,255));
        Plate(P(0,BoardY),1525,570,29,Ink);
        for(int side=-1;side<=1;side+=2)
        {
            // Thin etched traces flank the live connectors.
            for(int j=0;j<4;j++)
            {
                var a=P(side*(505+j*27),237);
                var b=a+P(side*94,-94);
                var c=P(b.x,-194);
                var tint=Alpha(Trace,.095f);
                Stroke(a,b,3,tint);
                Stroke(b,c,3,tint);
                Plate(c,9,9,3,tint);
            }
            Stroke(P(side*714,470),P(side*510,470),6,Teal);
            Stroke(P(side*714,-470),P(side*634,-470),6,Teal);
        }
        var icon=P(-692,390);
        Plate(icon,90,90,19,Alpha(Teal,.14f));
        Bolt(icon,1.32f,Teal);
        for(int k=0;k<4;k++) Plate(P(148+66*k,361),55,7,1,k<Stage?Teal:Border);
        var close=P(588,390);
        Plate(close,288,104,17,Border);
        Plate(close,281,97,15,Tile);
        Stroke(P(479,405),P(509,375),6,Muted);
        Stroke(P(479,375),P(509,405),6,Muted);
        Terminal(true,clock);
        Terminal(false,clock);
        for(int i=0;i<cells.Length;i++) DrawTile(i,clock);

        Plate(P(-366,-384),3,60,0,Border);
        var lamp=P(-302,-384);
        Arc(lamp,16,16,0,360,20,Alpha(connected?Teal:Amber,.2f));
        Arc(lamp,9,9,0,360,16,connected?Teal:Amber);
        Plate(P(504,-382),445,116,20,connected?Teal:Amber);
        var center=P(348,-382);
        Arc(center,24,7,0,292,22,Ink);
        var tip=center+P(24,0);
        Quad(tip-P(12,-5),tip+P(12,5),tip-P(0,11),tip-P(0,11),Ink);
        mesh=null;
    }
}

// All live schematic elements share one procedural UI mesh.
[RequireComponent(typeof(CanvasRenderer))]
internal sealed class CircuitPanelArt : MaskableGraphic
{
    public CircuitPanelArt(){ useLegacyMeshGeneration=false; }
    internal CircuitPanel panel;
    protected override void OnPopulateMesh(VertexHelper v)
    {
        v.Clear();
        if(panel) panel.Draw(v);
    }
}
}
