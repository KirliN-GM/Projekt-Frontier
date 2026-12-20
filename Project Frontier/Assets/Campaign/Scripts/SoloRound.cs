namespace Frontier.Campaign
{
using UnityEngine;
using UnityEngine.UI;

// Both the pause key and the gear open exactly the same deck. The existing
// SoloMenu owns pausing and is the only object that restores the clock.
[RequireComponent(typeof(Canvas))]
public sealed class SoloRound : MonoBehaviour
{
    RectTransform key;
    SoloMenu menu;

    void Start()
    {
        if(gameObject.scene.name=="Mapa_1"){SoloMenu.OpenCampaign();return;}
        menu=FindAnyObjectByType<SoloMenu>();
        if(!menu)return;
        var go=new GameObject("Pause mission",typeof(RectTransform),typeof(Image),typeof(Button));
        go.layer=gameObject.layer;
        key=(RectTransform)go.transform;
        key.SetParent(transform,false);
        key.sizeDelta=new Vector2(78,78);
        key.pivot=Vector2.one;
        key.anchoredPosition=new Vector2(-102,-12);
        var button=go.GetComponent<Button>();
        button.targetGraphic=go.GetComponent<Image>();
        button.targetGraphic.color=new Color32(15,24,33,235);
        button.onClick.AddListener(Pause);
        for(int i=-1;i<=1;i+=2)
        {
            var bar=new GameObject("Bar",typeof(RectTransform),typeof(Image));
            bar.layer=go.layer;
            var image=bar.GetComponent<Image>();
            image.raycastTarget=false;
            image.rectTransform.SetParent(key,false);
            image.rectTransform.anchoredPosition=new Vector2(i*9,0);
            image.rectTransform.sizeDelta=new Vector2(9,29);
        }
    }

    void Pause()
    {
        if(menu && menu.isActiveAndEnabled && Time.timeScale>0 && !MissionTravel.Busy && !ShuttleFlight.Active)
            menu.Open();
    }

    void LateUpdate()
    {
        if(!key || Screen.width==0 || Screen.height==0)return;
        var area=Screen.safeArea;
        key.anchorMin=key.anchorMax=new Vector2(area.xMax/Screen.width,area.yMax/Screen.height);
    }
}
}
