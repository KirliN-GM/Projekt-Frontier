namespace Frontier.Campaign
{
using System;
using TMPro;
using UnityEngine;
using UnityEngine.EventSystems;
using UnityEngine.UI;

// The portrait borrows the actual animated mesh and shader. Only this panel
// owns the small offscreen camera; the player's camera and view stay intact.
[DisallowMultipleComponent]
public sealed class FieldDialogue : MonoBehaviour
{
    Action accept;
    VirtualJoystick[] sticks;
    GameObject selection;
    RectTransform card;
    Camera lens;
    RenderTexture portrait;
    Transform actor;
    FieldProp source;
    float savedScale;
    bool paused;
    static string T(string pl,string en)=>LocalGameSettings.Text(pl,en);

    public static FieldDialogue Open(FieldProp source,int map,string name,string speech,
        string goal,bool thanks,Action accept)
    {
        var root=new GameObject("Dialogue",typeof(RectTransform),typeof(Canvas),typeof(CanvasScaler),typeof(GraphicRaycaster));
        var panel=root.AddComponent<FieldDialogue>();
        panel.source=source;
        panel.accept=accept;
        panel.Setup(map,name,speech,goal,thanks);
        return panel;
    }

    static string Role(int map)=>map switch {
        4=>T("Łączność lotnicza","Flight control"),
        5=>T("Ratownik","Field medic"),
        6=>T("Dowódca wyprawy","Expedition leader"),
        7=>T("Mistrzyni odlewni","Foundry forewoman"),
        8=>T("Mechanik orbitalny","Orbital mechanic"),
        9=>T("Mykolożka","Mycologist"),
        11=>T("Mechaniczka osady","Settlement mechanic"),
        12=>T("Lekarka oddziałowa","Ward physician"),
        16=>T("Kwatermistrz arsenału","Arsenal quartermaster"),
        15=>T("Ratowniczka polarna","Polar rescue medic"),
        14=>T("Operatorka nocnego metra","Night metro operator"),
        13=>T("Technik pieców indukcyjnych","Induction furnace technician"),
        _=>T("Nawigator","Navigator")
    };

    static RectTransform Node(Transform parent,string id,float x,float y,float w,float h)
    {
        var r=(RectTransform)new GameObject(id,typeof(RectTransform)).transform;
        r.SetParent(parent,false);
        r.sizeDelta=new Vector2(w,h);
        r.anchoredPosition=new Vector2(x,y);
        return r;
    }

    void Setup(int map,string who,string line,string goal,bool thanks)
    {
        var canvas=GetComponent<Canvas>();
        canvas.renderMode=RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder=27000;
        var scaler=GetComponent<CanvasScaler>();
        scaler.uiScaleMode=CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution=new Vector2(1920,1080);
        scaler.matchWidthOrHeight=1;
        var shade=gameObject.AddComponent<Image>();
        shade.color=new Color32(2,9,16,176);
        var accent=MissionTravel.Accent(map);
        var dark=new Color32(9,21,34,255);
        var ice=new Color32(188,214,228,255);
        var gold=new Color32(255,195,94,255);
        card=Node(transform,"Dialogue.Card",0,0,1560,696);
        Fit();
        Image Box(string id,float x,float y,float w,float h,Color32 color)
        {
            var image=Node(card,id,x,y,w,h).gameObject.AddComponent<Image>();
            image.color=color;
            image.raycastTarget=false;
            return image;
        }
        void Text(string text,float x,float y,float w,float h,float size,Color32 color,
            bool bold=false,bool centre=false,bool wrap=false)
        {
            var t=Node(card,"Caption",x,y,w,h).gameObject.AddComponent<TextMeshProUGUI>();
            t.raycastTarget=false;
            t.text=text;
            t.textWrappingMode=wrap?TextWrappingModes.Normal:TextWrappingModes.NoWrap;
            t.alignment=centre?TextAlignmentOptions.Center:TextAlignmentOptions.Left;
            t.enableAutoSizing=true;
            t.fontSizeMin=size*.72f;
            t.fontSizeMax=size;
            t.fontSize=size;
            t.color=color;
            if(bold)t.fontStyle=FontStyles.Bold;
        }
        Box("Rim",0,0,1560,696,new Color32(69,100,122,255));
        Box("Card",0,0,1554,690,dark);
        Box("Portrait",-500,0,492,628,new Color32(21,40,52,255));
        Portrait();
        Box("Status",-500,305,492,5,accent);
        Box("Stripe",-500,-268,492,92,new Color32(7,22,32,237));
        Text(MissionTravel.Name(map).ToUpperInvariant(),-500,-268,452,70,37,accent,true,true);
        Text(who.ToUpperInvariant(),-65,233,260,90,68,Color.white,true);
        Text(Role(map),414,230,610,68,36,accent,true);
        Box("Rule",264,163,916,2,new Color32(60,97,121,255));
        Text(line,264,49,916,213,43,Color.white,false,false,true);
        Text(goal,264,-109,916,87,37,gold,true,false,true);
        var key=Box("Dialogue.Continue",544,-238,356,118,accent);
        key.raycastTarget=true;
        var button=key.gameObject.AddComponent<Button>();
        button.targetGraphic=key;
        button.navigation=new Navigation{mode=Navigation.Mode.None};
        button.onClick.AddListener(Continue);
        Text(T("Dalej","Continue"),544,-238,330,92,42,dark,true,true);
        Text((thanks?T("Nagroda","Reward"):T("Za pomoc","Reward"))+
            "   "+MissionContracts.Prize(map,true)+T("   +35 PŻ","   +35 HP"),62,-238,514,75,28,ice);
        savedScale=Time.timeScale;
        paused=true;
        Time.timeScale=0;
#if UNITY_6000_6_OR_NEWER
        sticks=FindObjectsByType<VirtualJoystick>();
#else
        sticks=FindObjectsByType<VirtualJoystick>(FindObjectsSortMode.None);
#endif
        for(int i=0;i<sticks.Length;i++)
            if(sticks[i].enabled)sticks[i].enabled=false;
            else sticks[i]=null;
        if(EventSystem.current && !EventSystem.current.alreadySelecting){
            selection=EventSystem.current.currentSelectedGameObject;
            EventSystem.current.SetSelectedGameObject(null);
        }
    }

    void Fit()
    {
        if(Screen.height<=0)return;
        var safe=Screen.safeArea;
        float unit=1080f/Screen.height;
        card.anchoredPosition=(safe.center-.5f*new Vector2(Screen.width,Screen.height))*unit;
        card.localScale=Vector3.one*Mathf.Min(1,unit*safe.width/1640f,unit*safe.height/776f);
    }

    void Portrait()
    {
        if(!source || !source.TryPortrait(out actor))return;
        var p=new Vector3(0,800,0);
        actor.position=p;
        actor.rotation=Quaternion.Euler(0,-15,0);
        var cameraObject=new GameObject("Dialogue.Portrait",typeof(Camera));
        lens=cameraObject.GetComponent<Camera>();
        lens.transform.position=p+new Vector3(0,1.48f*actor.localScale.y,-2);
        lens.orthographic=true;
        lens.orthographicSize=.697f*actor.localScale.y;
        lens.nearClipPlane=.1f;
        lens.farClipPlane=3.5f;
        lens.depth=-20;
        lens.allowHDR=lens.allowMSAA=lens.useOcclusionCulling=false;
        lens.clearFlags=CameraClearFlags.SolidColor;
        lens.backgroundColor=new Color32(21,42,59,255);
        lens.cullingMask=1<<actor.gameObject.layer;
        portrait=RenderTexture.GetTemporary(396,504,16,RenderTextureFormat.ARGB32);
        lens.targetTexture=portrait;
        var image=Node(card,"Dialogue.Portrait",-500,0,492,628).gameObject.AddComponent<RawImage>();
        image.texture=portrait;
        image.raycastTarget=false;
    }

    void Update()
    {
        if(!paused)return;
        if(Input.GetKeyDown(KeyCode.Return) || Input.GetKeyDown(KeyCode.Escape)){
            Continue();
            return;
        }
        Fit();
        if(source && actor)source.PortraitPose(Time.unscaledTime);
    }

    void Continue()
    {
        if(!paused)return;
        var callback=accept;
        Abort();
        callback?.Invoke();
    }

    public void Abort()
    {
        accept=null;
        gameObject.SetActive(false);
        Destroy(gameObject);
    }

    void OnDisable()
    {
        if(paused){
            paused=false;
            if(!MissionTravel.Busy)Time.timeScale=savedScale;
            foreach(var stick in sticks)if(stick)stick.enabled=true;
            if(EventSystem.current && !EventSystem.current.alreadySelecting)
                EventSystem.current.SetSelectedGameObject(selection && selection.activeInHierarchy ? selection:null);
        }
        if(lens){
            lens.enabled=false;
            lens.targetTexture=null;
            Destroy(lens.gameObject);
        }
        if(actor)Destroy(actor.gameObject);
        if(portrait)RenderTexture.ReleaseTemporary(portrait);
        portrait=null;
    }
}
}
