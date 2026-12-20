namespace Frontier.Campaign
{
using TMPro;
using UnityEngine;
using UnityEngine.Profiling;

// The diagnostic canvas is separate so refreshing it never rebuilds the touch HUD.
[DisallowMultipleComponent]
public sealed class FieldMonitor : MonoBehaviour
{
    const string Key="Frontier_PerformanceMeter";
    internal static bool Enabled => PlayerPrefs.GetInt(Key,0)==1;
    Canvas panel;
    TextMeshProUGUI body;
    int frames;
    float seconds,worst;
    internal static void Toggle(PlayerHealth hero)
    {
        bool on=!Enabled;
        PlayerPrefs.SetInt(Key,on?1:0);
        PlayerPrefs.Save();
        if(hero)Attach(hero,on);
    }
    internal static void Attach(PlayerHealth hero,bool on)
    {
        if(!hero.TryGetComponent(out FieldMonitor meter))
        {
            if(!on)return;
            meter=hero.gameObject.AddComponent<FieldMonitor>();
        }
        meter.enabled=on;
    }
    void Start()
    {
        var root=new GameObject("Performance",typeof(RectTransform),typeof(Canvas));
        root.transform.SetParent(transform,false);
        panel=root.GetComponent<Canvas>();
        panel.renderMode=RenderMode.ScreenSpaceOverlay;
        panel.sortingOrder=900;
        var line=new GameObject("Frame statistics",typeof(RectTransform));
        line.transform.SetParent(root.transform,false);
        body=line.AddComponent<TextMeshProUGUI>();
        body.raycastTarget=false;
        body.alignment=TextAlignmentOptions.Center;
        body.textWrappingMode=TextWrappingModes.NoWrap;
        body.fontStyle=FontStyles.Bold;
        body.color=new Color32(149,255,225,255);
        body.outlineWidth=.24f;
    }
    void OnDisable(){if(panel)panel.enabled=false;}
    void Update()
    {
        if(!panel)return;
        bool visible=Time.timeScale>0 && !MissionTravel.Busy && !ShuttleFlight.Active;
        if(panel.enabled!=visible)panel.enabled=visible;
        if(!visible){frames=0;worst=seconds=0;return;}
        float dt=Time.unscaledDeltaTime;
        worst=Mathf.Max(worst,dt);
        seconds+=dt;
        frames++;
        if(seconds<1f)return;
        var rect=body.rectTransform;
        rect.anchorMin=rect.anchorMax=rect.pivot=new Vector2(.5f,0);
        float font=Mathf.Clamp(Screen.safeArea.width/77f,12f,Screen.height*.04f);
        rect.sizeDelta=new Vector2(Screen.safeArea.width,font*1.7f);
        rect.anchoredPosition=new Vector2(Screen.safeArea.center.x-Screen.width*.5f,Screen.safeArea.yMin+2f);
        body.fontSize=font;
        // Unity allocator only, not Android process RSS.
        body.SetText("{0:0} FPS   /   MAX {1:0} ms   /   Unity {2:0} MB   /   AI {3:0}",
            frames/seconds,1000*worst,Profiler.GetTotalAllocatedMemoryLong()/1048576f,EnemyMovement.Units.Count);
        frames=0;worst=seconds=0;
    }
}
}
